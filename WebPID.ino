#include <WiFi.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_MPU6050.h>

// WiFi credentials
const char* ssid = "ScratV25";
const char* password = "abcd1234";

WebServer server(80);
Adafruit_MPU6050 mpu;

// Motor pins
const int MOTOR_L = 4;
const int MOTOR_R = 5;

// PID parameters
float Kp = 1.0, Ki = 0.0, Kd = 0.0;
float setpoint = 0.0;  // desired roll (level)
float integral = 0.0, prevError = 0.0;

// Throttle (0–255)
int throttle = 0;

// MPU6050 I2C pins for LiteWing ESP32
const int MPU6050_SDA = 11;
const int MPU6050_SCL = 10;

// Calibration offset
float rollOffset = 0.0;

// Function to get roll angle from IMU
float getRollAngle() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  // Simplified roll calculation from accelerometer
  float roll = atan2(-a.acceleration.x, a.acceleration.z) * 180.0 / PI;
  return roll - rollOffset; // Apply the calibration offset
}

// PWM setup
const int freq = 1000, resolution = 8;

void setup() {
  Serial.begin(115200);

  // Setup PWM
  ledcSetup(0, freq, resolution);
  ledcAttachPin(MOTOR_L, 0);
  ledcSetup(1, freq, resolution);
  ledcAttachPin(MOTOR_R, 1);

  // Initialize MPU6050 with correct I2C pins
  Serial.println("Initializing MPU6050...");
  Wire.begin(MPU6050_SDA, MPU6050_SCL);
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip");
    while (1) {
      delay(10);
    }
  }
  mpu.setAccelerometerRange(MPU6050_RANGE_8_G);
  mpu.setGyroRange(MPU6050_RANGE_500_DEG);
  mpu.setFilterBandwidth(MPU6050_BAND_21_HZ);
  Serial.println("MPU6050 Ready! ✅");

  // --- IMU Calibration ---
  Serial.println("Calibrating IMU. Keep the drone level...");
  float sumRoll = 0;
  int numReadings = 1000;
  for (int i = 0; i < numReadings; i++) {
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);
    sumRoll += atan2(-a.acceleration.x, a.acceleration.z) * 180.0 / PI;
    delay(2); // Wait a bit between readings
  }
  rollOffset = sumRoll / numReadings;
  Serial.printf("Calibration complete. Default roll offset: %.2f degrees\n", rollOffset);
  // --- End of Calibration ---

  WiFi.begin(ssid, password);
  Serial.print("Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConnected: " + WiFi.localIP().toString());

  // Web routes
  server.on("/", handleRoot);
  server.on("/update", HTTP_POST, handleUpdate);
  server.begin();
}

void loop() {
  server.handleClient();

  // Run PID loop at ~200Hz
  static unsigned long lastTime = 0;
  if (micros() - lastTime >= 5000) { // 5000µs = 200Hz
    lastTime = micros();
    runPID();
  }
}

void runPID() {
  float roll = getRollAngle();
  float error = setpoint - roll;
  integral += error * 0.005;
  float derivative = (error - prevError) / 0.005;
  float output = Kp * error + Ki * integral + Kd * derivative;
  prevError = error;

  // Motor mixing
  int left = constrain(throttle - output, 0, 255);
  int right = constrain(throttle + output, 0, 255);

  ledcWrite(0, left);
  ledcWrite(1, right);

  Serial.printf("Roll=%.2f Err=%.2f Out=%.2f L=%d R=%d\n", roll, error, output, left, right);
}

void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html><html><head>
<title>PID Tuning</title>
<style>
  body {
    font-family: Arial;
    text-align: center;
    background: #111;
    color: #eee;
  }
  input {
    width: 100px;
    margin: 5px;
  }
  button {
    padding: 10px;
    margin: 10px;
  }
</style></head><body>
<h1>Roll PID Control</h1>
<form action='/update' method='post'>
  Throttle: <input type='number' name='throttle' value='0' min='0' max='255'><br>
  Kp: <input type='text' name='Kp' value='1.0'><br>
  Ki: <input type='text' name='Ki' value='0.0'><br>
  Kd: <input type='text' name='Kd' value='0.0'><br>
  <input type='submit' value='Update'>
</form>
</body></html>
)rawliteral";
  server.send(200, "text/html", html);
}

void handleUpdate() {
  if (server.hasArg("throttle")) throttle = server.arg("throttle").toInt();
  if (server.hasArg("Kp")) Kp = server.arg("Kp").toFloat();
  if (server.hasArg("Ki")) Ki = server.arg("Ki").toFloat();
  if (server.hasArg("Kd")) Kd = server.arg("Kd").toFloat();

  server.sendHeader("Location", "/");
  server.send(303); // redirect
}
