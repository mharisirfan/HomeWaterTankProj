# Water tank on home Wi-Fi

This separate Arduino sketch runs entirely on the ESP32-C3. The original WaterTankSystem sketch is unchanged. It reuses the SR04M-2 trigger on GPIO 4, echo on GPIO 3. It takes one ultrasonic measurement after Wi-Fi setup and then one every 10 seconds. The API returns the cached result with ageMs. Invalid echoes report an error until the next sample. No broker, PC, Render account or internet connection is needed after setup.

1. Keep TankLocal.ino in a folder named TankLocal. Copy secrets.example.h to secrets.h in this folder and set STASSID and STAPSK for your home 2.4 GHz network. Keep secrets.h private.
2. Open TankLocal.ino in Arduino IDE with your working ESP32-C3 board settings. For accurate percentages replace the example empty and full distances (150 and 30 cm) with distances measured down from the sensor. The percentage represents depth, which may differ from volume. Keep the full distance at least 25 cm.
3. Upload once. At 115200 baud, note the IP address printed on connection. Then power the ESP and sensor independently with your usual USB supply.
4. Open http://watertank.local/reading to check the sensor JSON. If needed, substitute the IP from Serial Monitor for the hostname. The sensor serves only /reading. Its root URL returns 404.
5. Upload [TankControl](../TankControl/) to the relay ESP and open http://tankcontrol.local/ for the combined dashboard. Both ESPs must be on the same reachable home network. Anyone who can reach the controller can switch the relay. Keep the devices off public networks and disable port forwarding.
