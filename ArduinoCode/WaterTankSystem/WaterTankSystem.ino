#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <math.h>
#include <time.h>
#include "tank_roots.h"
#include <string.h>

#if __has_include("secrets.h")
#include "secrets.h"
#endif

// ========================================
// WiFi & Dashboard Configuration
// Put your real credentials in secrets.h (gitignored) so they are never pushed to GitHub.
// ========================================
#ifndef STASSID
#define STASSID "YOUR_2.4GHZ_WIFI_NAME"
#endif
#ifndef STAPSK
#define STAPSK  "YOUR_WIFI_PASSWORD"
#endif
#ifndef DASHBOARD_URL
#define DASHBOARD_URL "https://YOUR-APP-NAME.onrender.com/api/update"
#endif
#ifndef API_KEY
#define API_KEY ""
#endif

const char* ssid = STASSID;
const char* password = STAPSK;
const char* hostname = "water-tank-esp32c3";
const char* dashboard_url = DASHBOARD_URL;
const char* api_key = API_KEY;

// ========================================
// Hardware Pins (ESP32-C3 + SR04M-2)
// ========================================
#define TRIG_PIN 4
#define ECHO_PIN 3

// ========================================
// Tank Calibration (adjust to your tank)
// Note: SR04M-2 minimum reliable range is 25 cm.
// Keep SENSOR_TO_FULL_CM >= MIN_DISTANCE.
// ========================================
const float SENSOR_TO_BOTTOM_CM = 150.0;  // Distance from sensor to empty tank bottom (cm)
const float SENSOR_TO_FULL_CM = 30.0;     // Distance from sensor to full water surface (cm)
const float FULL_WATER_HEIGHT_CM = SENSOR_TO_BOTTOM_CM - SENSOR_TO_FULL_CM;
const float LOW_WATER_HEIGHT_CM = 20.0;   // Low water threshold for LOW_STABLE status (cm)

// ========================================
// Sensor & Filter Settings
// ========================================
const float MIN_DISTANCE = 25.0;
const float MAX_DISTANCE = 600.0;
const unsigned long SAMPLE_DELAY = 100;
const unsigned long PUBLISH_INTERVAL = 5000;  // Send HTTPS update every 5 seconds

const int SAMPLES = 9;
const int MIN_VALID = 5;
const float OUTLIER_LIMIT = 2.0;
const float ALPHA = 0.05;
const int SENSOR_ERROR_THRESHOLD = 10;    // Consecutive invalid cycles before SENSOR_ERROR

// ========================================
// State
// ========================================
float readings[SAMPLES];
int bufferIndex = 0;
int filled = 0;

float filteredDistance = NAN;
int consecutiveErrors = 0;

unsigned long lastSampleTime = 0;
unsigned long lastPublishTime = 0;

// Forward declarations
float readDistance();
void updateDistanceFilter();
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info);
void setupWiFi();
void ensureWiFiConnected();
bool sendJsonPost(WiFiClient& transport, const char* payload);
bool postTankStatus(float distance, float waterHeight, int level, const char* status);

// ========================================
// Read sensor (SR04M-2)
// ========================================
float readDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(5);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(300);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration = pulseIn(ECHO_PIN, HIGH, 100000);

  if (duration == 0) {
    return NAN;
  }

  float distance = duration / 58.0;

  if (distance < MIN_DISTANCE || distance > MAX_DISTANCE) {
    return NAN;
  }

  return distance;
}

