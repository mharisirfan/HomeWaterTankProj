# TankControl • two ESP32-C3 boards, one iPhone app

This bench version runs on the **relay ESP only**. Keep all six screw terminals empty. Upload the updated [TankLocal](../TankLocal/) sketch to the first board for sensor-only operation, which serves http://watertank.local/reading on your home Wi-Fi. No PC, cloud account, Python or MQTT is needed after upload.

## Setup

1. On the iPhone check http://watertank.local/reading. A live TankLocal response looks like `{"state":"Live","distance":90.0,"depth":60.0,"level":50}`. If you have the separate signed-push Phase 1 TankSensor firmware, that version has no /reading endpoint. Use the original ArduinoCode/TankLocal sketch on the sensor for this version.
2. In the TankControl folder make a copy of secrets.example.h named secrets.h. Set STASSID and STAPSK. Existing secrets.h files still work. The old dashboard password setting is ignored. Leave SENSOR_IP empty to look up watertank.local automatically. Keep secrets.h and compiled firmware private.
3. Open TankControl.ino in Arduino IDE. Use the same ESP32-C3 settings as the relay test, select the relay board's port and upload. The previous three-second toggle test is replaced. GPIO 5 uses active-low open drain. ENABLE_RELAY is true by default. Set it to false before uploading for simulation.
4. On the same Wi-Fi, open http://tankcontrol.local/ in Safari. Use Share → Add to Home Screen. The sensor provides JSON at /reading only.
5. If the combined page does not open, use the controller's IP printed at 115200 baud, or look up tankcontrol in your router. If the page opens but no sensor appears, check http://SENSOR-IP/reading, then specify that IP in SENSOR_IP on the relay board and re-upload. A DHCP reservation will keep the sensor IP stable. Both boards must be on the same LAN without client isolation.

## Bench checks

- Check that the relay starts OFF. Put a target in the sensor's valid range so the indicated level is below 95%. Compare distance on the combined page with the sensor’s /reading JSON. The controller checks the cached reading about every two seconds. TankLocal triggers the sensor once every 10 seconds. The percentage and depth use the sensor's existing calibration.
- Tap Turn ON once. Verify the K1 click and the timer, then tap Turn OFF. The UI shows the controller's command only. It has no electrical contact feedback. The original repeating toggle is gone.
- Tap ON again. Disconnect the sensor board. New starts require a sample at most five seconds old, so the ON button waits for the next sample during part of each 10-second cycle. OFF remains available. A sensor fault report stops the relay immediately upon receipt. Repeated polls of the same reading do not extend the 15-second cutoff. Controller Wi-Fi loss, a reported level of 95% or higher, and the 60-second runtime limit also command OFF. No condition starts the relay automatically. Verify that reconnection and reset leave it off.
- Closing the app or losing phone Wi-Fi does not cancel a run. If a command is unconfirmed, check the relay locally. With the screw terminals empty, unplug controller power to end a bench test.

## Limits

The dashboard and API have no login. Anyone with network access to the controller can switch the relay. Traffic is unencrypted. Keep both boards on a trusted home network with no port forwarding.

Open-drain mode releases the GPIO when OFF. It provides no 5 V protection. A click does not establish electrical compatibility. Use a verified 3.3 V compatible input or a suitable driver before connecting a 5 V input circuit. Keep the motor and mains disconnected. The 95% stop relies on the sender's calibration and is not an independent overflow interlock.

## Verification

Built as Arduino C++ with PlatformIO espressif32 6.9.0, esp32-c3-devkitm-1. Run the host tests with Node and a C++ compiler from this folder. The reading parser test also requires cJSON headers and library.

- `node tests/ui.cjs`
- `g++ -std=c++11 tests/manual.cpp -o manual && ./manual`
- `g++ -std=c++11 tests/reading.cpp $(pkg-config --cflags --libs libcjson) -o reading && ./reading`
