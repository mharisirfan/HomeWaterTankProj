// ESP32-C3 manual relay controller. Trusted home LAN only.
#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <driver/gpio.h>
#include "secrets.h"
#include "Manual.h"
#include <HTTPClient.h>
#include <esp_system.h>
#include "Reading.h"
#include "Dashboard.h"

constexpr gpio_num_t RELAY_PIN = GPIO_NUM_5;
static_assert(sizeof(DASHBOARD_PASSWORD)>=13 && sizeof(DASHBOARD_PASSWORD)<=61, "Set a 12-60 character dashboard password in secrets.h");
static_assert(MAX_RUN_SECONDS>=1 && MAX_RUN_SECONDS<=3600, "Choose a limit from 1 to 3600 seconds");
static_assert(HIGH_STOP_PERCENT>=1 && HIGH_STOP_PERCENT<=100, "Invalid high cutoff");
static_assert(RELAY_PIN!=STOP_PIN || !USE_STOP_SWITCH, "Choose distinct pins");
WebServer server(80);
Manual pump(MAX_RUN_SECONDS*1000UL, HIGH_STOP_PERCENT);
SemaphoreHandle_t lockHandle;
String bootId;
SemaphoreHandle_t mdnsLock;
bool mdnsReady=false;
std::atomic<bool> linkLost(false);

