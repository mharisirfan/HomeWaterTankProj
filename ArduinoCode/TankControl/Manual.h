#pragma once
#include <stdint.h>

// No automatic starts. Call tick independently of network processing.
struct Manual {
  static constexpr uint32_t staleMs = 15000;
  const uint32_t limitMs;
  bool running = false, valid = false, linked = false, stopPressed = false;
  uint32_t started = 0, lastGood = 0, revision = 1;
  int level = 0, distanceMm = 0, depthMm = 0;
  const char *lastStop = "Power-up";
  const char *sensor = "Waiting";

  explicit Manual(uint32_t limit) : limitMs(limit) {}
  const char *blocked() const {
    if (stopPressed) return "Local stop";
    if (!linked) return "Wi-Fi lost";
    return nullptr;
  }
  void off(const char *reason) {
    running = false;
    lastStop = reason;
    ++revision; // invalidate pending starts, including OFF while already stopped
  }
  void tick(uint32_t now, bool wifi, bool stop) {
    linked = wifi;
    stopPressed = stop;
    if (valid && (!wifi || uint32_t(now - lastGood) >= staleMs)) {
      valid = false;
      sensor = "Sensor offline";
    }
    if (!running) return;
    const char *reason = blocked();
    if (reason) off(reason);
    else if (uint32_t(now - started) >= limitMs) off("Time limit");
  }
  void reading(uint32_t now, int pct, int mm, int depth, uint32_t ageMs=0) {
    // Sensor information is display-only in manual mode.
    valid = linked && pct >= 0 && pct <= 100 && mm >= 250 && mm <= 6000 &&
            depth >= 0 && depth <= 6000;
    sensor = valid ? "Live" : "Sensor error";
    if (valid) {
      level = pct;
      distanceMm = mm;
      depthMm = depth;
      lastGood = now - ageMs; // Polling a cached sample must not reset its age.
    }
    tick(now, linked, stopPressed);
  }
  bool on(uint32_t now, uint32_t expected) {
    tick(now, linked, stopPressed);
    if (running || blocked() || expected != revision) return false;
    started = now;
    running = true;
    ++revision;
    return true;
  }
};
