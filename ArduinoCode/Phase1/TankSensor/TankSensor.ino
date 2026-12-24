// ESP32-C3 + SR04M-2. Send signed readings to PumpController.
#include <Arduino.h>
#include <WiFi.h>

#include <ESPmDNS.h>
#include <math.h>
#include "secrets.h"


const char* ssid = STASSID;
const char* password = STAPSK;
const char* hostname = "tank-sensor";

bool mdnsRunning = false;
unsigned long lastValidTime = 0;

// Hardware Pins (ESP32-C3 + SR04M-2)
// ========================================
#define TRIG_PIN 4
#define ECHO_PIN 3

// ========================================
// Tank Calibration (adjust to your tank)
// Note: SR04M-2 minimum reliable range is 25 cm.
// Keep SENSOR_TO_FULL_CM >= MIN_DISTANCE.
// ========================================
constexpr float SENSOR_TO_BOTTOM_CM = 150.0;  // Distance from sensor to empty tank bottom (cm)
constexpr float SENSOR_TO_FULL_CM = 30.0;     // Distance from sensor to full water surface (cm)
static_assert(SENSOR_TO_BOTTOM_CM > SENSOR_TO_FULL_CM && SENSOR_TO_FULL_CM >= 25 && SENSOR_TO_BOTTOM_CM <= 600, "Check tank calibration");
const float FULL_WATER_HEIGHT_CM = SENSOR_TO_BOTTOM_CM - SENSOR_TO_FULL_CM;


// ========================================
// Sensor & Filter Settings
// ========================================
const float MIN_DISTANCE = 25.0;
const float MAX_DISTANCE = 600.0;
const unsigned long SAMPLE_DELAY = 100;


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
  if (isnan(filteredDistance) || consecutiveErrors >= SENSOR_ERROR_THRESHOLD) {
    filteredDistance = average;
  } else {
    filteredDistance = ALPHA * average + (1.0 - ALPHA) * filteredDistance;
  }

  consecutiveErrors = 0;
  lastValidTime = millis();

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
// Home Wi-Fi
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

#include "Publish.h"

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
  Serial.println("Water Level - ESP32-C3 + SR04M-2 (Local Wi-Fi)");


  setupWiFi();

}

void loop() {
  ensureWiFiConnected();
  unsigned long now = millis();
  if (now - lastSampleTime >= SAMPLE_DELAY) {
    lastSampleTime = now;
    updateDistanceFilter();
  }
  static unsigned long lastSend = 0;
  if (WiFi.status() == WL_CONNECTED && now - lastSend >= 2000) {
    if (!mdnsRunning && !strlen(CONTROLLER_IP)) mdnsRunning = MDNS.begin(hostname);
    if (!publishReading()) {
      controller = IPAddress();
      Serial.println("Report failed. Check controller IP and shared key.");
    }
    lastSend = millis();
  } else if (WiFi.status()!=WL_CONNECTED && mdnsRunning) {
    MDNS.end();
    mdnsRunning = false;
    controller = IPAddress();
  }
  delay(1);
}
