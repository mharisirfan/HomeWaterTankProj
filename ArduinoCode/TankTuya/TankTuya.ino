// ESP32-C3 tank sensor + LAN dashboard + NIN local Tuya 3.5 control.
// Manual unloaded bench testing only; a network command is not a safety cutoff.
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <LynkTuya.h>
#include <atomic>
#include <time.h>
#include <math.h>
#include <esp_system.h>
#include "secrets.h"
#include "Control.h"
#include "Dashboard.h"

static_assert(MAX_RUN_SECONDS>=1 && MAX_RUN_SECONDS<=3600,"Invalid run limit");
static_assert(SENSOR_TO_BOTTOM_CM>SENSOR_TO_FULL_CM && SENSOR_TO_BOTTOM_CM<=600 &&
              SENSOR_TO_FULL_CM>=25,"Check sensor calibration");
static_assert(!ENABLE_TUYA_CONTROL || sizeof(TUYA_LOCAL_KEY)==17,"A 16-character local key is required");
constexpr int TRIG_PIN=4, ECHO_PIN=3;
constexpr uint32_t SAMPLE_MS=10000;
constexpr char HOSTNAME[]="tanktuya", RELAY_DP[]="108";
IPAddress switchIP(192,168,18,20);
LynkTuyaDevice<TUYA_V35> nin(switchIP,TUYA_LOCAL_KEY);
WebServer server(80);
Control control(MAX_RUN_SECONDS*1000UL);
SemaphoreHandle_t stateLock;
std::atomic<bool> linkLost(false);
String bootId;
bool ntpStarted=false, sampled=false, serving=false, mdnsRunning=false;
uint32_t lastReconnect=0, lastSample=0;
float distanceCm=NAN;

