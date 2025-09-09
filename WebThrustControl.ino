#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// WiFi credentials - Replace with your router details
const char* ssid = "SSID";
const char* password = "PSWRD";

// Web server on port 80
WebServer server(80);

// Motor pin definitions for LiteWing (adjust according to your PCB)
const int MOTOR_FL = 4;  // Front Left
const int MOTOR_FR = 5;  // Front Right
const int MOTOR_BL = 3;  // Back Left
const int MOTOR_BR = 6; // Back Right

// PWM properties
const int freq = 1000;
const int resolution = 8;

// Thrust values (0-255)
int thrust_fl = 0;
int thrust_fr = 0;
int thrust_bl = 0;
int thrust_br = 0;

// Safety limits
const int MIN_THRUST = 0;
const int MAX_THRUST = 255;
const int SAFE_MAX = 200; // Safety limit below maximum

// Global thrust multiplier for overall control
float global_thrust = 0.0; // 0.0 to 1.0

void setup() {
  Serial.begin(115200);
  
  // Initialize motor pins
  pinMode(MOTOR_FL, OUTPUT);
  pinMode(MOTOR_FR, OUTPUT);
  pinMode(MOTOR_BL, OUTPUT);
  pinMode(MOTOR_BR, OUTPUT);
  
  // Configure PWM for each motor pin (ESP32-S3 compatible)
  ledcAttach(MOTOR_FL, freq, resolution);
  ledcAttach(MOTOR_FR, freq, resolution);
  ledcAttach(MOTOR_BL, freq, resolution);
  ledcAttach(MOTOR_BR, freq, resolution);
  
  // Start with motors off
  stopAllMotors();
  
  // Connect to WiFi
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.print(".");
  }
  
  Serial.println();
  Serial.println("WiFi connected!");
  Serial.print("IP address: ");
  Serial.println(WiFi.localIP());
  
  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/control", HTTP_POST, handleThrustControl);
  server.on("/status", HTTP_GET, handleStatus);
  server.on("/emergency", HTTP_POST, handleEmergencyStop);
  server.onNotFound(handleNotFound);
  
  // Start server
  server.begin();
  Serial.println("Web server started!");
  Serial.println("Access the drone control at: http://" + WiFi.localIP().toString());
}

