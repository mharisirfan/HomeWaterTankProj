# TankTuya — ESP32-C3, tank sensor and NIN Tuya LAN controller

A separate firmware variant. TankLocal and TankControl are unchanged. Manual switching and one-shot timers.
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
   existing level shifting). Echo has an internal pull-down in addition to the existing divider. Calibrate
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

Geyser has its own LAN client, verified relay state, command routes, independent remote
mailbox and run limit. It does not use the water-tank distance as a start condition.
It is disabled until the private configuration is present and enabled.

1. Pair the second breaker in the same Smart Life account and 2.4 GHz home network.
   Keep both loads disconnected during supervised development. Do not unpair Motor.
2. Use TinyTuya wizard and read-only polling to identify the new breaker, its separate
   IP and local key. Verify the Boolean relay DP by observing a manual switch test
   on the unloaded unit. Reserve different IPs for both breakers. Never commit devices.json.
3. From this folder use `python configure-geyser.py --devices "$HOME\devices.json" --id <NEW_ID> --ip <NEW_IP> --version 3.5 --dp 108`
   replacing the placeholders and using the protocol and DP actually verified.
   The script creates a gitignored `geyser-secrets.h` (60-second bench limit,
   remote Geyser commands disabled). Do not share the key or firmware binary.
4. Upload over USB if Motor is offline during the swap. OTA now requires confirmed
   OFF from **both configured relays**. Test Geyser local ON/OFF and feedback
   with the heater disconnected first. The two cards are independent.
5. For supervised unloaded remote tests only, set `ALLOW_REMOTE_GEYSER=true`
   in the private header and upload. The existing private cloud configuration
   needs no new credentials. The backend and website must support the second mailbox.

No automatic heater control. Network OFF and software run limits are not safety cutoffs.
The Geyser software maximum may be configured from 1 to 25200 seconds (7 hours)
in the private `geyser-secrets.h`; the 60-second setup value is for bench tests.
Motor maximum remains 6000 seconds. Retain the heater manufacturer's independent
thermostat and over-temperature protection; network loss can prevent software OFF.
The actual heater installation requires appropriate independent thermostat, thermal cutoff,
safe isolation, electrical protection and qualified review. Do not rely on software alone.

## Custom timers (Motor and Geyser)

Both control.local and the authenticated internet dashboard show the same ESP32-owned
one-shot timer for each breaker. Choose a countdown in minutes (1–1440), or an
explicit date/time in Pakistan time (PKT, UTC+5; within the next seven days).
Scheduling a new timer replaces that relay's pending timer; the other relay stays
unchanged. A timer cannot extend the existing configured maximum run time.

- Scheduled OFF and cancellation are available once the controller is reachable.
- Scheduled ON is implemented but locked by default. It requires separate physical
  protection review for each connected appliance. Motor requires independent
  overflow/dry-run/overload protection; Geyser requires an independent thermostat
  and thermal cutoff. The firmware checks a fresh non-full tank sensor at Motor ON.
  The private compile-time flags ENABLE_SCHEDULED_MOTOR_ON and
  ENABLE_SCHEDULED_GEYSER_ON default to zero. Do not enable them on an unprotected load.
- If enabled after verification, ON requires a bounded duration no longer than
  the configured relay run limit; a successful start request immediately arms
  a non-extendable automatic OFF timer. Cancel & stop requests an immediate OFF.
  A missed, blocked or disconnected scheduled ON is skipped, not retried.
- Manual OFF cancels that relay's timer. Manual ON cancels a pending ON timer;
  it preserves a pending OFF. OFF is best effort and needs actual relay feedback.
- Timers use monotonic countdowns; clock schedules use UTC from NTP. Timers are
  RAM-only and cancelled on reboot/OTA. The existing boot path verifies OFF.
  An offline relay, Wi-Fi loss or power failure can prevent execution of OFF.
  No automatic recurring schedules or automatic restart.