void drive(bool on) {
  if (ENABLE_RELAY) gpio_set_level(RELAY_PIN, on ? 0 : 1); // HIGH releases the open drain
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
  uint32_t now=millis();
  uint32_t age=state.valid?now-state.lastGood:0;
  const char *block=state.startBlock(now);
  xSemaphoreGive(lockHandle);
  char json[512];
  snprintf(json,sizeof(json),
    R"({"relay":%s,"simulation":%s,"seconds":%u,"limit":%u,"age":%u,"sensor":"%s","level":%d,"distance":%.1f,"depth":%.1f,"block":"%s","lastStop":"%s","token":"%s-%u"})",
    state.running?"true":"false", ENABLE_RELAY?"false":"true",
    unsigned(elapsed/1000),unsigned(MAX_RUN_SECONDS),unsigned(age/1000),state.sensor,state.level,
    state.distanceMm/10.0,state.depthMm/10.0,block?block:"",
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

// The sensor's synchronous HTTP requests run separately from the dashboard
// and relay deadline checks. No network I/O while holding the relay lock.
void sensorTask(void *) {
  IPAddress addr;
  unsigned failures=0;
  for (;;) {
    if (WiFi.status()==WL_CONNECTED) {
      if (!uint32_t(addr)) {
        if (strlen(SENSOR_IP)) addr.fromString(SENSOR_IP);
        else {
          xSemaphoreTake(mdnsLock,portMAX_DELAY);
          if (mdnsReady) addr=MDNS.queryHost("watertank",900);
          xSemaphoreGive(mdnsLock);
        }
      }
      Reading r;
      bool received=false;
      if (uint32_t(addr) && addr!=WiFi.localIP()) {
        WiFiClient client;
        HTTPClient http;
        http.setReuse(false);
        http.setConnectTimeout(900);
        http.setTimeout(1200);
        const uint32_t start=millis();
        if (http.begin(client,"http://"+addr.toString()+"/reading")) {
          int code=http.GET();
          if (code==200) {
            received=true;
            if (http.getSize()>0 && http.getSize()<=256) {
              String json=http.getString();
              if (json.length()==size_t(http.getSize()) && millis()-start<3500)
                r.parse(json.c_str());
            }
          } else if (code>0) received=true;
          http.end();
        }
      }
      if (received) {
        failures=0;
        xSemaphoreTake(lockHandle,portMAX_DELAY);
        checkLimits();
        pump.reading(millis(),r.level,r.distanceMm,r.depthMm);
        drive(pump.running);
        xSemaphoreGive(lockHandle);
        Serial.printf("Sensor %s, level %d, distance %.1f cm\n",
                      addr.toString().c_str(),r.level,r.distanceMm/10.0);
      } else {
        if (++failures>=2) {
          addr=IPAddress();
          failures=0;
        }
        Serial.println("No response from TankLocal. Check Wi-Fi or SENSOR_IP.");
      }
    } else addr=IPAddress();
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

static unsigned long lastAttempt;

void beginTankWiFi() {
  WiFi.begin(STASSID, STAPSK);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  lastAttempt = millis();
}

void retryTankWiFi(bool scan) {
  WiFi.disconnect(false);
  delay(100);
  if (scan) {
    Serial.println("WiFi timed out. Scanning for configured network...");
    int count = WiFi.scanNetworks();
    bool found = false;
    for (int i=0; i<count; ++i) {
      if (WiFi.SSID(i)==STASSID) {
        Serial.printf("Configured network found, RSSI %d dBm\n", int(WiFi.RSSI(i)));
        found=true;
      }
    }
    if (!found) Serial.println(count<0 ? "Scan failed" : "Configured network not seen");
    WiFi.scanDelete();
  }
  beginTankWiFi();
}

void setup() {
  if (ENABLE_RELAY) {
    // Preload inactive latch. External bias must also hold OFF during reset.
    gpio_reset_pin(RELAY_PIN);
    gpio_set_pull_mode(RELAY_PIN,GPIO_FLOATING);
    gpio_set_level(RELAY_PIN,1);
    gpio_set_direction(RELAY_PIN,GPIO_MODE_OUTPUT_OD);
    drive(false);
  }
  if (USE_STOP_SWITCH) pinMode(STOP_PIN,INPUT_PULLUP);
  Serial.begin(115200);
  Serial.printf("Controller boot, reset reason=%d\n", (int)esp_reset_reason());
  WiFi.mode(WIFI_STA);
  lockHandle=xSemaphoreCreateMutex();
  mdnsLock=xSemaphoreCreateMutex();
  if (!lockHandle || !mdnsLock || xTaskCreate(safetyTask,"relaySafety",4096,nullptr,3,nullptr)!=pdPASS) {
    drive(false);
    for (;;) delay(1000);
  }
  WiFi.setHostname("tankcontrol");
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](WiFiEvent_t e, WiFiEventInfo_t info) {
    if (e==ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      linkLost=true;
      Serial.printf("WiFi disconnected, reason=%u\n", unsigned(info.wifi_sta_disconnected.reason));
    }
    if (e==ARDUINO_EVENT_WIFI_STA_CONNECTED) Serial.println("WiFi associated, waiting for IP");
  });
  beginTankWiFi();
  while (WiFi.status()!=WL_CONNECTED && millis()-lastAttempt<15000UL) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status()!=WL_CONNECTED) retryTankWiFi(true);

  bootId=String(esp_random(),HEX)+"-"+String(esp_random(),HEX);
  if (xTaskCreate(sensorTask,"readTank",8192,nullptr,1,nullptr)!=pdPASS) {
    Serial.println("Cannot start sensor task");
    for (;;) delay(1000);
  }
  const char *names[]={"X-Tank-Control","X-Start-Token"};
  server.collectHeaders(names,2);
  server.on("/",HTTP_GET,[](){
    if (authorized()) server.send_P(200,"text/html; charset=utf-8",PAGE);
  });
  server.on("/api/status",HTTP_GET,[](){if (authorized()) sendStatus(200);});
  server.on("/api/motor/on",HTTP_POST,[](){command(true);});
  server.on("/api/motor/off",HTTP_POST,[](){command(false);});
}

void loop() {
  static bool serving=false;

  if (WiFi.status()==WL_CONNECTED) {
    if (!serving) {
      Serial.print("Controller http://");
      Serial.println(WiFi.localIP());
      xSemaphoreTake(mdnsLock,portMAX_DELAY);
      mdnsReady=MDNS.begin("tankcontrol");
      if (mdnsReady) MDNS.addService("http","tcp",80);
      xSemaphoreGive(mdnsLock);
      server.begin();
      serving=true;
    }
    server.handleClient();
  } else {
    if (serving) {
      server.stop();
      xSemaphoreTake(mdnsLock,portMAX_DELAY);
      if (mdnsReady) MDNS.end();
      mdnsReady=false;
      xSemaphoreGive(mdnsLock);
      serving=false;
    }
    if (millis()-lastAttempt>=15000UL && WiFi.status()!=WL_CONNECTED) {
      Serial.printf("Waiting for WiFi, status=%d, uptime=%lu s\n", int(WiFi.status()), millis()/1000UL);
      retryTankWiFi(false);
    }
  }
  delay(2);
}
