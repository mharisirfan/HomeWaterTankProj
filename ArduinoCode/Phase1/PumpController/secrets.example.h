#pragma once
#define STASSID "YOUR_WIFI"
#define STAPSK "YOUR_PASSWORD"
#define SENSOR_KEY "CHANGE_ME"
#define DASHBOARD_PASSWORD "CHANGE_ME"

// Bench test defaults. Only enable the output after checking the module.
#define ENABLE_RELAY false
#define RELAY_PIN 5
#define RELAY_ACTIVE_LOW true
#define MAX_RUN_SECONDS 60
#define HIGH_STOP_PERCENT 95
// Optional dry normally-closed contact from GPIO 4 to GND. Open = stop.
#define USE_STOP_SWITCH false
#define STOP_PIN 4
