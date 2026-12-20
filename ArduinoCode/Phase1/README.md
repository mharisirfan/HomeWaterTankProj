# Water Tank • Phase 1

Two ESP32-C3 boards, one home Wi-Fi network, manual commands only. The sensor reports about every two seconds. The pump controller hosts the iPhone dashboard and owns the relay timer. Neither the phone nor a computer has to stay on for the timeout to work.

## 1. Configure both boards

Extract the entire folder and keep the two sketch folders separate. Leave the relay disconnected until the bench checks pass. Use your existing Arduino IDE ESP32-C3 settings. All device libraries come with Arduino-ESP32.

**Option A.** In a terminal in this folder run `py configure.py` on Windows or `python3 configure.py` elsewhere. The optional Python 3 helper creates both local secrets.h files with a random shared sensor key. It never sends credentials anywhere. No Python is needed after flashing.

**Option B.** In each sketch folder copy secrets.example.h to secrets.h. Enter your 2.4 GHz Wi-Fi name and password in both. Set SENSOR_KEY to the same random string of at least 24 characters in both copies. In PumpController choose a different DASHBOARD_PASSWORD of at least 12 characters. Keep the quotation marks.

Keep both secrets.h files and any compiled images private. Never upload a configured folder to GitHub. Use a trusted LAN with device-to-device traffic allowed. Dashboard HTTP Digest authentication and signed sensor messages do not encrypt local traffic. Never port-forward this service.

## 2. Upload once to each board

1. **TankSensor/TankSensor.ino** goes on the existing sensor ESP. Keep the SR04M-2 trigger on GPIO 4 and the existing level-shifted echo on GPIO 3. Transfer any calibration changes from your working sketch. The example empty and full distances are 150 and 30 cm. The percentage measures water depth. Keep the electronics dry outside the tank. The new sketch replaces the old watertank.local server on this board.
2. **PumpController/PumpController.ino** goes on the second ESP. Leave ENABLE_RELAY false. Check the IP printed at 115200 baud. Both devices can now run from their own stable USB supplies.
3. Open **http://watertank.local/** in iPhone Safari on the same LAN. User **tank** and the dashboard password you chose. Reload the old shortcut if necessary. Use Share → Add to Home Screen. The expected first label is **Simulation**.
4. If mDNS fails, open the controller IP over HTTP instead. Reserve that IP at the router and enter it in the sensor's CONTROLLER_IP setting, then flash the sensor again. Avoid guest isolation. HTTP 200 in the sensor serial log means the report arrived. A 403 suggests mismatched keys or a delayed report.

## 3. Bench checklist

| Action | Expected result |
|---|---|
| Power up with no report | OFF, start blocked |
| Hold a stable target about 90 cm away with example calibration | Roughly 50%, live data |
| Press Turn ON | Confirmed simulated ON, timer counts up |
| Press Turn OFF | OFF immediately after acknowledgement |
| Start again, then close the dashboard | Controller stops at 60 seconds |
| Start, then disconnect the sensor board | OFF within 15 seconds of the last accepted report, excluding scheduling delays |
| Reconnect sensor or restart controller | Remains OFF until a new manual start |
| Level reaches 95% | Start blocked, running relay commanded OFF |
| Power off the controller with the dashboard visible | Unknown, never a false OFF indication |

The timer, sensor timeout, invalid reading, Wi-Fi loss, optional local stop and high-level cutoff all run on the second board. A lost phone connection alone does not stop the timer or guarantee an immediate stop. An OFF command can only reach the controller with working Wi-Fi. Check locally if the phone shows Unknown. There is no automatic start and no pump feedback.

## 4. Enable only after checking the relay

The defaults in PumpController/secrets.h are placeholders. Verify the actual module has a 3.3 V compatible input and confirm its trigger polarity and idle bias. GPIO 5 is a proposed output on the second board. Confirm availability on your board. Set RELAY_ACTIVE_LOW to true for low-trigger or false for high-trigger. Set ENABLE_RELAY to true and upload only the controller. Test with an isolated low-voltage indicator or continuity meter and no mains load. Verify that power-up, reset, brownout, Wi-Fi failure and power loss all release the relay. Use external hardware bias for a safe inactive input before firmware starts and normally open contacts for fail-off operation. Never drive a bare relay coil from a GPIO.

The optional USE_STOP_SWITCH setting expects a normally closed dry contact between controller GPIO 4 and ground. Opening it requests a software stop. This is separate from the tank board's GPIO 4. It cannot replace a hardwired emergency stop.

Before using a real pump, have a qualified electrician provide a suitable motor starter/contactor, overload protection, independent hardwired stop and high-level interlock. Keep the existing physical disconnect available. This prototype cannot detect welded contacts or verify pumping. The filtered sensor has delay. The high cutoff is a software backup. Keep MAX_RUN_SECONDS at 60 during tests and set the operating limit only after measuring safe fill time. HIGH_STOP_PERCENT defaults to 95.

## Tests and rollback

From this directory run `g++ -std=c++11 tests/manual.cpp -o manual && ./manual` and `node tests/ui.cjs`. Firmware builds tested with PlatformIO espressif32 6.9.0, Arduino-ESP32 2.0.17, esp32-c3-devkitm-1. No physical pump or iPhone tests performed. To roll back, disconnect the controller and reflash the previous ArduinoCode/TankLocal sketch on the tank board. Only one device should advertise watertank.local.
