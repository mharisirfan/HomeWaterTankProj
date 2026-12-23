#pragma once
// Copy to secrets.h, which is gitignored. Never publish your actual credentials.
constexpr char STASSID[] = "YOUR_WIFI_NAME";
constexpr char STAPSK[] = "YOUR_WIFI_PASSWORD";
constexpr char TUYA_LOCAL_KEY[] = "REPLACE_WITH_LOCAL_KEY";
constexpr bool ENABLE_TUYA_CONTROL = false; // false = simulation; real control only on safe unloaded bench
constexpr unsigned MAX_RUN_SECONDS = 60;
// Preserve the existing TankLocal example values; calibrate for the actual tank.
constexpr float SENSOR_TO_BOTTOM_CM = 150.0f;
constexpr float SENSOR_TO_FULL_CM = 30.0f;
