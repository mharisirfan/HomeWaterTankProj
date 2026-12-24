# Water Tank on iPhone

The ESP32-C3 sends the filtered SR04M-2 reading to Render every five seconds over Wi-Fi. The Home Screen web app checks every two seconds while open. No PC, local MQTT broker, motor, or database is required. The process holds only the last 120 valid reports (about ten minutes). A restart clears them.

## Deploy once

1. In the [Render dashboard](https://dashboard.render.com/), select New → Blueprint. Connect just this private repository. Select the branch containing this guide and use the root render.yaml. Review that it creates one **Free** web service. Leave MQTT_BROKER unset. Keep one Gunicorn worker because readings are in memory.
2. Open the service URL followed by /health and check for ok=true. The first reading has not yet arrived if hasData=false. Keep the two generated environment values private. API_KEY is for the device. VIEWER_KEY is for viewing only.
3. Open ArduinoCode/WaterTankSystem/WaterTankSystem.ino with its adjacent tank_roots.h. Copy secrets.example.h to secrets.h in that folder. Enter the home 2.4 GHz Wi-Fi name and password, the full HTTPS service URL ending in /api/update, and API_KEY. Never commit secrets.h. For PlatformIO use include/secrets.h and the esp32c3 environment instead.
4. Measure the sensor-to-bottom and sensor-to-full distances. Update SENSOR_TO_BOTTOM_CM and SENSOR_TO_FULL_CM in your sketch before uploading. The defaults of 150 and 30 cm are examples. Percentage is based on water height. The distance tile shows the filtered sensor measurement directly.
5. Flash the ESP32-C3. Check Serial Monitor at 115200 for POST OK (200). Then use standalone USB power and keep Wi-Fi available. A 401 means the device key differs. If waiting for time, check NTP access. For TLS failures verify the host, clock and certificate chain. Keep certificate verification enabled.
6. Open the base HTTPS URL in iPhone Safari. Share → Add to Home Screen → Open as Web App → Add. Launch the icon and paste VIEWER_KEY into the sign-in form. Rotate VIEWER_KEY on Render to revoke sessions. Do not enter the ESP key here.
7. Turn off the PC and switch the phone to cellular. Verify the update counter advances. Disconnect sensor-board power for over 30 seconds and check that readings disappear. Restore power and verify recovery. A cold start after an extended outage can take about a minute.

## Local checks

From dashboard/ install requirements.txt, then run python -m unittest test_phone and node test_phone_ui.cjs. For local development without Render, set API_KEY and VIEWER_KEY explicitly and serve over HTTPS to use the secure session cookie. Do not expose an unconfigured local server.