void loop() {
  server.handleClient();
  delay(10); // Small delay to prevent watchdog issues
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <title>LiteWing Drone Control</title>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <style>
        body { 
            font-family: Arial, sans-serif; 
            margin: 0; 
            padding: 20px; 
            background: #1a1a1a; 
            color: #fff;
        }
        .container { 
            max-width: 600px; 
            margin: 0 auto; 
            background: #2d2d2d; 
            padding: 20px; 
            border-radius: 10px;
        }
        .motor-group { 
            margin: 20px 0; 
            padding: 15px; 
            background: #3d3d3d; 
            border-radius: 8px;
        }
        .slider-container {
            margin: 10px 0;
        }
        .slider {
            width: 100%;
            height: 25px;
            border-radius: 5px;
            background: #555;
            outline: none;
            -webkit-appearance: none;
        }
        .slider::-webkit-slider-thumb {
            appearance: none;
            width: 25px;
            height: 25px;
            border-radius: 50%;
            background: #ff6b35;
            cursor: pointer;
        }
        .value-display {
            font-size: 18px;
            font-weight: bold;
            color: #ff6b35;
            text-align: center;
            margin: 10px 0;
        }
        .button {
            background: #ff6b35;
            color: white;
            border: none;
            padding: 15px 30px;
            font-size: 16px;
            border-radius: 5px;
            cursor: pointer;
            margin: 10px 5px;
            width: 100%;
        }
        .emergency {
            background: #ff4444 !important;
        }
        .status {
            background: #333;
            padding: 10px;
            border-radius: 5px;
            margin: 10px 0;
        }
        .grid {
            display: grid;
            grid-template-columns: 1fr 1fr;
            gap: 15px;
        }
        h1, h2 { text-align: center; color: #ff6b35; }
    </style>
</head>
<body>
    <div class="container">
        <h1>🚁 LiteWing Drone Control</h1>
        
        <div class="status">
            <h3>Status: <span id="status">Ready</span></h3>
            <p>IP: )rawliteral" + WiFi.localIP().toString() + R"rawliteral(</p>
        </div>

        <div class="motor-group">
            <h2>Global Thrust Control</h2>
            <div class="slider-container">
                <input type="range" min="0" max="100" value="0" class="slider" id="globalThrust">
                <div class="value-display" id="globalValue">0%</div>
            </div>
        </div>

        <div class="grid">
            <div class="motor-group">
                <h3>Front Left Motor</h3>
                <input type="range" min="0" max="255" value="0" class="slider" id="motorFL">
                <div class="value-display" id="valueFL">0</div>
            </div>
            
            <div class="motor-group">
                <h3>Front Right Motor</h3>
                <input type="range" min="0" max="255" value="0" class="slider" id="motorFR">
                <div class="value-display" id="valueFR">0</div>
            </div>
            
            <div class="motor-group">
                <h3>Back Left Motor</h3>
                <input type="range" min="0" max="255" value="0" class="slider" id="motorBL">
                <div class="value-display" id="valueBL">0</div>
            </div>
            
            <div class="motor-group">
                <h3>Back Right Motor</h3>
                <input type="range" min="0" max="255" value="0" class="slider" id="motorBR">
                <div class="value-display" id="valueBR">0</div>
            </div>
        </div>

        <button class="button" onclick="sendThrustValues()">Apply Thrust</button>
        <button class="button" onclick="setAllMotors()">Set All Motors Equal</button>
        <button class="button emergency" onclick="emergencyStop()">EMERGENCY STOP</button>
    </div>

    <script>
        // Update display values when sliders change
        document.getElementById('globalThrust').oninput = function() {
            document.getElementById('globalValue').innerHTML = this.value + '%';
        }
        
        document.getElementById('motorFL').oninput = function() {
            document.getElementById('valueFL').innerHTML = this.value;
        }
        
        document.getElementById('motorFR').oninput = function() {
            document.getElementById('valueFR').innerHTML = this.value;
        }
        
        document.getElementById('motorBL').oninput = function() {
            document.getElementById('valueBL').innerHTML = this.value;
        }
        
        document.getElementById('motorBR').oninput = function() {
            document.getElementById('valueBR').innerHTML = this.value;
        }

        function sendThrustValues() {
            const data = {
                fl: parseInt(document.getElementById('motorFL').value),
                fr: parseInt(document.getElementById('motorFR').value),
                bl: parseInt(document.getElementById('motorBL').value),
                br: parseInt(document.getElementById('motorBR').value),
                global: parseFloat(document.getElementById('globalThrust').value) / 100
            };
            
            fetch('/control', {
                method: 'POST',
                headers: {'Content-Type': 'application/json'},
                body: JSON.stringify(data)
            })
            .then(response => response.text())
            .then(data => {
                document.getElementById('status').innerHTML = 'Thrust Applied';
                console.log('Success:', data);
            })
            .catch(error => {
                document.getElementById('status').innerHTML = 'Error';
                console.error('Error:', error);
            });
        }

        function setAllMotors() {
            const value = document.getElementById('globalThrust').value * 2.55; // Convert percentage to 0-255
            document.getElementById('motorFL').value = value;
            document.getElementById('motorFR').value = value;
            document.getElementById('motorBL').value = value;
            document.getElementById('motorBR').value = value;
            
            // Update displays
            document.getElementById('valueFL').innerHTML = Math.round(value);
            document.getElementById('valueFR').innerHTML = Math.round(value);
            document.getElementById('valueBL').innerHTML = Math.round(value);
            document.getElementById('valueBR').innerHTML = Math.round(value);
        }

        function emergencyStop() {
            fetch('/emergency', {method: 'POST'})
            .then(response => response.text())
            .then(data => {
                document.getElementById('status').innerHTML = 'EMERGENCY STOP';
                // Reset all sliders
                document.getElementById('globalThrust').value = 0;
                document.getElementById('motorFL').value = 0;
                document.getElementById('motorFR').value = 0;
                document.getElementById('motorBL').value = 0;
                document.getElementById('motorBR').value = 0;
                // Update displays
                document.getElementById('globalValue').innerHTML = '0%';
                document.getElementById('valueFL').innerHTML = '0';
                document.getElementById('valueFR').innerHTML = '0';
                document.getElementById('valueBL').innerHTML = '0';
                document.getElementById('valueBR').innerHTML = '0';
            });
        }

        // Auto-refresh status every 2 seconds
        setInterval(function() {
            fetch('/status')
            .then(response => response.json())
            .then(data => {
                if(document.getElementById('status').innerHTML !== 'EMERGENCY STOP') {
                    document.getElementById('status').innerHTML = 'Connected';
                }
            });
        }, 2000);
    </script>
</body>
</html>
)rawliteral";
  
  server.send(200, "text/html", html);
}

