#pragma once
#include <HTTPClient.h>
#include "Sign.h"

static_assert(sizeof(SENSOR_KEY) >= 25, "Choose the same long sensor key on both boards");
IPAddress controller;
bool publishReading() {
  if (!uint32_t(controller)) {
    if (strlen(CONTROLLER_IP)) controller.fromString(CONTROLLER_IP);
    else controller = MDNS.queryHost("watertank", 800);
    if (!uint32_t(controller)) return false;
  }
  String base = "http://" + controller.toString();
  WiFiClient client;
  HTTPClient http;
  http.setConnectTimeout(900);
  http.setTimeout(1200);
  http.setReuse(false);
  if (!http.begin(client, base + "/api/challenge")) return false;
  String challenge;
  if (http.GET() == 200) challenge = http.getString();
  http.end();
  if (challenge.length() != 32) return false;
  String body = "error";
  if (isfinite(filteredDistance) && millis()-lastValidTime < 2000 &&
      consecutiveErrors < SENSOR_ERROR_THRESHOLD) {
    float depth = fminf(FULL_WATER_HEIGHT_CM, fmaxf(0, SENSOR_TO_BOTTOM_CM-filteredDistance));
    body = String(lroundf(100*depth/FULL_WATER_HEIGHT_CM)) + "," +
           String(lroundf(filteredDistance*10)) + "," + String(lroundf(depth*10));
  }
  String signature = signReading(challenge, body);
  if (signature.length()!=64 || !http.begin(client,base+"/api/reading")) return false;
  http.addHeader("Content-Type","text/plain");
  http.addHeader("X-Signature",signature);
  int result = http.POST(body);
  http.end();
  Serial.printf("Report %s, HTTP %d\n",body.c_str(),result);
  return result==200;
}
