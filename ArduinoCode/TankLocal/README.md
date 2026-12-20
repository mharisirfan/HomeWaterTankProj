# Water tank on home Wi-Fi

This separate Arduino sketch runs entirely on the ESP32-C3. The original WaterTankSystem sketch is unchanged. It reuses the SR04M-2 trigger on GPIO 4, echo on GPIO 3 and the slow distance filter. No broker, PC, Render account or internet connection is needed after setup.

1. Keep TankLocal.ino and Dashboard.h together in a folder named TankLocal. Copy secrets.example.h to secrets.h in this folder and set STASSID and STAPSK for your home 2.4 GHz network. Keep secrets.h private.
2. Open TankLocal.ino in Arduino IDE with your working ESP32-C3 board settings. For accurate percentages replace the example empty and full distances (150 and 30 cm) with distances measured down from the sensor. The percentage represents depth, which may differ from volume. Keep the full distance at least 25 cm.
3. Upload once. At 115200 baud, note the IP address printed on connection. Then power the ESP and sensor independently with your usual USB supply.
4. On the same LAN open http://watertank.local/ in Safari. If the hostname fails, use http:// followed by the current ESP IP from Serial Monitor or the router device list. A DHCP reservation can keep the address stable. Avoid isolated guest Wi-Fi.
5. Tap Share → Add to Home Screen → Add. The read-only page polls every two seconds while visible. Any device on the same reachable network can view it over HTTP. Use a trusted home network and leave port forwarding off.
6. With the PC off, check that the timestamp advances. Switch off the board and confirm Offline appears. Power it back on and confirm recovery. A faulty sensor should show a warning instead of 0%. No motor control or historical storage is provided.