- Remote scheduling shares the two existing authenticated expiring mailboxes;
  the website cannot mark a timer armed until the ESP32 reports it. No additional
  database tables, credentials or paid services are required. Older firmware
  remains compatible with manual switching, but must be updated to expose timers.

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
g++ -std=c++11 -Wall -Wextra tests/timer.cpp -o /tmp/tank-timer
/tmp/tank-timer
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
The sync targets a 2-second interval (independent of the roughly 1.35-second sensor batch) and reports sensor and actual relay feedback. The remote page sends ON/OFF requests immediately without a confirmation dialog, but the expiring command mailbox and relay read-back still introduce network latency. ALLOW_REMOTE_MOTOR is
false by default. Supervised unloaded bench commands require it and the server
ENABLE_COMMANDS opt-in; remote ON has a fresh-token, expiry and sensor check.
Network loss can prevent OFF; no unattended use without independent protection.
Geyser remains disabled until independently configured.


## Live local dashboard

Motor and Geyser workers independently request fresh relay feedback every second
after a successful check; failed OFF verification retains its existing retry
interval. The page requests status immediately on open/resume and once a second
while visible. Changes are rendered as soon as a response arrives, but only
confirmed relay feedback is shown as current. Network/relay failures invalidate
ON tokens and keep existing command/OTA interlocks intact.

Water values are displayed on a separate ten-second cadence, with the first
available reading shown immediately. The ESP keeps the last valid sensor
measurement in RAM, including its original timestamp. A rejected batch does not
change sensor health to Live or enable remote/scheduled starts; the page shows
the last valid measurement with its age and an explicit checking/unavailable
indication instead of clearing the card. Cached values are lost on ESP reboot.
Internet telemetry and the sensor sampling rate are independent of the local
display cadence.

## Ultrasonic echo filtering

The ESP takes one raw echo every 150 ms, preserving the 300 us trigger. It publishes
the median of a nine-attempt batch only when at least six readings are within 2.5 cm
of that median. Missing echoes and distances outside 25–600 cm count against the
batch. The web UI and cloud receive only the accepted value; rejected batches
immediately report Sensor error and no live distance. Raw echoes and the number
of agreeing samples are printed on USB serial. A long interruption resets a
partial batch; no delay is used between shots in the HTTP/OTA loop (each individual
echo wait is bounded at 40 ms).

This removes isolated bad echoes, but cannot distinguish a persistent false echo
from a real level. Validate the mounting and readings at several water levels
before relying on the sensor. Keep hardware overflow/dry-run protection independent
of firmware; do not enable automatic filling based on unverified readings.

## PlatformIO USB and LAN OTA updates (ESP32-C3)

Open **ArduinoCode/TankTuya** as its own VS Code PlatformIO project, not the
repository's older root PlatformIO project. The two environments build the same
sketch and use the same private configuration. The C3 SuperMini uses its exact Nologo ESP32-C3 Super Mini board definition with 4 MB flash, native USB CDC, and the
dual-app `min_spiffs.csv` partition layout (for a 4 MB board).
The LynkTuya dependency is pinned to a source commit. The project uses the
pinned pioarduino platform with Arduino-ESP32 3.3.9 because the library requires
mbedTLS 3.x; PlatformIO Core 6.1.19 or later is required. Update PlatformIO in
VS Code if the installed Core is older.

1. Keep the working private `secrets.h` and `cloud-secrets.h` in this folder.
   Do not overwrite them with examples. The OTA password is a separate secret.
2. In the PlatformIO PowerShell terminal, generate `ota-secrets.h` once:

   ```powershell
   python -c "from pathlib import Path; import secrets; Path('ota-secrets.h').open('x').write('#pragma once\n#define ENABLE_TANK_OTA 1\nconstexpr char OTA_PASSWORD[] = '+chr(34)+secrets.token_hex(24)+chr(34)+';\n')"
   ```

   The command intentionally fails if the file already exists. Retain this
   private file for later uploads. It is ignored by Git. Never share a compiled
   real-device firmware binary or verbose OTA upload logs.
3. With the motor disconnected for initial supervised tests, connect USB, then
   run `pio run -e tank_usb -t upload` (or select tank_usb > Upload in PlatformIO).
   This initial **USB upload** installs the OTA-capable partition layout and
   code. OTA cannot change the partition table later. Confirm the reported
   flash size is 4 MB before using this layout. Keep USB available until a
   subsequent OTA upload and reboot have been tested.
