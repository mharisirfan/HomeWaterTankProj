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
#if __has_include("ota-secrets.h")
#include "ota-secrets.h"
#endif
#ifndef ENABLE_TANK_OTA
#define ENABLE_TANK_OTA 0
#endif
#if ENABLE_TANK_OTA
#include <ArduinoOTA.h>
#include <esp_ota_ops.h>
static_assert(sizeof(OTA_PASSWORD)>=33 && sizeof(OTA_PASSWORD)<=65,
              "Use a private 32-64 character OTA password");
#endif
#if __has_include("cloud-secrets.h")
#include "cloud-secrets.h"
#endif
#ifndef ENABLE_TANK_CLOUD
#define ENABLE_TANK_CLOUD 0
#endif
#if ENABLE_TANK_CLOUD
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#endif

static_assert(MAX_RUN_SECONDS>=1 && MAX_RUN_SECONDS<=6000,"Invalid run limit");
static_assert(SENSOR_TO_BOTTOM_CM>SENSOR_TO_FULL_CM && SENSOR_TO_BOTTOM_CM<=600 &&
              SENSOR_TO_FULL_CM>=25,"Check sensor calibration");
static_assert(!ENABLE_TUYA_CONTROL || sizeof(TUYA_LOCAL_KEY)==17,"A 16-character local key is required");
constexpr int TRIG_PIN=4, ECHO_PIN=3;
constexpr uint32_t SAMPLE_MS=10000;
constexpr uint32_t CLOUD_SYNC_MS=2000; // Faster manual control; sensor sampling stays at 10 s.
constexpr char HOSTNAME[]="control", RELAY_DP[]="108";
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
    if ((ENABLE_TUYA_CONTROL || ENABLE_TANK_CLOUD) && !ntpStarted) {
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
  digitalWrite(TRIG_PIN,LOW); delayMicroseconds(5);
  digitalWrite(TRIG_PIN,HIGH); delayMicroseconds(300);
  digitalWrite(TRIG_PIN,LOW);
  unsigned long duration=pulseIn(ECHO_PIN,HIGH,100000);
  float d=duration/58.0f;
  float measured=(duration && d>=25 && d<=600)?d:NAN;
  xSemaphoreTake(stateLock,portMAX_DELAY);
  sampled=true; lastSample=now; distanceCm=measured;
  xSemaphoreGive(stateLock);
  if (isfinite(measured)) Serial.printf("Distance %.1f cm\n",measured);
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
String makeStatus(bool remote) {
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  Control s=control;
  uint32_t seconds=s.desiredOn?(millis()-s.started)/1000:0;
  float distance,depth; int level; const char *sensor; uint32_t age;
  reading(distance,depth,level,sensor,age);
  xSemaphoreGive(stateLock);
  char json[650];
  snprintf(json,sizeof(json),
    R"({"relay":%s,"pending":%s,"simulation":%s,"seconds":%u,"limit":%u,"age":%u,"sensor":"%s","level":%d,"distance":%.1f,"depth":%.1f,"block":"%s","lastStop":"%s","token":"%s-%u","remote":%s})",
    s.known?(s.actualOn?"true":"false"):"null",s.pending()?"true":"false",
    ENABLE_TUYA_CONTROL?"false":"true",unsigned(seconds),unsigned(MAX_RUN_SECONDS),
    unsigned(age/1000),sensor,level,distance,depth,s.blocked(),s.lastStop,bootId.c_str(),unsigned(s.revision),remote?"true":"false");
  return String(json);
}
void sendStatus(int code) {
  responseHeaders();
  server.send(code,"application/json",makeStatus(false));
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
  xSemaphoreTake(stateLock,portMAX_DELAY);
  reading(distance,depth,level,sensor,age);
  xSemaphoreGive(stateLock);
  char json[160];
  snprintf(json,sizeof(json),
    R"({"state":"%s","distance":%.1f,"depth":%.1f,"level":%d,"ageMs":%u})",
    sensor,distance,depth,level,unsigned(age));
  responseHeaders(); server.send(200,"application/json",json);
}
#if ENABLE_TANK_CLOUD
// Network operations are isolated from the local HTTP server and Tuya task.
// Cloud ON is a separate opt-in, unloaded bench only. No commands without valid TLS/time.
void tankCloudTask(void *) {
  String ackId,ackResult;
  for (;;) {
    const uint32_t started=millis();
    if (WiFi.status()==WL_CONNECTED && time(nullptr)>=1700000000 &&
        strlen(CLOUD_DEVICE_TOKEN)>=32 && strlen(CLOUD_ROOT_CA)>100 &&
        String(CLOUD_SYNC_URL).startsWith("https://")) {
      WiFiClientSecure client;
      client.setCACert(CLOUD_ROOT_CA);
      HTTPClient http;
      http.setConnectTimeout(2500);
      http.setTimeout(3000);
      http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
      if (http.begin(client,CLOUD_SYNC_URL)) {
        http.addHeader("Content-Type","application/json");
        http.addHeader("Authorization",String("Bearer ")+CLOUD_DEVICE_TOKEN);
        if (ackId.length()) {
          http.addHeader("X-Tank-Ack",ackId);
          http.addHeader("X-Tank-Result",ackResult);
        }
        int code=http.POST(makeStatus(ALLOW_REMOTE_MOTOR));
        if (code==200) {
          String response=http.getString();
          ackId=""; ackResult="";
          if (ALLOW_REMOTE_MOTOR && response.length()>0 && response.length()<150 && response!="NONE") {
            char id[37]={},action[4]={},token[40]={},extra=0;
            unsigned long expiry=0;
            // Reject trailing data; compare token to the current boot + revision under lock.
            if (sscanf(response.c_str(),"%36s %3s %39s %lu %c",id,action,token,&expiry,&extra)==4 &&
                strlen(id)==36 && (strcmp(action,"on")==0||strcmp(action,"off")==0)) {
              bool accepted=false;
              xSemaphoreTake(stateLock,portMAX_DELAY);
              tickLocked();
              time_t now=time(nullptr);
              bool current=WiFi.status()==WL_CONNECTED && now>=1700000000 &&
                expiry>static_cast<unsigned long>(now) && expiry-static_cast<unsigned long>(now)<=20 &&
                String(token)==bootId+"-"+String(control.revision);
              if (current) {
                if (strcmp(action,"off")==0) {
                  control.stop(millis(),"Remote stop"); accepted=true;
                } else {
                  float d,depth; int level; const char *sensor; uint32_t age;
                  reading(d,depth,level,sensor,age);
                  if (strcmp(sensor,"Live")==0 && age<13000 && level>=0 && level<100)
                    accepted=control.start(millis(),control.revision);
                }
              }
              xSemaphoreGive(stateLock);
              ackId=id; ackResult=accepted?"accepted":"rejected";
              Serial.printf("Remote request %s: %s\n",action,ackResult.c_str());
            }
          }
        } else Serial.printf("Cloud sync unavailable (HTTP %d)\n",code);
        http.end();
      }
    }
    uint32_t elapsed=millis()-started;
    vTaskDelay(pdMS_TO_TICKS(elapsed>=CLOUD_SYNC_MS?250:CLOUD_SYNC_MS-elapsed));
  }
}
#endif

#if ENABLE_TANK_OTA
// Service is LAN-only and opens only while the relay has a verified OFF.
// ArduinoOTA owns its UDP socket; our existing mDNS instance owns control.local.
// The control mutex protects the start gate, but is never held during network I/O.
constexpr uint16_t OTA_PORT=3232;
bool otaReady=false, otaListening=false;
void configureOTA() {
  const esp_partition_t *next=esp_ota_get_next_update_partition(nullptr);
  if (!next) {
    Serial.println("OTA unavailable: install a dual-app partition layout over USB");
    return;
  }
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.setMdnsEnabled(false);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    xSemaphoreTake(stateLock,portMAX_DELAY);
    control.beginOtaUpdate(millis());
    xSemaphoreGive(stateLock);
    Serial.println("OTA update started; motor starts blocked");
  });
  ArduinoOTA.onProgress([](unsigned int progress,unsigned int total) {
    static unsigned int previous=101;
    const unsigned int pct=total?unsigned((uint64_t(progress)*100)/total):0;
    if (pct==0 || (pct/10)!=previous/10) {
      Serial.printf("OTA %u%%\n",pct); previous=pct;
    }
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("OTA complete; rebooting");
    // Keep the motor start interlock set until reboot.
  });
  ArduinoOTA.onError([](ota_error_t error) {
    xSemaphoreTake(stateLock,portMAX_DELAY);
    control.finishOtaUpdate(millis());
    xSemaphoreGive(stateLock);
    Serial.printf("OTA error: %u\n",unsigned(error));
  });
  otaReady=true;
  Serial.printf("OTA app slot: %u bytes\n",unsigned(next->size));
}
void serviceOTA() {
  if (!otaReady) return;
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  const bool safe=control.beginOtaPoll();
  xSemaphoreGive(stateLock);
  if (!safe) {
    // Discard pending OTA authentication if the relay starts or Wi-Fi drops.
    if (otaListening) { ArduinoOTA.end(); otaListening=false; }
    return;
  }
  if (!otaListening) {
    ArduinoOTA.begin();
    otaListening=true;
    Serial.print("OTA ready: "); Serial.print(WiFi.localIP());
    Serial.printf(":%u (control.local)\n",unsigned(OTA_PORT));
  }
  ArduinoOTA.handle();
  xSemaphoreTake(stateLock,portMAX_DELAY);
  // Success normally reboots inside handle(). Any return after a transfer
  // must reverify OFF before permitting another start.
  control.finishOtaUpdate(millis());
  control.endOtaPoll();
  xSemaphoreGive(stateLock);
}
#endif

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN,OUTPUT); digitalWrite(TRIG_PIN,LOW);
  pinMode(ECHO_PIN,INPUT);
  stateLock=xSemaphoreCreateMutex();
  if (!stateLock) {Serial.println("Cannot allocate state mutex"); for (;;) delay(1000);}
  bootId=String(esp_random(),HEX)+"-"+String(esp_random(),HEX);
  nin.setTimeout(2000);
  setupWiFi();
#if ENABLE_TANK_OTA
  configureOTA();
#endif
  if (xTaskCreate(tuyaTask,"tuya",8192,nullptr,2,nullptr)!=pdPASS) {
    Serial.println("Could not start Tuya worker; no control available");
    for (;;) delay(1000);
  }
#if ENABLE_TANK_CLOUD
  if (xTaskCreate(tankCloudTask,"tankCloud",12288,nullptr,1,nullptr)!=pdPASS)
    Serial.println("Cloud task unavailable; local control remains available");
#endif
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
#if ENABLE_TANK_OTA
  serviceOTA();
#endif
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
          Serial.println("Dashboard: http://control.local");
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

