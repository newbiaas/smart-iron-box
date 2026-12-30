#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <Wire.h>
#include <ESP32Servo.h>
#include <max6675.h>

// =====================================================
// CAMERA PINS
// =====================================================

#define PWDN_GPIO_NUM    -1
#define RESET_GPIO_NUM   -1

#define XCLK_GPIO_NUM    15
#define SIOD_GPIO_NUM     4
#define SIOC_GPIO_NUM     5

#define Y9_GPIO_NUM      16
#define Y8_GPIO_NUM      17
#define Y7_GPIO_NUM      18
#define Y6_GPIO_NUM      12
#define Y5_GPIO_NUM      10
#define Y4_GPIO_NUM       8
#define Y3_GPIO_NUM       9
#define Y2_GPIO_NUM      11

#define VSYNC_GPIO_NUM    6
#define HREF_GPIO_NUM     7
#define PCLK_GPIO_NUM    13

// =====================================================
// WIFI
// =====================================================

const char* ssid = "SAMPLE";
const char* password = "SAMPLE";

WebServer server(80);

// =====================================================
// OTHER PINS
// =====================================================

// MOSFET control
#define MOSFET_PIN 39

// Servos
#define SERVO1_PIN 1
#define SERVO2_PIN 2
#define SERVO3_PIN 3
// Buzzer
#define BUZZER_PIN 46

// MPU6050
#define MPU_SDA 40
#define MPU_SCL 41
#define MPU_ADDR 0x68

// MAX6675
#define MAX_SO  14
#define MAX_CS  42
#define MAX_SCK 45

// =====================================================
// OBJECTS
// =====================================================

Servo servo1;
Servo servo2;
Servo servo3;

MAX6675 thermocouple(
  MAX_SCK,
  MAX_CS,
  MAX_SO
);

// =====================================================
// AI DATA
// =====================================================

String receivedFabric = "Waiting...";
float receivedTemp = 0;

unsigned long lastAIUpdate = 0;

// =====================================================
// TEMPERATURE
// =====================================================

float currentTemp = 0;
unsigned long lastTempRead = 0;

// =====================================================
// MPU6050
// =====================================================

int16_t oldAX = 0;
int16_t oldAY = 0;
int16_t oldAZ = 0;

bool motionDetected = false;
bool warningActive = false;
bool safetyLifted = false;
bool movementConfirmed = false;

unsigned long stationaryStart = 0;
unsigned long movementStart = 0;

int movementCount = 0;

#define MOTION_THRESHOLD 2500
#define WARNING_TIME 3000
#define MOVEMENT_CONFIRM_COUNT 5

// =====================================================
// CAMERA WEB PAGE
// =====================================================

void handleRoot() {

  server.sendHeader(
    "Access-Control-Allow-Origin",
    "*"
  );

  server.send(
    200,
    "text/html",
    R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <title>Smart Iron Box</title>
</head>

<body>

<h2>Smart Iron Box</h2>

<p>
Fabric:
<span id="fabric">Waiting...</span>
</p>

<p>
Target Temperature:
<span id="target">---</span> °C
</p>

<p>
Current Temperature:
<span id="current">---</span> °C
</p>

<p>
Heater:
<strong>SOFTWARE LOCKED OFF</strong>
</p>

<img
  src="/capture"
  style="width:100%;max-width:640px;"
>

<br><br>

<button onclick="location.reload()">
Refresh
</button>

</body>
</html>
)rawliteral"
  );
}

// =====================================================
// CAMERA CAPTURE
// =====================================================

