#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Ticker.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ===== LCD =====
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ===== WiFi AP =====
const char* ssid = "ESP8266_TUOI_CAY";
const char* password = "12345678";

ESP8266WebServer server(80);

// ===== Chân =====
#define SOIL_PIN A0
#define PUMP_PIN D5
#define LED_PIN  D6   // LED mới

// ===== Biến =====
float soilPercent = 0;
bool autoMode = true;
bool pumpState = false;
bool ledState = false;

Ticker sensorTicker;

const int LOW_THRESHOLD = 30;
const int HIGH_THRESHOLD = 35;

// ===== Cập nhật LCD =====
void updateLCD() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("Do am: ");
  lcd.print((int)soilPercent);
  lcd.print("%");

  lcd.setCursor(0, 1);
  lcd.print("Bom:");
  lcd.print(pumpState ? "ON " : "OFF");

  lcd.print(" LED:");
  lcd.print(ledState ? "ON" : "OFF");
}

// ===== Đọc cảm biến =====
void readSoil() {
  int value = analogRead(SOIL_PIN);
  value = constrain(value, 0, 1023);

  soilPercent = map(value, 1023, 0, 0, 100);
  soilPercent = constrain(soilPercent, 0, 100);

  if (autoMode) {
    if (!pumpState && soilPercent < LOW_THRESHOLD) {
      pumpState = true;
      digitalWrite(PUMP_PIN, HIGH);
    }
    else if (pumpState && soilPercent > HIGH_THRESHOLD) {
      pumpState = false;
      digitalWrite(PUMP_PIN, LOW);
    }
  }

  Serial.print("DO AM: ");
  Serial.print(soilPercent);
  Serial.print("% | BOM: ");
  Serial.println(pumpState ? "ON" : "OFF");

  updateLCD();
}

// ===== TRANG WEB =====
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html lang='vi'>
<head>
<meta charset='UTF-8'>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>Tưới cây ESP8266</title>
<style>
body { font-family: Arial; text-align:center; background:#e0ffe0; }
h2 { color:#006400; }
.container { border:2px solid #006400; border-radius:10px; padding:20px; display:inline-block; background:white; margin-top:30px; }
button { margin:5px; padding:10px 20px; font-size:16px; border:none; border-radius:5px; cursor:pointer; }
.auto { background:#32CD32; color:white; }
.manual { background:#FF8C00; color:white; }
.on { background:#1E90FF; color:white; }
.off { background:#DC143C; color:white; }
.bar { width:80%; height:30px; background:#ddd; border-radius:15px; margin:20px auto; overflow:hidden; }
.fill { height:100%; text-align:right; padding-right:10px; color:white; font-weight:bold; line-height:30px; }
</style>
</head>
<body>
<div class='container'>
<h2>🌿 ESP8266 Tưới Cây 🌿</h2>

<div class='bar'><div id='fill' class='fill' style='width:0%;background:green;'>0%</div></div>

<p>Độ ẩm đất: <span id='soil'>0</span>%</p>
<p>Bơm: <span id='pump'>OFF</span></p>
<p>LED: <span id='led'>OFF</span></p>
<p>Chế độ: <span id='mode'>AUTO</span></p>

<button class='auto' onclick="fetch('/auto')">BẬT AUTO</button>
<button class='manual' onclick="fetch('/manual')">TẮT AUTO</button><br>

<button class='on' onclick="fetch('/pump_on')">BẬT BƠM</button>
<button class='off' onclick="fetch('/pump_off')">TẮT BƠM</button><br>

<button class='on' onclick="fetch('/led_on')">BẬT LED</button>
<button class='off' onclick="fetch('/led_off')">TẮT LED</button>

</div>

<script>
function update() {
  fetch('/data').then(res => res.json()).then(data => {
    document.getElementById('soil').innerText = data.soil.toFixed(1);
    document.getElementById('pump').innerText = data.pump ? "ON" : "OFF";
    document.getElementById('led').innerText = data.led ? "ON" : "OFF";
    document.getElementById('mode').innerText = data.auto ? "AUTO" : "MANUAL";

    let fill = document.getElementById('fill');
    fill.style.width = data.soil + "%";
    if (data.soil < 40) fill.style.background = "blue";
    else if (data.soil < 60) fill.style.background = "orange";
    else fill.style.background = "red";

    fill.innerText = Math.round(data.soil) + "%";
  });
}
setInterval(update, 1000);
update();
</script>

</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

// ===== JSON DATA =====
void handleData() {
  String json = "{";
  json += "\"soil\":" + String(soilPercent, 1) + ",";
  json += "\"pump\":" + String(pumpState ? "true" : "false") + ",";
  json += "\"led\":" + String(ledState ? "true" : "false") + ",";
  json += "\"auto\":" + String(autoMode ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

// ===== ĐIỀU KHIỂN =====
void handlePumpOn() {
  autoMode = false;
  pumpState = true;
  digitalWrite(PUMP_PIN, HIGH);
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handlePumpOff() {
  autoMode = false;
  pumpState = false;
  digitalWrite(PUMP_PIN, LOW);
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleLedOn() {
  ledState = true;
  digitalWrite(LED_PIN, HIGH);
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleLedOff() {
  ledState = false;
  digitalWrite(LED_PIN, LOW);
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleAuto() {
  autoMode = true;
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleManual() {
  autoMode = false;
  updateLCD();
  server.sendHeader("Location", "/");
  server.send(303);
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Khoi dong...");

  pinMode(PUMP_PIN, OUTPUT);
  digitalWrite(PUMP_PIN, LOW);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, password);

  Serial.print("WiFi: "); Serial.println(ssid);
  Serial.print("IP: "); Serial.println(WiFi.softAPIP());

  server.on("/", handleRoot);
  server.on("/data", handleData);

  server.on("/pump_on", handlePumpOn);
  server.on("/pump_off", handlePumpOff);

  server.on("/led_on", handleLedOn);
  server.on("/led_off", handleLedOff);

  server.on("/auto", handleAuto);
  server.on("/manual", handleManual);

  server.begin();

  sensorTicker.attach(1, readSoil); 
}

// ===== LOOP =====
void loop() {
  server.handleClient();
}