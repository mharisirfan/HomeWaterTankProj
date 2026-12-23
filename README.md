# Smart Water Tank Monitoring & Control

**An ESP32-C3 home IoT project for rooftop water monitoring, local switching and authenticated remote access.**

[Current ESP32-C3 firmware](https://github.com/mharisirfan/HomeWaterTankProj/tree/tank-cloud-remote/ArduinoCode/TankTuya) · [Engineering case study](https://www.harisirfan.com/case-studies/water-tank) · [Private remote dashboard](https://www.harisirfan.com/tank-control)

> **Development status — December 2026:** Ultrasonic sensing, local Tuya relay switching, internet dashboard communication, PlatformIO USB programming and LAN OTA have been exercised on the bench. The motor was disconnected during relay tests. Final rooftop mounting, real motor-load commissioning, calibration and the second switch are not yet completed. Automatic pump operation and independent overflow protection are design goals, not validated capabilities of the current firmware.

## Why I built it

In a typical household setup, a pump on the ground floor transfers water to a rooftop tank. Without a measurement at the tank, someone has to check the level and return to switch the pump off. I wanted to see the water level from anywhere, control the switch from a phone and maintain the embedded firmware without repeatedly opening the rooftop enclosure.

The project evolved from an ESP8266/MQTT/Flask proof of concept with a servo standing in for the motor into a practical ESP32-C3 system. The current version keeps the existing Wi-Fi infrastructure and uses a separate Tuya-compatible smart switch rather than requiring a dedicated ground-floor microcontroller or a computer running a local service.

## What works today

| Capability | State |
| --- | --- |
| Nologo ESP32-C3 Super Mini, 4 MB flash | Bench tested |
| Waterproof ultrasonic distance measurement, 10-second sampling | Bench tested; installation calibration pending |
| Local dashboard at `http://control.local` | Working on the home LAN |
| Motor ON/OFF using a NIN/Tuya switch, protocol 3.5 and Boolean DP 108 | Working with the load disconnected |
| Mobile web interface; iPhone Safari / Home Screen shortcut | Implemented |
| Private internet dashboard on harisirfan.com | Telemetry and supervised switch commands tested |
| Cloudflare Worker + D1, Vercel portfolio integration | Deployed; device sync targets a 2-second interval |
| PlatformIO USB and password-authenticated LAN OTA | Working in development setup; wall-powered repeat test before mounting |
| Relay feedback, stale-state handling and configurable software run limit | Implemented; not a physical safety cutoff |
| Geyser control | UI placeholder only; no second switch provisioned |
| Wireless runtime/serial logs | Planned; USB serial monitor currently available |
| Automatic level-based filling, independent overflow protection and final motor commissioning | Future work |

## System architecture

```mermaid
flowchart LR
  U[Waterproof ultrasonic sensor] -->|Distance pulse| E[ESP32-C3 rooftop node]
  E <-->|Trusted LAN, Tuya 3.5| M[NIN / Tuya Motor switch]
  P[Phone on home Wi-Fi] <-->|Local HTTP and mDNS| E
  E <-->|Outbound HTTPS device sync| W[Cloudflare Worker + D1]
  W <-->|Server-side authenticated API| V[Vercel site / Vault login]
  R[Authorized remote browser] <-->|HTTPS| V
  D[PlatformIO on development PC] -->|Password-authenticated LAN OTA| E
  M -. planned connection .-> A[Motor-rated installation]
```

**Local-first:** On the home network, the ESP32 hosts its own dashboard and communicates with the smart switch over Wi-Fi. Local switching does not require a Tuya cloud API call or a running PC; real mode needs a valid clock and reachable switch. Remote access uses the ESP32's outbound HTTPS connection, a small Cloudflare Worker/D1 latest-state and expiring-command service, and the existing authenticated website. There is no public port-forward or direct Internet exposure of the ESP32.

The web buttons submit commands immediately without a confirmation dialog. Delivery and reported relay state are separate: the ESP32 must fetch a remote command, execute it locally and verify the switch response. Internet, polling and device response times still introduce latency. A reported relay ON is not evidence of pump flow.

## Hardware and provisional wiring

| Part | Role |
| --- | --- |
| Nologo ESP32-C3 Super Mini | Sensor, web server, Tuya client, HTTPS sync and OTA |
| Waterproof ultrasonic sensor module/probe | Non-contact distance to the water surface (trigger/echo mode) |
| 4.7 kΩ + 6.8 kΩ resistors | Proposed echo level divider for a nominal 5 V output |
| Regulated, isolated 5 V USB supply | Low-voltage power; the sensor is fed from the board's verified 5 V/VBUS rail |
| NIN Wi-Fi Tuya-compatible protector/switch | Separate LAN-controlled relay; tested without a motor/load |
| Enclosure, strain relief and wiring | Planned final installation |

The sensor interface currently uses GPIO4 (TRIG) and GPIO3 (ECHO). A 5 V echo signal must not be wired directly to a 3.3 V input. The provisional divider places 4.7 kΩ between ECHO and GPIO3 and 6.8 kΩ from GPIO3 to GND, giving approximately 2.96 V at a nominal 5.0 V input. Verify the actual sensor pin labels, output levels, resistor orientation, board VBUS availability and common ground before assembling. See the [ESP32-C3 electrical datasheet](https://documentation.espressif.com/esp32-c3_datasheet_en.pdf).

[![Provisional low-voltage sensor schematic](https://raw.githubusercontent.com/mharisirfan/HomeWaterTankProj/tank-cloud-remote/docs/tank-sensor-schematic.svg)](https://github.com/mharisirfan/HomeWaterTankProj/blob/tank-cloud-remote/docs/tank-sensor-schematic.svg)

*Draft low-voltage schematic based on the described bench wiring. The final as-built circuit and installation photographs will be added after installation and verification. This is not a mains wiring diagram.*

Actual pump and heater power switching requires appropriately rated enclosed hardware, overload protection, safe isolation, independent hardwired stop/overflow protection and qualified installation review. The firmware is manual bench control, not a certified safety controller; network OFF and a software timer are not guaranteed physical cutoff mechanisms.

## Firmware and setup

The **current firmware is on the `tank-cloud-remote` branch**. The default branch contains earlier variants and the LAN proof of concept, not the latest cloud/OTA firmware. Keep local private configuration files when updating.

```bash
git clone -b tank-cloud-remote https://github.com/mharisirfan/HomeWaterTankProj.git
cd HomeWaterTankProj/ArduinoCode/TankTuya
```

Open this folder as a standalone PlatformIO project in VS Code. The original repository-root project is an older design.

- Board: `nologo_esp32c3_super_mini`
- Framework: Arduino-ESP32 3.3.9, pinned pioarduino 55.03.39
- Tuya library: LynkTuyaLocal pinned to a specific commit (mbedTLS 3)
- Partition layout: `min_spiffs.csv` (dual-app OTA layout for 4 MB flash)
- Serial monitor: 115200 baud

Copy the example headers locally as described in the [firmware setup guide](https://github.com/mharisirfan/HomeWaterTankProj/tree/tank-cloud-remote/ArduinoCode/TankTuya#readme). Configure your own Wi-Fi credentials, Tuya local key, calibration, OTA password and optional cloud credentials. **Never commit private headers, device identifiers, local keys, API secrets or private firmware binaries.** Start in simulation/read-only mode.

### First USB upload

Connect the controller over USB, keep the relay load disconnected, and use the actual port on your machine (COM3 is an example):

```powershell
pio run -e tank_usb -t upload --upload-port COM3
pio device monitor --port COM3 --baud 115200
```

### Subsequent Wi-Fi firmware updates

First confirm the relay reports OFF, with no command pending; keep USB recovery accessible and test using the wall supply before sealing the enclosure.

```powershell
pio run -e tank_ota -t upload
```

Set the upload target to the controller's reserved LAN IP or override it with `--upload-port control.local` where mDNS resolves. OTA uses a private password and the dual-app partition layout installed by USB. It is LAN-only; the protocol is not encrypted/signed firmware distribution. The firmware gates OTA on confirmed relay OFF and blocks new starts during transfer. Do not expose its OTA port publicly. USB may be required for recovery if Wi-Fi or a new firmware fails.

### PlatformIO on Windows — a development lesson

The first installation can take time because the Arduino framework and RISC-V toolchain are large. In this project, Windows file locks interrupted unpacking; the compiler was found one directory too deep even though PlatformIO reported the package as installed. We repaired the directory layout in both the tool staging and installed-package locations, preserving metadata and backing up conflicting files, then confirmed GCC 14.2.0 with `--version`. Avoid simultaneous IDE installer processes and diagnose the specific missing tool before deleting or reinstalling the whole framework. Follow the detailed [firmware guide](https://github.com/mharisirfan/HomeWaterTankProj/tree/tank-cloud-remote/ArduinoCode/TankTuya#readme).

### Local and remote dashboard

- **At home:** open `http://control.local` (or the ESP32's printed LAN IP). On iPhone, use Safari → Add to Home Screen. It is a web app, not a native iOS App Store application.
- **Away:** open [harisirfan.com/tank-control](https://www.harisirfan.com/tank-control) and authenticate with the authorized Vault account. The public portfolio case study does not grant access to controls.
- **Serial diagnostics:** USB serial monitor at 115200. Network log streaming is not yet implemented; OTA alone does not provide a wireless serial monitor.

The dashboard shows level percentage, distance, depth, sensor freshness, verified relay state and elapsed request time. The sensor samples every 10 seconds and the cloud sync target is every 2 seconds; actual timing depends on network and task execution. The sensor reports invalid/stale readings rather than manufacturing measurements. The current branch does not automatically start the Motor based on level. The Geyser card is disabled.

## Engineering decisions

1. **Local actuation, cloud visibility.** Tuya 3.5 LAN commands were validated with TinyTuya using the correct local key and device-specific Boolean relay DP 108. The ESP32 now handles the switch directly with LynkTuyaLocal; cloud services relay only the authenticated remote requests.
2. **Verify, don't assume.** Start/stop requests and read-back are distinct. Connection loss, stale switch feedback, unexpected ON, expiration and errors request best-effort OFF. No automatic restart on reconnect. The remote ON path additionally requires fresh valid sensor data below full.
3. **Small and maintainable.** The rooftop node serves the UI, samples the sensor and runs the local control and separate cloud sync tasks. The backend keeps latest state and short-lived commands rather than continuous historical analytics.
4. **Serviceability by design.** The move to PlatformIO and ArduinoOTA allows firmware changes over the LAN without normal physical access. The 4 MB board uses two application slots, installed on the first USB flash.

## What's next

- Verify the actual as-built wiring, solder/strain relief and enclosure before installation.
- Calibrate empty/full distances against the real tank and validate repeat readings.
- Repeat OTA using the wall-powered controller and test reconnect/recovery.
- Have the complete motor circuit and independent protective devices reviewed before loaded commissioning; test safely under supervision.
- Pair and independently validate the second Tuya switch for Geyser.
- Add authenticated LAN-only runtime logging, then evaluate safe automatic filling logic.
- Add genuine hardware, enclosure, dashboard and installation photographs and the final circuit diagram.

## Repository history

- [Current ESP32-C3 / Tuya / cloud / OTA firmware](https://github.com/mharisirfan/HomeWaterTankProj/tree/tank-cloud-remote/ArduinoCode/TankTuya)
- [Original ESP8266 / servo / MQTT / Flask prototype documentation](https://github.com/mharisirfan/HomeWaterTankProj/blob/df609ef1294f83457d8fa8cca642325ec28fb9d1/README.md)
- [Cloud worker and Vercel integration documentation](https://github.com/mharisirfan/Haris-porfolio/tree/main/cloud/tank-worker)

**Muhammad Haris Irfan** · [harisirfan.com](https://www.harisirfan.com)

