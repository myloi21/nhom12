#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

// --- WiFi AP ---
const char* ssid = "NHOM12";
const char* password = "12345678";

// --- Cảm biến & thiết bị ---
const int mq2Pin = A0;
const int buzzer = D1;
const int led = D2;

int nguong = 600; 
int mq2Value = 0;

// Trạng thái thủ công
bool manualBuzzer = false;
bool manualLed = false;
bool userControlBuzzer = false;
bool userControlLed = false;

// Biến báo động và nhấp nháy
bool alarmState = false;
bool ledBlinkState = false;
unsigned long previousBlink = 0;
const unsigned long blinkInterval = 500; // 0.5 giây

// Reset trạng thái tự động sau 5 phút
unsigned long lastResetTime = 0;
const unsigned long resetInterval = 5UL * 60UL * 1000UL; 

ESP8266WebServer server(80);

// --- Giao diện web ---
String getWebPage() {
  String html = R"=====(<!DOCTYPE html><html>
<head>
<meta charset='UTF-8'>
<meta name='viewport' content='width=device-width, initial-scale=1'>
<title>Hệ Thống Cảnh Báo Khói NHOM12</title>
<style>
body { font-family: Arial; background: #667eea; color: #fff; text-align: center; }
.card { background: rgba(255,255,255,0.9); color: #333; padding: 20px; margin: 20px auto; border-radius: 15px; max-width: 400px; }
.status-danger { background: #ff6b6b; color: #fff; padding: 10px; border-radius: 10px; animation: pulse 1s infinite; }
.status-safe { background: #51cf66; color: #fff; padding: 10px; border-radius: 10px; }
@keyframes pulse {0%{transform:scale(1);}50%{transform:scale(1.05);}100%{transform:scale(1);}}
button { padding: 10px 20px; margin: 5px; border: none; border-radius: 8px; cursor: pointer; font-weight: bold; }
.btn-on { background: #51cf66; color: #fff; }
.btn-off { background: #ff6b6b; color: #fff; }
.blink-alarm { animation: blink 0.5s infinite; }
@keyframes blink {0%,100%{opacity:1;}50%{opacity:0.3;}}
</style>
</head>
<body>
<h1>📡 NHOM12 - CẢNH BÁO CHÁY KHÓI</h1>
<div class="card">
<div>Giá trị cảm biến MQ-2: <span id="mq2Value">)=====";
  html += String(mq2Value);
  html += R"=====("</span></div>
<div>Ngưỡng cảnh báo: <span id="thresholdValue">)=====";
  html += String(nguong);
  html += R"=====("</span></div>
<div id="status" class=")=====";
  html += (mq2Value > nguong) ? "status-danger" : "status-safe";
  html += R"=====(">)=====";
  html += (mq2Value > nguong) ? "🚨 NGUY HIỂM - PHÁT HIỆN KHÓI/KHÍ" : "✅ BÌNH THƯỜNG - AN TOÀN";
  html += R"=====("</div>

<div>
<p>Còi báo: <span id="buzzerState">)=====";
  html += manualBuzzer ? "BẬT" : "TẮT";
  html += R"=====("</span></p>
<button class="btn btn-on" onclick="location.href='/buzzer/on'">BẬT CÒI</button>
<button class="btn btn-off" onclick="location.href='/buzzer/off'">TẮT CÒI</button>
</div>

<div>
<p>Đèn cảnh báo: <span id="ledState" class=")=====";
  html += (mq2Value > nguong && !userControlLed) ? "blink-alarm" : "";
  html += R"=====(">)=====";
  html += manualLed ? "BẬT" : "TẮT";
  if (mq2Value > nguong && !userControlLed) html += " (ĐANG NHẤP NHÁY)";
  html += R"=====("</span></p>
<button class="btn btn-on" onclick="location.href='/led/on'">BẬT ĐÈN</button>
<button class="btn btn-off" onclick="location.href='/led/off'">TẮT ĐÈN</button>
</div>

<div>
<h3>⚙️ Cài đặt ngưỡng cảnh báo</h3>
<form action='/set' method='GET'>
<input type='number' name='value' min='100' max='1000' value=')=====";
  html += String(nguong);
  html += R"=====('>
<button type='submit'>CẬP NHẬT</button>
</form>
</div>
</div>

<script>
setInterval(function() {
  fetch('/sensor').then(resp => resp.text()).then(val => {
    document.getElementById('mq2Value').innerText = val;
    fetch('/threshold').then(resp => resp.text()).then(thr => {
      let threshold = parseInt(thr);
      document.getElementById('thresholdValue').innerText = threshold;
      let statusDiv = document.getElementById('status');
      let ledStateSpan = document.getElementById('ledState');

      if (parseInt(val) > threshold) {
        statusDiv.className = 'status-danger';
        statusDiv.innerText = '🚨 NGUY HIỂM - PHÁT HIỆN KHÓI/KHÍ';
        if (!ledStateSpan.innerText.includes('NHẤP NHÁY') && !ledStateSpan.classList.contains('blink-alarm')) {
          ledStateSpan.className = 'blink-alarm';
          ledStateSpan.innerText = ledStateSpan.innerText.replace('BẬT','BẬT (ĐANG NHẤP NHÁY)');
          ledStateSpan.innerText = ledStateSpan.innerText.replace('TẮT','TẮT (ĐANG NHẤP NHÁY)');
        }
      } else {
        statusDiv.className = 'status-safe';
        statusDiv.innerText = '✅ BÌNH THƯỜNG - AN TOÀN';
        ledStateSpan.className = '';
        ledStateSpan.innerText = ledStateSpan.innerText.replace(' (ĐANG NHẤP NHÁY)','');
      }
    });
  });
}, 3000);
</script>

</body></html>)=====";
  return html;
}

