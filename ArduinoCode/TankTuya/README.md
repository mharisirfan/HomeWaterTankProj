# TankTuya — ESP32-C3, tank sensor and NIN Tuya LAN controller

A separate firmware variant. TankLocal and TankControl are unchanged. Manual only.
No computer or Tuya cloud API calls are needed for local switch commands.
An initial clock sync via NTP is required in real mode, just as in the standalone
NIN test. A successful relay response is not proof of pump operation.

## Setup
1. In Arduino IDE, use the same ESP32-C3 board and Arduino-ESP32 core used for
   TankLocal and the working NIN test, and install the same LynkTuya library.
2. Copy `secrets.example.h` to `secrets.h` in this directory. Enter your 2.4 GHz
   Wi-Fi credentials and (for real mode only) the 16-character local key from
   your private devices.json. Never commit secrets.h. Leave ENABLE_TUYA_CONTROL
   false for initial testing.
3. Keep the existing ultrasonic sensor wiring (TRIG GPIO4, ECHO GPIO3 with the
   existing level shifting). Sampling remains every 10 seconds. Calibrate
   SENSOR_TO_BOTTOM_CM and SENSOR_TO_FULL_CM to your installation; the included
   150/30 cm values are examples carried over from TankLocal. Full surface must
   stay within the sensor's reliable range (at least 25 cm).
4. Upload TankTuya.ino to the tank ESP32. Open serial monitor at 115200 baud.
   Browse http://control.local or the printed IP from a phone on the same LAN.
5. Verify sensor readings, simulated ON/OFF, and the 60-second default timeout.
   For a safely enclosed, unloaded bench setup only, change
   ENABLE_TUYA_CONTROL to true and upload again. Target is 192.168.18.20,
   Tuya 3.5, boolean DP 108. Reserve the device IP in your router. Do not use
   the other two v3.4 devices from the scan. Keep the local key private.
   First verify OFF, then test commands without a connected motor.

## iPhone home screen
Open http://control.local in Safari on your home LAN, then use Share > Add to
Home Screen > Open as Web App. Remove the previous tank.local or tanktuya.local shortcut.
The web app opens from a Home Screen icon without an App Store subscription.
If mDNS is unavailable, use the ESP32's printed LAN IP instead.

## Geyser (second NIN switch)
The dashboard shows a separate disabled Geyser control. It is not linked to
any device and cannot send commands. When a second switch is paired, obtain its
own LAN IP, protocol version, local key and verified relay DP before adding its
independent control state and API routes. Do not reuse the Motor switch's key or command
endpoint.

## Behavior
- UI displays the last verified relay state, or Unknown. POST responses indicate
  a queued command, not confirmation. Read-back is required; polling continues.
- ON requires a fresh start token and a verified OFF, with no stop pending.
  OFF always queues a stop. Boot/reconnection, failed/stale feedback, unexpected
  ON, or expiration of the requested run limit cause best-effort OFF attempts.
- No automatic starting based on tank level, no automatic restarting after a
  disconnect, and no automatic restarting after an external OFF. External ON
  is treated as unexpected and will be followed by a best-effort OFF request.
- The tank sensor is display-only in this manual bench variant. An invalid
  reading does not act as a motor safety interlock.
- The 60-second software limit is **not a guaranteed physical cutoff**. Wi-Fi,
  clock, device, power loss, library hangs, or hardware failures may prevent
  OFF. An in-flight ON cannot be recalled. The switch can retain its state
  independently of the ESP32. Do not rely on the dashboard for isolation.
- Before any motor application, have an electrician verify the enclosed supply,
  motor-rated switching and overload protection, safe power-up behavior, and
  independent hardwired stop/overflow and run-time protection. Do not energize
  exposed mains parts. Do not use this bench software as the sole control for
  an unattended motor.
- Trusted home LAN only. HTTP endpoints are not authenticated; the header and
  start token prevent some accidental/stale requests, not malicious LAN users.
  Do not expose the ESP32 directly to the internet or a public tunnel.
- /reading retains the existing sensor response format; /api/status and
  POST /api/motor/on|off retain the previous dashboard routes. New status fields:
  relay can be null; pending indicates a command awaiting resolution.

## Host tests
From this folder:
```sh
g++ -std=c++11 -Wall -Wextra tests/control.cpp -o /tmp/tank-tuya-control
/tmp/tank-tuya-control
node tests/ui.cjs
```
The tests exercise the pure state machine and browser UI, not the real network
or hardware. Arduino compile/upload requires Arduino-ESP32 and LynkTuya.

## Optional cloud monitoring
The tank-cloud-remote branch adds a separate low-priority HTTPS sync task; existing
secrets.h and control.local behavior stay the same. Copy cloud-secrets.example.h
to the gitignored cloud-secrets.h and configure the Worker URL, private DEVICE_TOKEN
and trusted root CA as documented in the portfolio repository under
cloud/tank-worker/README.md. Enable ENABLE_TANK_CLOUD only after provisioning.
The 10-second sync reports sensor and actual relay feedback. ALLOW_REMOTE_MOTOR is
false by default. Supervised unloaded bench commands require it and the server
ENABLE_COMMANDS opt-in; remote ON has a fresh-token, expiry and sensor check.
Network loss can prevent OFF; no unattended use without independent protection.
Geyser remains unconfigured.