// ========================================
// Sample & Filter (Median + Outlier Rejection + EMA)
// ========================================
void updateDistanceFilter() {
  float raw = readDistance();

  // Store latest reading
  readings[bufferIndex] = raw;
  bufferIndex = (bufferIndex + 1) % SAMPLES;

  if (filled < SAMPLES) {
    filled++;
  }

  if (filled < SAMPLES) {
    return;
  }

  // Collect valid samples
  float sorted[SAMPLES];
  int count = 0;

  for (int i = 0; i < SAMPLES; i++) {
    if (!isnan(readings[i])) {
      sorted[count++] = readings[i];
    }
  }

  if (count < MIN_VALID) {
    if (consecutiveErrors < SENSOR_ERROR_THRESHOLD) {
      consecutiveErrors++;
    }
    Serial.println("ERROR: Insufficient readings");
    return;
  }

  // Sort samples
  for (int i = 0; i < count - 1; i++) {
    for (int j = i + 1; j < count; j++) {
      if (sorted[i] > sorted[j]) {
        float temp = sorted[i];
        sorted[i] = sorted[j];
        sorted[j] = temp;
      }
    }
  }

  // Calculate median
  float median;
  if (count % 2 == 0) {
    median = (sorted[count / 2 - 1] + sorted[count / 2]) / 2.0;
  } else {
    median = sorted[count / 2];
  }

  // Reject outliers
  float sum = 0;
  int accepted = 0;

  for (int i = 0; i < count; i++) {
    if (fabs(sorted[i] - median) <= OUTLIER_LIMIT) {
      sum += sorted[i];
      accepted++;
    }
  }

  if (accepted < MIN_VALID) {
    if (consecutiveErrors < SENSOR_ERROR_THRESHOLD) {
      consecutiveErrors++;
    }
    Serial.println("ERROR: Unstable readings");
    return;
  }

  float average = sum / accepted;

  // Slow exponential smoothing
  if (isnan(filteredDistance)) {
    filteredDistance = average;
  } else {
    filteredDistance = ALPHA * average + (1.0 - ALPHA) * filteredDistance;
  }

  consecutiveErrors = 0;

  // Display results
  Serial.print("Raw: ");
  if (isnan(raw)) {
    Serial.print("Invalid");
  } else {
    Serial.print(raw, 2);
  }

  Serial.print(" | Median: ");
  Serial.print(median, 2);

  Serial.print(" | Filtered: ");
  Serial.print(filteredDistance, 1);
  Serial.println(" cm");
}

// ========================================
// WiFi & HTTPS Helpers
// ========================================
void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    Serial.print("\nWiFi connected! IP Address: ");
    Serial.println(WiFi.localIP());
  } else if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    Serial.print("\nWiFi disconnected (reason=");
    Serial.print(info.wifi_sta_disconnected.reason);
    Serial.println(")");
  }
}

void setupWiFi() {
  Serial.print("Connecting to WiFi: ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.setHostname(hostname);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent(onWiFiEvent);

  WiFi.begin(ssid, password);
  // ESP32-C3 (especially SuperMini) often fails to connect at default 19.5 dBm TX power
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi connection timed out. Scanning visible 2.4 GHz networks...");
    WiFi.disconnect(false);
    delay(100);
    int n = WiFi.scanNetworks();
    if (n <= 0) {
      Serial.println("No 2.4 GHz WiFi networks found!");
    } else {
      for (int i = 0; i < n; i++) {
        Serial.print("  ");
        Serial.print(WiFi.SSID(i));
        Serial.print(" (RSSI: ");
        Serial.print(WiFi.RSSI(i));
        Serial.println(" dBm)");
      }
    }
    WiFi.scanDelete();

    WiFi.begin(ssid, password);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
  }
}

void ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  static unsigned long lastReconnectAttempt = 0;
  unsigned long now = millis();

  if (now - lastReconnectAttempt >= 15000) {
    lastReconnectAttempt = now;
    Serial.println("WiFi disconnected, attempting reconnect...");
    WiFi.disconnect(false);
    delay(100);
    WiFi.begin(ssid, password);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
  }
}