void handleCapture() {

  camera_fb_t *fb =
    esp_camera_fb_get();

  if (!fb) {

    server.send(
      500,
      "text/plain",
      "Camera capture failed"
    );

    return;
  }

  uint16_t width = fb->width;
  uint16_t height = fb->height;

  uint32_t rowSize =
    (width * 3 + 3) & ~3;

  uint32_t imageSize =
    rowSize * height;

  uint32_t fileSize =
    54 + imageSize;

  uint8_t header[54] = {0};

  header[0] = 'B';
  header[1] = 'M';

  header[2] = fileSize;
  header[3] = fileSize >> 8;
  header[4] = fileSize >> 16;
  header[5] = fileSize >> 24;

  header[10] = 54;
  header[14] = 40;

  header[18] = width;
  header[19] = width >> 8;

  header[22] = height;
  header[23] = height >> 8;

  header[26] = 1;
  header[28] = 24;

  header[34] = imageSize;
  header[35] = imageSize >> 8;
  header[36] = imageSize >> 16;
  header[37] = imageSize >> 24;

  WiFiClient client =
    server.client();

  client.print(
    "HTTP/1.1 200 OK\r\n"
  );

  client.print(
    "Content-Type: image/bmp\r\n"
  );

  client.print(
    "Access-Control-Allow-Origin: *\r\n"
  );

  client.print(
    "Cache-Control: no-cache\r\n"
  );

  client.print(
    "Connection: close\r\n"
  );

  client.print(
    "\r\n"
  );

  client.write(
    header,
    54
  );

  uint16_t *pixels =
    (uint16_t *)fb->buf;

  uint8_t row[480];

  for (
    int y = height - 1;
    y >= 0;
    y--
  ) {

    int pos = 0;

    for (
      int x = 0;
      x < width;
      x++
    ) {

      uint16_t pixel =
        pixels[y * width + x];

      // RGB565 byte swap
      pixel =
        (pixel >> 8) |
        (pixel << 8);

      uint8_t r =
        ((pixel >> 11) & 0x1F) << 3;

      uint8_t g =
        ((pixel >> 5) & 0x3F) << 2;

      uint8_t b =
        (pixel & 0x1F) << 3;

      row[pos++] = b;
      row[pos++] = g;
      row[pos++] = r;
    }

    while (pos < rowSize) {
      row[pos++] = 0;
    }

    client.write(
      row,
      rowSize
    );
  }

  esp_camera_fb_return(fb);
}

// =====================================================
// AI RESULT RECEIVER
// =====================================================

void handleFabric() {

  if (server.hasArg("fabric")) {

    receivedFabric =
      server.arg("fabric");
  }

  if (server.hasArg("temp")) {

    receivedTemp =
      server.arg("temp").toFloat();
  }

  lastAIUpdate =
    millis();

  server.sendHeader(
    "Access-Control-Allow-Origin",
    "*"
  );

  server.send(
    200,
    "text/plain",
    "AI result received"
  );

  Serial.println();
  Serial.println(
    "========== AI RESULT =========="
  );

  Serial.print(
    "Fabric: "
  );

  Serial.println(
    receivedFabric
  );

  Serial.print(
    "Target Temperature: "
  );

  Serial.print(
    receivedTemp
  );

  Serial.println(
    " C"
  );

  Serial.println(
    "==============================="
  );
}

// =====================================================
// MPU6050
// =====================================================

void writeMPU(
  byte reg,
  byte value
) {

  Wire.beginTransmission(
    MPU_ADDR
  );

  Wire.write(reg);
  Wire.write(value);

  Wire.endTransmission();
}


void readMPU(
  int16_t &ax,
  int16_t &ay,
  int16_t &az
) {

  Wire.beginTransmission(
    MPU_ADDR
  );

  Wire.write(0x3B);

  Wire.endTransmission(
    false
  );

  Wire.requestFrom(
    MPU_ADDR,
    6,
    true
  );

  ax =
    Wire.read() << 8 |
    Wire.read();

  ay =
    Wire.read() << 8 |
    Wire.read();

  az =
    Wire.read() << 8 |
    Wire.read();
}

