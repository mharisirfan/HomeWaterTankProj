// ESP32-C3 manual relay controller. Trusted home LAN only.
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <driver/gpio.h>
#include "secrets.h"
#include "Manual.h"
#include "Sign.h"
#include "Dashboard.h"

static_assert(sizeof(SENSOR_KEY)>=25 && sizeof(DASHBOARD_PASSWORD)>=13, "Set unique keys in secrets.h");
static_assert(MAX_RUN_SECONDS>=1 && MAX_RUN_SECONDS<=3600, "Choose a limit from 1 to 3600 seconds");
static_assert(HIGH_STOP_PERCENT>=1 && HIGH_STOP_PERCENT<=100, "Invalid high cutoff");
static_assert(RELAY_PIN!=STOP_PIN || !USE_STOP_SWITCH, "Choose distinct pins");
WebServer server(80);
Manual pump(MAX_RUN_SECONDS*1000UL, HIGH_STOP_PERCENT);
SemaphoreHandle_t lockHandle;
String challenge, bootId;
uint32_t issued;
std::atomic<bool> linkLost(false);

void drive(bool on) {
  if (ENABLE_RELAY) digitalWrite(RELAY_PIN, (on != RELAY_ACTIVE_LOW) ? HIGH : LOW);
}

// Shared by the safety task and HTTP handlers under the same mutex.
void checkLimits() {
  bool lost = linkLost.exchange(false);
  bool wifi = !lost && WiFi.status()==WL_CONNECTED;
  bool stop = USE_STOP_SWITCH && digitalRead(STOP_PIN)==HIGH;
  if (stop && !pump.stopPressed) ++pump.revision;
  pump.tick(millis(), wifi, stop);
  drive(pump.running);
}

void safetyTask(void *) {
  for (;;) {
    xSemaphoreTake(lockHandle, portMAX_DELAY);
    checkLimits();
    xSemaphoreGive(lockHandle);
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

bool authorized() {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Frame-Options","DENY");
  if (server.header("Authorization").startsWith("Digest ") &&
      server.authenticate("tank", DASHBOARD_PASSWORD)) return true;
  server.requestAuthentication(DIGEST_AUTH, "Water tank");
  return false;
}

void sendStatus(int code) {
  xSemaphoreTake(lockHandle, portMAX_DELAY);
  checkLimits();
  Manual state = pump;
  uint32_t elapsed = state.running ? millis()-state.started : 0;
  xSemaphoreGive(lockHandle);
  char json[512];
  snprintf(json,sizeof(json),
    R"({"relay":%s,"simulation":%s,"seconds":%u,"limit":%u,"sensor":"%s","level":%d,"distance":%.1f,"depth":%.1f,"block":"%s","lastStop":"%s","token":"%s-%u"})",
    state.running?"true":"false", ENABLE_RELAY?"false":"true",
    unsigned(elapsed/1000),unsigned(MAX_RUN_SECONDS),state.sensor,state.level,
    state.distanceMm/10.0,state.depthMm/10.0,state.blocked()?state.blocked():"",
    state.lastStop,bootId.c_str(),unsigned(state.revision));
  server.send(code,"application/json",json);
}

void command(bool start) {
  if (!authorized()) return;
  if (server.header("X-Tank-Control")!="manual") {
    server.send(403,"text/plain","Missing control header");
    return;
  }
  String token = server.header("X-Start-Token");
  xSemaphoreTake(lockHandle,portMAX_DELAY);
  checkLimits();
  bool ok = true;
  if (start) {
    ok = token == bootId + "-" + String(pump.revision) && pump.on(millis(),pump.revision);
  } else pump.off("Manual stop");
  drive(pump.running);
  xSemaphoreGive(lockHandle);
  sendStatus(ok ? 200 : 409);
}

void receiveReading() {
  String body=server.arg("plain");
  String mac=server.header("X-Signature");
  if (challenge.length()!=32 || millis()-issued>=4000 || body.length()>20 ||
      mac.length()!=64 || !signReading(challenge,body).equalsConstantTime(mac)) {
    server.send(403,"text/plain","Invalid or expired report");
    return;
  }
  challenge="";
  int level=-1, distance=0, depth=0;
  char extra;
  if (sscanf(body.c_str(),"%3d,%4d,%4d%c",&level,&distance,&depth,&extra)!=3) level=-1;
  xSemaphoreTake(lockHandle,portMAX_DELAY);
  checkLimits();
  pump.reading(millis(),level,distance,depth);
  drive(pump.running);
  xSemaphoreGive(lockHandle);
  server.send(200,"text/plain","OK");
}

void setup() {
  if (ENABLE_RELAY) {
    // Preload inactive latch. External bias must also hold OFF during reset.
    gpio_set_level((gpio_num_t)RELAY_PIN, RELAY_ACTIVE_LOW ? 1 : 0);
    pinMode(RELAY_PIN,OUTPUT);
    drive(false);
  }
  if (USE_STOP_SWITCH) pinMode(STOP_PIN,INPUT_PULLUP);
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  lockHandle=xSemaphoreCreateMutex();
  if (!lockHandle || xTaskCreate(safetyTask,"relaySafety",4096,nullptr,3,nullptr)!=pdPASS) {
    drive(false);
    for (;;) delay(1000);
  }
  WiFi.setHostname("watertank");
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](WiFiEvent_t e) {
    if (e==ARDUINO_EVENT_WIFI_STA_DISCONNECTED) linkLost=true;
  });
  WiFi.begin(STASSID,STAPSK);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  bootId=nonce();
  const char *names[]={"X-Signature","X-Tank-Control","X-Start-Token"};
  server.collectHeaders(names,3);
  server.on("/",HTTP_GET,[](){
    if (authorized()) server.send_P(200,"text/html; charset=utf-8",PAGE);
  });
  server.on("/api/challenge",HTTP_GET,[](){
    challenge=nonce();
    issued=millis();
    server.sendHeader("Cache-Control","no-store");
    server.send(200,"text/plain",challenge);
  });
  server.on("/api/reading",HTTP_POST,receiveReading);
  server.on("/api/status",HTTP_GET,[](){if (authorized()) sendStatus(200);});
  server.on("/api/motor/on",HTTP_POST,[](){command(true);});
  server.on("/api/motor/off",HTTP_POST,[](){command(false);});
}

void loop() {
  static bool serving=false;
  static uint32_t retry=0;
  if (WiFi.status()==WL_CONNECTED) {
    if (!serving) {
      Serial.print("Controller http://");
      Serial.println(WiFi.localIP());
      if (MDNS.begin("watertank")) MDNS.addService("http","tcp",80);
      server.begin();
      serving=true;
    }
    server.handleClient();
  } else {
    if (serving) {
      server.stop();
      MDNS.end();
      serving=false;
    }
    if (millis()-retry>=15000) {
      retry=millis();
      WiFi.reconnect();
    }
  }
  delay(2);
}