bool sendJsonPost(WiFiClient& transport, const char* payload) {
  HTTPClient http;
  http.setTimeout(8000);
  http.setReuse(false);

  if (!http.begin(transport, dashboard_url)) {
    Serial.println("HTTP begin failed");
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  if (api_key[0] != '\0') {
    http.addHeader("X-API-Key", api_key);
  }

  int httpCode = http.POST((uint8_t*)payload, strlen(payload));
  http.end();

  if (httpCode >= 200 && httpCode < 300) {
    Serial.print("POST OK (");
    Serial.print(httpCode);
    Serial.print(") -> ");
    Serial.println(payload);
    return true;
  }

  Serial.print("POST failed, HTTP code=");
  Serial.println(httpCode);
  if (httpCode == 401) {
    Serial.println("Check that API_KEY in secrets.h matches Render's API_KEY!");
  }
  return false;
}

bool postTankStatus(float distance, float waterHeight, int level, const char* status) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected; skipping POST");
    return false;
  }

  if (isnan(distance) || isinf(distance)) {
    distance = 0.0f;
  }
  if (isnan(waterHeight) || isinf(waterHeight)) {
    waterHeight = 0.0f;
  }

  char payload[256];
  snprintf(
      payload,
      sizeof(payload),
      "{\"distance_cm\":%.2f,\"water_height_cm\":%.2f,\"level\":%d,"
      "\"status\":\"%s\",\"red_sensor_confirmed\":\"NO_WATER\",\"motor\":\"OFF\"}",
      distance,
      waterHeight,
      level,
      status);

  if (strncmp(dashboard_url, "https://", 8) == 0) {
    WiFiClientSecure secureClient;
    if (time(nullptr) < 1704067200) {
      Serial.println("Waiting for network time before HTTPS");
      return false;
    }
    secureClient.setCACert(TANK_ROOTS);
    return sendJsonPost(secureClient, payload);
  }

  if (api_key[0]) {
    Serial.println("Refusing to send API key without HTTPS");
    return false;
  }
  WiFiClient plainClient;
  return sendJsonPost(plainClient, payload);
}

// ========================================
// Setup
// ========================================
void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);

  for (int i = 0; i < SAMPLES; i++) {
    readings[i] = NAN;
  }

  delay(1000);
  Serial.println();
  Serial.println("Water Level - ESP32-C3 + SR04M-2 (Slow Filter + Direct HTTPS)");
  Serial.print("Target URL: ");
  Serial.println(dashboard_url);

  setupWiFi();
  configTime(0, 0, "pool.ntp.org", "time.google.com");

  unsigned long now = millis();
  lastSampleTime = now;
  lastPublishTime = now;

  Serial.println("Setup complete");
}

// ========================================
// Main loop
// ========================================
void loop() {
  ensureWiFiConnected();

  unsigned long now = millis();

  // Sample SR04M-2 at fixed interval
  if (now - lastSampleTime >= SAMPLE_DELAY) {
    lastSampleTime = now;
    updateDistanceFilter();
  }

  // Send latest filtered reading to Render dashboard via HTTPS POST
  if (now - lastPublishTime >= PUBLISH_INTERVAL) {
    lastPublishTime = now;

    // Wait for initial rolling buffer warm-up
    if (filled < SAMPLES) {
      return;
    }

    if (consecutiveErrors >= SENSOR_ERROR_THRESHOLD) {
      float reportedDistance = isnan(filteredDistance) ? 0.0f : filteredDistance;
      postTankStatus(reportedDistance, 0.0f, 0, "SENSOR_ERROR");
      return;
    }

    if (isnan(filteredDistance)) {
      return;
    }

    float waterHeight = SENSOR_TO_BOTTOM_CM - filteredDistance;
    if (waterHeight < 0.0f) {
      waterHeight = 0.0f;
    }
    if (waterHeight > FULL_WATER_HEIGHT_CM) {
      waterHeight = FULL_WATER_HEIGHT_CM;
    }

    int waterLevel = 0;
    if (FULL_WATER_HEIGHT_CM > 0.0f) {
      waterLevel = (int)lroundf((waterHeight / FULL_WATER_HEIGHT_CM) * 100.0f);
      if (waterLevel < 0) waterLevel = 0;
      if (waterLevel > 100) waterLevel = 100;
    }

    const char* status = "NORMAL";
    if (waterHeight >= FULL_WATER_HEIGHT_CM) {
      status = "TARGET_FULL_STABLE";
    } else if (waterHeight <= LOW_WATER_HEIGHT_CM) {
      status = "LOW_STABLE";
    }

    postTankStatus(filteredDistance, waterHeight, waterLevel, status);
  }
}
