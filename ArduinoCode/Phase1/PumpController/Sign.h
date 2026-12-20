#pragma once
#include <mbedtls/md.h>
#include <esp_system.h>

inline String nonce() {
  char hex[33];
  snprintf(hex, sizeof(hex), "%08x%08x%08x%08x", (unsigned)esp_random(),
           (unsigned)esp_random(), (unsigned)esp_random(), (unsigned)esp_random());
  return String(hex);
}
inline String signReading(const String &challenge, const String &body) {
  String input = challenge + ":" + body;
  unsigned char mac[32];
  auto md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  if (!md || mbedtls_md_hmac(md, (const unsigned char*)SENSOR_KEY, strlen(SENSOR_KEY),
        (const unsigned char*)input.c_str(), input.length(), mac)) return String();
  char hex[65];
  for (int i=0; i<32; i++) snprintf(hex+2*i, 3, "%02x", mac[i]);
  return String(hex);
}