// =====================================================
// MOTION + SAFETY SERVO
// =====================================================
void checkMotion() {

  int16_t ax, ay, az;

  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  Wire.endTransmission(false);

  Wire.requestFrom(MPU_ADDR, 6, true);

  if (Wire.available() >= 6) {

    ax = (Wire.read() << 8) | Wire.read();
    ay = (Wire.read() << 8) | Wire.read();
    az = (Wire.read() << 8) | Wire.read();

    int diffX = abs(ax - oldAX);
    int diffY = abs(ay - oldAY);
    int diffZ = abs(az - oldAZ);

    bool movementNow =
      diffX > MOTION_THRESHOLD ||
      diffY > MOTION_THRESHOLD ||
      diffZ > MOTION_THRESHOLD;

    // ==============================
    // MOVEMENT DETECTED
    // ==============================

    if (movementNow) {

      movementCount++;

      // Require several consecutive movement readings
      if (movementCount >= MOVEMENT_CONFIRM_COUNT) {

        motionDetected = true;

        warningActive = false;
        safetyLifted = false;

        stationaryStart = 0;
        movementCount = 0;

        digitalWrite(BUZZER_PIN, LOW);

        servo1.write(0);
        servo2.write(0);
        servo3.write(0);

        Serial.println("REAL MOVEMENT CONFIRMED");
        Serial.println("SAFETY LIFT RETURNED TO NORMAL");
      }

    }

    // ==============================
    // NO MOVEMENT
    // ==============================

    else {

      movementCount = 0;
      motionDetected = false;

      // Start stationary timer
      if (!warningActive && !safetyLifted) {

        warningActive = true;
        stationaryStart = millis();

        digitalWrite(BUZZER_PIN, HIGH);

        Serial.println("IRON STATIONARY - WARNING");
      }

      // 3 seconds stationary
      if (warningActive &&
          millis() - stationaryStart >= WARNING_TIME) {

        digitalWrite(BUZZER_PIN, LOW);

        servo1.write(90);
        servo2.write(90);
        servo3.write(90);

        safetyLifted = true;
        warningActive = false;

        Serial.println("SAFETY LIFT ACTIVATED");
      }
    }

    // Save readings
    oldAX = ax;
    oldAY = ay;
    oldAZ = az;
  }
}

// =====================================================
// TEMPERATURE
// =====================================================

void readTemperature() {

  if (
    millis() -
    lastTempRead >=
    1000
  ) {

    lastTempRead =
      millis();

    currentTemp =
      thermocouple.readCelsius();

    Serial.print(
      "Current Temperature: "
    );

    Serial.print(
      currentTemp
    );

    Serial.println(
      " C"
    );
  }
}

// =====================================================
// HEATER SAFETY LOCK
// =====================================================

void heaterSafetyLock() {

  // NEVER activate heater
  // during this integration stage.

  digitalWrite(
    MOSFET_PIN,
    LOW
  );
}

// =====================================================
// STATUS
// =====================================================

void printStatus() {

  static unsigned long
    lastStatus = 0;

  if (
    millis() -
    lastStatus < 3000
  ) {
    return;
  }

  lastStatus =
    millis();

  Serial.println();
  Serial.println(
    "------------ STATUS ------------"
  );

  Serial.print(
    "Fabric: "
  );

  Serial.println(
    receivedFabric
  );

  Serial.print(
    "Target: "
  );

  Serial.print(
    receivedTemp
  );

  Serial.println(
    " C"
  );

  Serial.print(
    "Current: "
  );

  Serial.print(
    currentTemp
  );

  Serial.println(
    " C"
  );

  Serial.print(
    "Motion: "
  );

  Serial.println(
    motionDetected ?
    "YES" :
    "NO"
  );

  Serial.print(
    "Safety Lift: "
  );

  Serial.println(
    safetyLifted ?
    "ACTIVE" :
    "NORMAL"
  );

  Serial.println(
    "Heater: LOCKED OFF"
  );

  Serial.println(
    "--------------------------------"
  );
}

// =====================================================
// SETUP
// =====================================================

