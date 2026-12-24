#pragma once
#include <stdint.h>

enum class Action { None, Read, Start, Stop };

// All access is serialized by the firmware mutex. No I/O in this state machine.
struct Control {
  explicit Control(uint32_t limit) : limitMs(limit) {}
  static constexpr uint32_t HEALTHY_POLL_MS=1000, FAILED_STOP_RETRY_MS=2000;
  uint32_t limitMs, revision=0, started=0, verifiedAt=0, nextAt=0;
  bool ready=false, known=false, actualOn=false, desiredOn=false, stopRequired=true;
  bool otaGate=false, otaActive=false;
  Action inFlight=Action::None;
  const char *lastStop="Power-up";
  uint32_t connectionEpoch=0, actionEpoch=0;

  void stop(uint32_t now, const char *reason) {
    desiredOn=false;
    stopRequired=true;
    lastStop=reason;
    nextAt=now;
    ++revision;
  }
  void tick(uint32_t now, bool connected) {
    if (connected!=ready) {
      ready=connected;
      known=false;
      ++connectionEpoch;
      stop(now,connected?"Connection ready; verifying OFF":"Connection lost");
    }
    if (desiredOn && now-started>=limitMs) stop(now,"Run limit reached");
    if (known && now-verifiedAt>=6000) {
      known=false;
      if (!stopRequired) stop(now,"Switch state stale");
    }
  }
  const char *blocked() const {
    if (otaActive) return "Firmware update";
    if (!ready) return "Network or clock unavailable";
    if (stopRequired || inFlight==Action::Stop) return "Waiting for confirmed OFF";
    if (!known) return "Switch state unknown";
    if (desiredOn || actualOn || inFlight==Action::Start) return "Already active";
    return "";
  }
  bool start(uint32_t now, uint32_t token) {
    if (otaGate || token!=revision || *blocked()) return false;
    desiredOn=true;
    startConfirmed=false;
    started=now;
    nextAt=now;
    ++revision;
    return true;
  }
  // All callers hold the same state mutex. A normal read in flight is OK;
  // a start/stop in flight or stale/unknown relay state is not.
  bool beginOtaPoll() {
    if (otaActive || !ready || !known || actualOn || desiredOn || stopRequired ||
        inFlight==Action::Start || inFlight==Action::Stop) return false;
    otaGate=true;
    return true;
  }
  void endOtaPoll() { otaGate=false; }
  void beginOtaUpdate(uint32_t now) {
    otaActive=true;
    stop(now,"Firmware update");
  }
  void finishOtaUpdate(uint32_t now) {
    if (!otaActive) return;
    otaActive=false;
    stop(now,"OTA ended; verifying OFF");
  }
  bool pending() const {
    return stopRequired || inFlight==Action::Start || (desiredOn && (!known || !actualOn));
  }
  Action take(uint32_t now) {
    if (!ready || inFlight!=Action::None || int32_t(now-nextAt)<0) return Action::None;
    inFlight=stopRequired?Action::Stop:
      (desiredOn && known && !actualOn?Action::Start:Action::Read);
    actionEpoch=connectionEpoch;
    return inFlight;
  }
  void complete(uint32_t now, bool acknowledged, bool readOk, bool on) {
    Action a=inFlight;
    inFlight=Action::None;
    if (a==Action::None) return;
    if (!ready || actionEpoch!=connectionEpoch) {
      known=false;
      stopRequired=true;
      nextAt=now;
      return;
    }
    known=readOk;
    if (readOk) {actualOn=on; verifiedAt=now;}
    nextAt=now+((readOk && (a!=Action::Stop || !on))?HEALTHY_POLL_MS:FAILED_STOP_RETRY_MS);
    if (a==Action::Stop) {
      if (readOk && !on) {
        stopRequired=false;
      } else {
        stopRequired=true;
        desiredOn=false;
      }
      return;
    }
    if (stopRequired) {nextAt=now; return;} // STOP requested while I/O was running.
    if (!readOk || (a==Action::Start && (!acknowledged || !on))) {
      stop(now,"Command or status verification failed");
      return;
    }
    if (on && (!desiredOn || (a==Action::Read && !startConfirmed))) {
      stop(now,"Unexpected ON");
    } else if (!on && desiredOn && a==Action::Read) {
      // A poll may have been underway when a start was queued.
      // If the relay had already been ON, do not re-start it.
      if (startConfirmed) stop(now,"Switch stopped externally");
      else nextAt=now;
    }
    if (a==Action::Start && acknowledged && on && desiredOn) startConfirmed=true;
  }
  bool startConfirmed=false;
};