void handleThrustControl() {
  if (server.hasArg("plain")) {
    DynamicJsonDocument doc(1024);
    deserializeJson(doc, server.arg("plain"));
    
    // Get individual motor values
    int fl = doc["fl"] | 0;
    int fr = doc["fr"] | 0;
    int bl = doc["bl"] | 0;
    int br = doc["br"] | 0;
    float global = doc["global"] | 0.0;
    
    // Apply global thrust multiplier
    thrust_fl = constrain((int)(fl * global), MIN_THRUST, SAFE_MAX);
    thrust_fr = constrain((int)(fr * global), MIN_THRUST, SAFE_MAX);
    thrust_bl = constrain((int)(bl * global), MIN_THRUST, SAFE_MAX);
    thrust_br = constrain((int)(br * global), MIN_THRUST, SAFE_MAX);
    
    // Apply thrust to motors directly
    setMotorThrust(0, thrust_fl); // Front Left
    setMotorThrust(1, thrust_fr); // Front Right
    setMotorThrust(2, thrust_bl); // Back Left
    setMotorThrust(3, thrust_br); // Back Right
    
    // Debug output
    Serial.println("Thrust values applied:");
    Serial.printf("FL: %d, FR: %d, BL: %d, BR: %d\n", thrust_fl, thrust_fr, thrust_bl, thrust_br);
    Serial.printf("Global multiplier: %.2f\n", global);
    
    server.send(200, "text/plain", "Thrust values applied successfully");
  } else {
    server.send(400, "text/plain", "Bad Request - No JSON data");
  }
}

void handleStatus() {
  DynamicJsonDocument doc(512);
  doc["fl"] = thrust_fl;
  doc["fr"] = thrust_fr;
  doc["bl"] = thrust_bl;
  doc["br"] = thrust_br;
  doc["wifi_strength"] = WiFi.RSSI();
  doc["ip"] = WiFi.localIP().toString();
  doc["status"] = "running";
  
  String response;
  serializeJson(doc, response);
  server.send(200, "application/json", response);
}

void handleEmergencyStop() {
  stopAllMotors();
  Serial.println("EMERGENCY STOP ACTIVATED!");
  server.send(200, "text/plain", "Emergency stop activated - all motors stopped");
}

void handleNotFound() {
  server.send(404, "text/plain", "Page not found");
}

void setMotorThrust(int motor_index, int thrust_value) {
  // Ensure thrust value is within safe limits
  thrust_value = constrain(thrust_value, MIN_THRUST, SAFE_MAX);
  
  // Apply PWM to the specific motor pin
  switch(motor_index) {
    case 0: // Front Left
      ledcWrite(MOTOR_FL, thrust_value);
      break;
    case 1: // Front Right
      ledcWrite(MOTOR_FR, thrust_value);
      break;
    case 2: // Back Left
      ledcWrite(MOTOR_BL, thrust_value);
      break;
    case 3: // Back Right
      ledcWrite(MOTOR_BR, thrust_value);
      break;
    default:
      Serial.println("Invalid motor index");
      break;
  }
}

void stopAllMotors() {
  thrust_fl = 0;
  thrust_fr = 0;
  thrust_bl = 0;
  thrust_br = 0;
  
  // Stop all motors directly
  ledcWrite(MOTOR_FL, 0);
  ledcWrite(MOTOR_FR, 0);
  ledcWrite(MOTOR_BL, 0);
  ledcWrite(MOTOR_BR, 0);
  
  Serial.println("All motors stopped");
}