void setup() {

  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println(
    "================================="
  );

  Serial.println(
    "     SMART IRON BOX"
  );

  Serial.println(
    "     FULL INTEGRATION"
  );

  Serial.println(
    "================================="
  );

  // ===================================================
  // MOSFET
  // ===================================================

  pinMode(
    MOSFET_PIN,
    OUTPUT
  );

  digitalWrite(
    MOSFET_PIN,
    LOW
  );

  Serial.println(
    "MOSFET: OFF"
  );

  // ===================================================
  // BUZZER
  // ===================================================

  pinMode(
    BUZZER_PIN,
    OUTPUT
  );

  digitalWrite(
    BUZZER_PIN,
    LOW
  );

  // ===================================================
  // SERVOS
  // ===================================================

  servo1.attach(
    SERVO1_PIN
  );

  servo2.attach(
    SERVO2_PIN
  );
  servo3.attach(SERVO3_PIN);

  servo1.write(0);
  servo2.write(0);
  servo3.write(0);

  Serial.println(
    "SERVOS: READY"
  );

  // ===================================================
  // MPU6050
  // ===================================================
Wire.beginTransmission(MPU_ADDR);
Wire.write(0x3B);
Wire.endTransmission(false);

Wire.requestFrom(MPU_ADDR, 6, true);

if (Wire.available() >= 6) {
  oldAX = (Wire.read() << 8) | Wire.read();
  oldAY = (Wire.read() << 8) | Wire.read();
  oldAZ = (Wire.read() << 8) | Wire.read();
}

Serial.println("MPU6050 BASELINE INITIALIZED");
  Wire.begin(
    MPU_SDA,
    MPU_SCL
  );

  delay(100);

  writeMPU(
    0x6B,
    0x00
  );

  delay(100);

  readMPU(
    oldAX,
    oldAY,
    oldAZ
  );

  Serial.println(
    "MPU6050: READY"
  );

  // ===================================================
  // MAX6675
  // ===================================================

  delay(500);

  currentTemp =
    thermocouple.readCelsius();

  Serial.print(
    "MAX6675: "
  );

  Serial.print(
    currentTemp
  );

  Serial.println(
    " C"
  );

  // ===================================================
  // CAMERA
  // ===================================================

  camera_config_t config;

  config.ledc_channel =
    LEDC_CHANNEL_0;

  config.ledc_timer =
    LEDC_TIMER_0;

  config.pin_d0 =
    Y2_GPIO_NUM;

  config.pin_d1 =
    Y3_GPIO_NUM;

  config.pin_d2 =
    Y4_GPIO_NUM;

  config.pin_d3 =
    Y5_GPIO_NUM;

  config.pin_d4 =
    Y6_GPIO_NUM;

  config.pin_d5 =
    Y7_GPIO_NUM;

  config.pin_d6 =
    Y8_GPIO_NUM;

  config.pin_d7 =
    Y9_GPIO_NUM;

  config.pin_xclk =
    XCLK_GPIO_NUM;

  config.pin_pclk =
    PCLK_GPIO_NUM;

  config.pin_vsync =
    VSYNC_GPIO_NUM;

  config.pin_href =
    HREF_GPIO_NUM;

  config.pin_sccb_sda =
    SIOD_GPIO_NUM;

  config.pin_sccb_scl =
    SIOC_GPIO_NUM;

  config.pin_pwdn =
    PWDN_GPIO_NUM;

  config.pin_reset =
    RESET_GPIO_NUM;

  config.xclk_freq_hz =
    10000000;

  config.pixel_format =
    PIXFORMAT_RGB565;

  config.frame_size =
    FRAMESIZE_QQVGA;

  config.jpeg_quality =
    12;

  config.fb_count =
    1;

  config.grab_mode =
    CAMERA_GRAB_LATEST;

  config.fb_location =
    CAMERA_FB_IN_DRAM;

  esp_err_t err =
    esp_camera_init(
      &config
    );

  if (
    err != ESP_OK
  ) {

    Serial.printf(
      "Camera init failed: 0x%x\n",
      err
    );

    return;
  }

  Serial.println(
    "Camera initialized successfully!"
  );

  // ===================================================
  // WIFI
  // ===================================================

  Serial.println(
    "Connecting to Wi-Fi..."
  );

  WiFi.begin(
    ssid,
    password
  );

  while (
    WiFi.status() !=
    WL_CONNECTED
  ) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();
  Serial.println(
    "Wi-Fi connected!"
  );

  Serial.print(
    "ESP32 IP: "
  );

  Serial.println(
    WiFi.localIP()
  );

  // ===================================================
  // WEB SERVER
  // ===================================================

  server.on(
    "/",
    HTTP_GET,
    handleRoot
  );

  server.on(
    "/capture",
    HTTP_GET,
    handleCapture
  );

  server.on(
    "/fabric",
    HTTP_GET,
    handleFabric
  );

  server.begin();

  Serial.println(
    "Web server started!"
  );

  Serial.println();
  Serial.println(
    "================================="
  );

  Serial.println(
    "SYSTEM READY"
  );

  Serial.println(
    "HEATER: SOFTWARE LOCKED OFF"
  );

  Serial.println(
    "================================="
  );
}

// =====================================================
// LOOP
// =====================================================

void loop() {

  server.handleClient();

  readTemperature();

  checkMotion();

  heaterSafetyLock();

  printStatus();

  delay(20);
}
