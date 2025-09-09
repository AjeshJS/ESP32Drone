#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// WiFi credentials
const char* ssid = "ScratV25";
const char* password = "abcd1234";

// Web server
WebServer server(80);

// Motor pins
const int MOTOR_FL = 4;  
const int MOTOR_FR = 5;  
const int MOTOR_BL = 3;  
const int MOTOR_BR = 6;  

// PWM setup
const int freq = 1000;
const int resolution = 8;

// Safety
const int MIN_THRUST = 0;
const int SAFE_MAX = 200;

// Store thrust
int thrust = 0;

void setup() {
  Serial.begin(115200);

  // Setup PWM channels + attach pins
  ledcSetup(0, freq, resolution); ledcAttachPin(MOTOR_FL, 0);
  ledcSetup(1, freq, resolution); ledcAttachPin(MOTOR_FR, 1);
  ledcSetup(2, freq, resolution); ledcAttachPin(MOTOR_BL, 2);
  ledcSetup(3, freq, resolution); ledcAttachPin(MOTOR_BR, 3);

  stopAllMotors();

  // WiFi connect
  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected! IP: " + WiFi.localIP().toString());

  // Routes
  server.on("/", handleRoot);
  server.on("/control", HTTP_POST, handleThrustControl);
  server.on("/emergency", HTTP_POST, handleEmergencyStop);
  server.on("/status", HTTP_GET, handleStatus);

  server.begin();
}

void loop() {
  server.handleClient();
}

// ---------------- Web Handlers ----------------

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>LiteWing Control</title>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <style>
    body { font-family: Arial; background:#1a1a1a; color:#fff; text-align:center; padding:20px; }
    .slider { width:100%; height:25px; background:#555; border-radius:5px; }
    .slider::-webkit-slider-thumb { width:25px; height:25px; border-radius:50%; background:#ff6b35; cursor:pointer; }
    .value { font-size:20px; font-weight:bold; color:#ff6b35; margin:10px; }
    .button { background:#ff4444; color:white; border:none; padding:15px; font-size:16px; border-radius:5px; cursor:pointer; width:100%; margin-top:15px; }
  </style>
</head>
<body>
  <h1>LiteWing Master Control</h1>
  <h3>Status: <span id="status">Ready</span></h3>
  <p>IP: )rawliteral" + WiFi.localIP().toString() + R"rawliteral(</p>

  <input type="range" min="0" max="100" value="0" class="slider" id="globalThrust">
  <div class="value" id="globalValue">0%</div>

  <button class="button" onclick="emergencyStop()">EMERGENCY STOP</button>

  <script>
    const slider = document.getElementById('globalThrust');
    const display = document.getElementById('globalValue');

    slider.oninput = function() {
      display.innerHTML = this.value + '%';
      sendThrust();
    }

    function sendThrust() {
      const data = { global: parseFloat(slider.value) / 100 };
      fetch('/control', { method:'POST', headers:{'Content-Type':'application/json'}, body:JSON.stringify(data) });
    }

    function emergencyStop() {
      fetch('/emergency', {method:'POST'})
      .then(() => { slider.value=0; display.innerHTML='0%'; document.getElementById('status').innerHTML='EMERGENCY STOP'; });
    }

    setInterval(() => {
      fetch('/status')
      .then(r => r.json())
      .then(data => {
        if(document.getElementById('status').innerHTML !== 'EMERGENCY STOP')
          document.getElementById('status').innerHTML = 'Thrust: ' + data.thrust;
      });
    }, 500);
  </script>
</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

void handleThrustControl() {
  if (server.hasArg("plain")) {
    DynamicJsonDocument doc(256);
    deserializeJson(doc, server.arg("plain"));
    float global = doc["global"] | 0.0;
    thrust = constrain((int)(global * SAFE_MAX), MIN_THRUST, SAFE_MAX);

    setAllMotors(thrust);
    Serial.printf("Thrust set to %d\n", thrust);

    server.send(200, "text/plain", "Thrust applied");
  } else {
    server.send(400, "text/plain", "No JSON data");
  }
}

void handleEmergencyStop() {
  stopAllMotors();
  Serial.println("EMERGENCY STOP");
  server.send(200, "text/plain", "Emergency stop activated");
}

void handleStatus() {
  DynamicJsonDocument doc(128);
  doc["thrust"] = thrust;
  doc["wifi_strength"] = WiFi.RSSI();
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

// ---------------- Motor Control ----------------

void setAllMotors(int value) {
  ledcWrite(0, value);
  ledcWrite(1, value);
  ledcWrite(2, value);
  ledcWrite(3, value);
}

void stopAllMotors() {
  thrust = 0;
  setAllMotors(0);
}