// --- Xử lý server ---
void handleRoot() { server.send(200,"text/html",getWebPage()); }
void handleSetThreshold() {
  if(server.hasArg("value")) {
    nguong = server.arg("value").toInt();
    Serial.println("✅ Đã cập nhật ngưỡng: " + String(nguong));

    // Cập nhật trạng thái ngay lập tức theo ngưỡng mới
    mq2Value = analogRead(mq2Pin);
    alarmState = (mq2Value > nguong);

    // Nếu không ở chế độ điều khiển thủ công, cập nhật còi & đèn
    if(!userControlBuzzer){
      digitalWrite(buzzer, alarmState ? HIGH : LOW);
      manualBuzzer = alarmState;
    }

    if(!userControlLed){
      if(alarmState) {
        // Bật nhấp nháy
        ledBlinkState = false; // reset trạng thái nhấp nháy
        previousBlink = millis();
      } else {
        digitalWrite(led, LOW);
        manualLed = false;
        ledBlinkState = false;
      }
    }
  }
  handleRoot(); // Reload web page
}

void handleBuzzerOn() { manualBuzzer=true; userControlBuzzer=true; digitalWrite(buzzer,HIGH); Serial.println("🔊 BẬT còi"); handleRoot();}
void handleBuzzerOff() { manualBuzzer=false; userControlBuzzer=true; digitalWrite(buzzer,LOW); Serial.println("🔇 TẮT còi"); handleRoot();}
void handleLedOn() { manualLed=true; userControlLed=true; digitalWrite(led,HIGH); Serial.println("💡 BẬT đèn (thủ công)"); handleRoot();}
void handleLedOff() { manualLed=false; userControlLed=true; digitalWrite(led,LOW); Serial.println("🌙 TẮT đèn (thủ công)"); handleRoot();}
void handleSensor() { mq2Value = analogRead(mq2Pin); server.send(200,"text/plain",String(mq2Value)); }
void handleThreshold() { server.send(200,"text/plain",String(nguong)); }

// Nhấp nháy đèn
void controlBlinkLED() {
  unsigned long currentMillis = millis();
  if(currentMillis - previousBlink >= blinkInterval){
    previousBlink = currentMillis;
    ledBlinkState = !ledBlinkState;
    digitalWrite(led, ledBlinkState? HIGH : LOW);
    manualLed = ledBlinkState;
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(mq2Pin, INPUT);
  pinMode(buzzer, OUTPUT);
  pinMode(led, OUTPUT);
  digitalWrite(buzzer, LOW);
  digitalWrite(led, LOW);

  WiFi.mode(WIFI_AP);
  if(WiFi.softAP(ssid,password)){
    Serial.println("✅ Access Point đã tạo: " + String(ssid));
    Serial.println("IP: 192.168.4.1");
  }

  server.on("/",handleRoot);
  server.on("/set",handleSetThreshold);
  server.on("/threshold",handleThreshold);
  server.on("/buzzer/on",handleBuzzerOn);
  server.on("/buzzer/off",handleBuzzerOff);
  server.on("/led/on",handleLedOn);
  server.on("/led/off",handleLedOff);
  server.on("/sensor",handleSensor);
  server.begin();
  Serial.println("🌐 Web Server bắt đầu!");
  lastResetTime = millis();
}

void loop() {
  server.handleClient();
  unsigned long currentMillis = millis();

  // Đọc MQ-2
  mq2Value = analogRead(mq2Pin);
  alarmState = (mq2Value > nguong);

  // Reset 30 phút
  if(currentMillis - lastResetTime >= resetInterval){
    lastResetTime = currentMillis;
    userControlBuzzer = false;
    userControlLed = false;
  }

  // Điều khiển còi
  if(!userControlBuzzer){
    digitalWrite(buzzer, alarmState? HIGH : LOW);
    manualBuzzer = alarmState;
  } else {
    digitalWrite(buzzer, manualBuzzer? HIGH : LOW);
  }

  // Điều khiển đèn
  if(!userControlLed){
    if(alarmState) controlBlinkLED();
    else { digitalWrite(led, LOW); manualLed=false; ledBlinkState=false; }
  } else {
    digitalWrite(led, manualLed? HIGH : LOW);
    ledBlinkState = manualLed;
  }

  delay(100);
}