4. Confirm the sensor, local dashboard, and cloud status work. Turn Motor OFF
   and wait for real OFF feedback. Serial Monitor at 115200 should report
   `OTA ready: 192.168.18.17:3232 (control.local)` (actual IP may vary).
5. Disconnect the USB data cable, power the ESP as usual, then upload a new
   build using `pio run -e tank_ota -t upload` or tank_ota > Upload. The upload
   script reads the password from the private header and removes the uploader's
   password-revealing debug option. The ESP automatically reboots after success.
   By default the target is 192.168.18.17. Reserve that address in the router
   for this ESP32 (or use the IP printed on boot). Override the address with
   `pio run -e tank_ota -t upload --upload-port control.local` if mDNS resolves
   on your PC, or substitute the current LAN IP.
6. If the upload times out, check that the computer and ESP share a reachable
   LAN, the switch reports OFF, and no ON is pending. Allow the PlatformIO
   Python uploader on your Windows private network firewall; do not disable
   the firewall. Do not forward OTA ports on your router.

OTA uses ArduinoOTA on UDP 3232 and the uploader's return TCP connection.
It authenticates with a separate random password, but is not encrypted or
signed firmware distribution: keep it on the trusted LAN, not public Internet.
It does not change harisirfan.com. OTA listens only with confirmed OFF from each configured relay and
prevents any local/cloud start during transfer; on errors/boot the controller
rechecks OFF. This is a software interlock, not physical isolation. Never rely
on a network OFF as a safety isolation device. If Wi-Fi or the new firmware
fails before OTA becomes available, USB recovery may still be required. Install
the enclosure so USB remains accessible for service.

## Bench validation and Windows setup notes (December 2026)

The Nologo ESP32-C3 Super Mini was programmed through PlatformIO and LAN OTA was reported working. A separate TinyTuya test established protocol 3.5 and the device's Boolean DP 108. The sensor, control.local and the authenticated internet dashboard communicated in the supervised bench setup with no motor connected. The actual installation and repeated wall-powered OTA test remain pending.

The first PlatformIO installation on Windows had file-locking errors. If `riscv32-esp-elf-g++` cannot be found despite an installed toolchain, close IDEs and inspect the package's `bin` directory and the tool staging directory. The observed archive was left one extra `riscv32-esp-elf` directory deep. We moved the compiler contents to the expected location while preserving PlatformIO metadata and backing up conflicting files; `riscv32-esp-elf-g++.exe --version` then confirmed GCC 14.2.0. Do not delete all installed packages or force an overwrite of an unknown layout. Windows long-path support may also be required for the Arduino framework extraction.

USB serial diagnostics:

```powershell
pio device monitor --port COM3 --baud 115200
```

Replace COM3 with the detected USB port. OTA is wireless firmware upload, not wireless serial logging. Authenticated runtime logging is a future enhancement.

See the [provisional low-voltage schematic](../../docs/tank-sensor-schematic.svg) and [project overview](../../README.md). The final as-built drawing and photos will be added after installation. Do not use the draft to wire mains loads.



### Recurring weekly schedules

In each relay's Custom timer panel select **Repeat**, choose weekdays, time
(Pakistan time, UTC+05:00) and ON or OFF. ON requires a duration and the
existing relay-specific scheduled-ON opt-in; the limit is unchanged.
Save, edit, pause, enable or delete up to ten entries per relay. The local
and authenticated remote dashboards use the same device-owned schedule
list. Weekly entries are stored in NVS and survive normal reboot/OTA;
one-shot timers and active ON requests do not survive reboot.
A valid continuously advancing clock is required; missed starts are not
replayed. Same-minute OFF wins, overlapping ON never extends an active
run, and the existing relay/clock/sensor checks still apply. A manual OFF
stops the active run but does not delete future recurring schedules.
Use only with verified independent hardware protection; the network
command is not a physical cutoff. Test first with loads disconnected.
