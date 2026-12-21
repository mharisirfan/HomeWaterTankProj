#pragma once
// Save a local copy as secrets.h. Do not commit credentials.
#define STASSID "YOUR_WIFI_NAME"
#define STAPSK "YOUR_WIFI_PASSWORD"
#define DASHBOARD_PASSWORD "CHANGE_ME"  // Set at least 12 characters. Username is tank.
#define SENSOR_IP ""   // Optional, e.g. "192.168.1.62" if watertank.local fails

// Bench test only. Keep all six contact terminals empty.
#define ENABLE_RELAY true   // false for display-only simulation
#define MAX_RUN_SECONDS 60
#define HIGH_STOP_PERCENT 95
#define USE_STOP_SWITCH false
#define STOP_PIN 4