void beginWiFi() {
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  WiFi.begin(STASSID,STAPSK);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  lastReconnect=millis();
}
void setupWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
    if (event==ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      linkLost=true;
      Serial.printf("Wi-Fi disconnected (reason=%u)\n",unsigned(info.wifi_sta_disconnected.reason));
    } else if (event==ARDUINO_EVENT_WIFI_STA_GOT_IP) {
      Serial.print("Wi-Fi connected: "); Serial.println(WiFi.localIP());
    }
  });
  beginWiFi();
  uint32_t start=millis();
  while (WiFi.status()!=WL_CONNECTED && millis()-start<15000UL) {
    delay(500); Serial.print(".");
  }
  Serial.println();
  if (WiFi.status()!=WL_CONNECTED) {
    WiFi.disconnect(false); delay(100);
    int count=WiFi.scanNetworks();
    bool found=false;
    for (int i=0;i<count;++i) {
      if (WiFi.SSID(i)==STASSID) {
        found=true;
        Serial.printf("Target Wi-Fi RSSI=%d dBm, channel=%d\n",int(WiFi.RSSI(i)),int(WiFi.channel(i)));
      }
    }
    if (!found) Serial.printf("Configured network not seen; scan result=%d\n",count);
    WiFi.scanDelete();
    beginWiFi();
  }
}
void maintainWiFi() {
  if (WiFi.status()==WL_CONNECTED) {
    if (ENABLE_TUYA_CONTROL && !ntpStarted) {
      configTime(0,0,"pool.ntp.org","time.google.com");
      ntpStarted=true;
    }
  } else if (millis()-lastReconnect>=15000UL) {
    WiFi.disconnect(false); delay(100); beginWiFi();
  }
}
// Called under stateLock. Loss invalidates any in-flight reply even after rapid reconnect.
void tickLocked() {
  uint32_t now=millis();
  if (linkLost.exchange(false)) control.tick(now,false);
  control.tick(now,WiFi.status()==WL_CONNECTED &&
                   (!ENABLE_TUYA_CONTROL || time(nullptr)>=1700000000));
}
void tuyaTask(void *) {
  bool simulatedOn=false;
  for (;;) {
    xSemaphoreTake(stateLock,portMAX_DELAY);
    tickLocked();
    Action a=control.take(millis());
    xSemaphoreGive(stateLock);
    if (a!=Action::None) {
      bool ack=true, known=false, on=false;
      if (!ENABLE_TUYA_CONTROL) {
        if (a==Action::Start) simulatedOn=true;
        if (a==Action::Stop) simulatedOn=false;
        known=true; on=simulatedOn;
      } else {
        if (a==Action::Start) ack=nin.turnOn(true,RELAY_DP);
        if (a==Action::Stop) ack=nin.turnOff(true,RELAY_DP);
        if (a!=Action::Read) vTaskDelay(pdMS_TO_TICKS(300));
        known=nin.getRelayState(on,RELAY_DP);
      }
      xSemaphoreTake(stateLock,portMAX_DELAY);
      tickLocked();
      control.complete(millis(),ack,known,on);
      xSemaphoreGive(stateLock);
      if (a!=Action::Read || !known)
        Serial.printf("Tuya %s: ack=%d, reported=%s\n",
                      a==Action::Start?"ON":a==Action::Stop?"OFF":"read",
                      int(ack),known?(on?"ON":"OFF"):"UNKNOWN");
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
void sampleIfDue() {
  uint32_t now=millis();
  if (sampled && now-lastSample<SAMPLE_MS) return;
  sampled=true; lastSample=now;
  digitalWrite(TRIG_PIN,LOW); delayMicroseconds(5);
  digitalWrite(TRIG_PIN,HIGH); delayMicroseconds(300);
  digitalWrite(TRIG_PIN,LOW);
  unsigned long duration=pulseIn(ECHO_PIN,HIGH,100000);
  float d=duration/58.0f;
  distanceCm=(duration && d>=25 && d<=600)?d:NAN;
  if (isfinite(distanceCm)) Serial.printf("Distance %.1f cm\n",distanceCm);
  else Serial.println("Invalid echo");
}
void reading(float &distance,float &depth,int &level,const char *&sensor,uint32_t &age) {
  age=sampled?millis()-lastSample:0;
  distance=0; depth=0; level=-1;
  sensor=!sampled?"Waiting":!isfinite(distanceCm)?"Sensor error":age>=13000?"Stale":"Live";
  if (sampled && isfinite(distanceCm)) {
    distance=distanceCm;
    float full=SENSOR_TO_BOTTOM_CM-SENSOR_TO_FULL_CM;
    depth=fminf(full,fmaxf(0,SENSOR_TO_BOTTOM_CM-distance));
    level=lroundf(100*depth/full);
  }
}
void responseHeaders() {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Frame-Options","DENY");
}
void sendStatus(int code) {
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  Control s=control;
  uint32_t seconds=s.desiredOn?(millis()-s.started)/1000:0;
  xSemaphoreGive(stateLock);
  float distance,depth; int level; const char *sensor; uint32_t age;
  reading(distance,depth,level,sensor,age);
  char json[600];
  snprintf(json,sizeof(json),
    R"({"relay":%s,"pending":%s,"simulation":%s,"seconds":%u,"limit":%u,"age":%u,"sensor":"%s","level":%d,"distance":%.1f,"depth":%.1f,"block":"%s","lastStop":"%s","token":"%s-%u"})",
    s.known?(s.actualOn?"true":"false"):"null",s.pending()?"true":"false",
    ENABLE_TUYA_CONTROL?"false":"true",unsigned(seconds),unsigned(MAX_RUN_SECONDS),
    unsigned(age/1000),sensor,level,distance,depth,s.blocked(),s.lastStop,bootId.c_str(),unsigned(s.revision));
  responseHeaders();
  server.send(code,"application/json",json);
}
void command(bool start) {
  if (server.header("X-Tank-Control")!="manual") {
    responseHeaders(); server.send(403,"text/plain","Missing control header"); return;
  }
  String token=server.header("X-Start-Token");
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  bool ok=true;
  if (start) ok=token==bootId+"-"+String(control.revision) && control.start(millis(),control.revision);
  else control.stop(millis(),"Manual stop");
  xSemaphoreGive(stateLock);
  sendStatus(ok?202:409);
}
void serveReading() {
  float distance,depth; int level; const char *sensor; uint32_t age;
  reading(distance,depth,level,sensor,age);
  char json[160];
  snprintf(json,sizeof(json),
    R"({"state":"%s","distance":%.1f,"depth":%.1f,"level":%d,"ageMs":%u})",
    sensor,distance,depth,level,unsigned(age));
  responseHeaders(); server.send(200,"application/json",json);
}
void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN,OUTPUT); digitalWrite(TRIG_PIN,LOW);
  pinMode(ECHO_PIN,INPUT);
  stateLock=xSemaphoreCreateMutex();
  if (!stateLock) {Serial.println("Cannot allocate state mutex"); for (;;) delay(1000);}
  bootId=String(esp_random(),HEX)+"-"+String(esp_random(),HEX);
  nin.setTimeout(2000);
  setupWiFi();
  if (xTaskCreate(tuyaTask,"tuya",8192,nullptr,2,nullptr)!=pdPASS) {
    Serial.println("Could not start Tuya worker; no control available");
    for (;;) delay(1000);
  }
  const char *headers[]={"X-Tank-Control","X-Start-Token"};
  server.collectHeaders(headers,2);
  server.on("/",HTTP_GET,[](){responseHeaders();server.send_P(200,"text/html; charset=utf-8",PAGE);});
  server.on("/reading",HTTP_GET,serveReading);
  server.on("/api/status",HTTP_GET,[](){sendStatus(200);});
  server.on("/api/motor/on",HTTP_POST,[](){command(true);});
  server.on("/api/motor/off",HTTP_POST,[](){command(false);});
  Serial.println(ENABLE_TUYA_CONTROL?"Real LAN control: unloaded bench only":"Simulation: no Tuya commands");
}
void loop() {
  maintainWiFi();
  sampleIfDue();
  if (WiFi.status()==WL_CONNECTED) {
    if (!serving) {
      server.begin(); serving=true;
      Serial.print("Dashboard: http://"); Serial.println(WiFi.localIP());
    }
    if (!mdnsRunning) {
      static uint32_t lastAttempt=millis()-10000UL;
      if (millis()-lastAttempt>=10000UL) {
        lastAttempt=millis();
        mdnsRunning=MDNS.begin(HOSTNAME);
        if (mdnsRunning) {
          MDNS.addService("http","tcp",80);
          Serial.println("Dashboard: http://tanktuya.local");
        }
      }
    }
    server.handleClient();
  } else if (serving) {
    server.stop(); serving=false;
    if (mdnsRunning) MDNS.end();
    mdnsRunning=false;
  }
  delay(2);
}
