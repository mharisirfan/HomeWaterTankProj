#pragma once
// Copy to private geyser-secrets.h only after verifying the Geyser's own DP/IP/key.
#define ENABLE_GEYSER_CONTROL 0
constexpr uint8_t GEYSER_IP[4]={192,168,18,0};
constexpr char GEYSER_LOCAL_KEY[]="REPLACE_WITH_KEY";
constexpr auto GEYSER_PROTOCOL=TUYA_V35;
constexpr char GEYSER_RELAY_DP[]="108";
constexpr unsigned GEYSER_MAX_RUN_SECONDS=60;
// Explicit supervised unloaded bench opt-in, after LAN verification.
constexpr bool ALLOW_REMOTE_GEYSER=false;
