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
#include "Timer.h"
#include "Weekly.h"
#include <Preferences.h>
#include "SensorFilter.h"
#include "Dashboard.h"
#if __has_include("geyser-secrets.h")
#include "geyser-secrets.h"
#endif
#ifndef ENABLE_GEYSER_CONTROL
#define ENABLE_GEYSER_CONTROL 0
#endif
#if __has_include("ota-secrets.h")
#include "ota-secrets.h"
#endif
#ifndef ENABLE_SCHEDULED_MOTOR_ON
#define ENABLE_SCHEDULED_MOTOR_ON 0
#endif
#ifndef ENABLE_SCHEDULED_GEYSER_ON
#define ENABLE_SCHEDULED_GEYSER_ON 0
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
#if defined(CONFIG_IDF_TARGET_ESP32C3)
constexpr int TRIG_PIN=4, ECHO_PIN=3;
#elif defined(CONFIG_IDF_TARGET_ESP32)
constexpr int TRIG_PIN=26, ECHO_PIN=27;
#else
#error Unsupported ESP32 target
#endif
constexpr uint32_t SENSOR_SHOT_MS=150, SENSOR_BATCH_GAP_MS=2000;
constexpr uint32_t CLOUD_SYNC_MS=2000; // Independent of the sensor batch.
constexpr char HOSTNAME[]="control", RELAY_DP[]="108";
IPAddress switchIP(192,168,18,20);
LynkTuyaDevice<TUYA_V35> nin(switchIP,TUYA_LOCAL_KEY);
#if ENABLE_GEYSER_CONTROL
static_assert(sizeof(GEYSER_LOCAL_KEY)==17,"Geyser needs its own 16-character key");
static_assert(GEYSER_MAX_RUN_SECONDS>=1 && GEYSER_MAX_RUN_SECONDS<=25200,"Invalid geyser run limit");
static_assert(!(GEYSER_IP[0]==192 && GEYSER_IP[1]==168 && GEYSER_IP[2]==18 && GEYSER_IP[3]==20),
              "Geyser and Motor must have different LAN IPs");
IPAddress geyserIP(GEYSER_IP[0],GEYSER_IP[1],GEYSER_IP[2],GEYSER_IP[3]);
LynkTuyaDevice<GEYSER_PROTOCOL> geyserDevice(geyserIP,GEYSER_LOCAL_KEY);
Control geyserControl(GEYSER_MAX_RUN_SECONDS*1000UL);
RelayTimer geyserTimer;
WeeklyBook geyserWeekly;
bool geyserWorkerReady=false;
#endif
WebServer server(80);
Control control(MAX_RUN_SECONDS*1000UL);
RelayTimer motorTimer;
WeeklyBook motorWeekly;
Preferences weeklyPrefs;
bool weeklyPrefsReady=false;
bool storeWeekly(const char *key,const WeeklyData &data) {
  return weeklyPrefsReady && weeklyPrefs.putBytes(key,&data,sizeof(data))==sizeof(data);
}
void loadWeekly(WeeklyBook &book,const char *key) {
  WeeklyData data;
  bool ok=weeklyPrefsReady;
  if(ok && weeklyPrefs.isKey(key))
    ok=weeklyPrefs.getBytesLength(key)==sizeof(data) && weeklyPrefs.getBytes(key,&data,sizeof(data))==sizeof(data);
  book.restore(data,ok);
}
SemaphoreHandle_t stateLock;
std::atomic<bool> linkLost(false);
String bootId;
bool ntpStarted=false, sampled=false, serving=false, mdnsRunning=false;
uint32_t lastReconnect=0, lastSample=0;
float distanceCm=NAN, lastGoodDistanceCm=NAN;
uint32_t lastGoodSample=0;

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
    if ((ENABLE_TUYA_CONTROL || ENABLE_TANK_CLOUD || ENABLE_GEYSER_CONTROL) && !ntpStarted) {
      configTime(0,0,"pool.ntp.org","time.google.com");
      ntpStarted=true;
    }
  } else if (millis()-lastReconnect>=15000UL) {
    WiFi.disconnect(false); delay(100); beginWiFi();
  }
}
uint32_t timerEpoch() {
  const time_t t=time(nullptr);
  return t>=TIMER_VALID_CLOCK && uint64_t(t)<=UINT32_MAX?uint32_t(t):0;
}
// Called under stateLock. Loss invalidates any in-flight reply even after rapid reconnect.
void tickLocked() {
  uint32_t now=millis();
  if (linkLost.exchange(false)) {
    control.tick(now,false);
    if(motorTimer.action==TimerAction::On)motorTimer.clear(control,"Scheduled ON cancelled; Wi-Fi lost");
#if ENABLE_GEYSER_CONTROL
    geyserControl.tick(now,false);
    if(geyserTimer.action==TimerAction::On)geyserTimer.clear(geyserControl,"Scheduled ON cancelled; Wi-Fi lost");
#endif
  }
  control.tick(now,WiFi.status()==WL_CONNECTED &&
                   (!ENABLE_TUYA_CONTROL || time(nullptr)>=1700000000));
#if ENABLE_GEYSER_CONTROL
  geyserControl.tick(now,geyserWorkerReady && WiFi.status()==WL_CONNECTED && time(nullptr)>=1700000000);
#endif
  const auto epoch=timerEpoch();
  const bool sensorOk=sampled && isfinite(distanceCm) && now-lastSample<13000 &&
    distanceCm>SENSOR_TO_FULL_CM;
  motorWeekly.tick(control,motorTimer,now,epoch,ENABLE_SCHEDULED_MOTOR_ON,sensorOk,[](const WeeklyData &d){return storeWeekly("motor",d);});
  motorTimer.tick(control,now,epoch,ENABLE_SCHEDULED_MOTOR_ON,sensorOk);
#if ENABLE_GEYSER_CONTROL
  geyserWeekly.tick(geyserControl,geyserTimer,now,epoch,ENABLE_SCHEDULED_GEYSER_ON,true,[](const WeeklyData &d){return storeWeekly("geyser",d);});
  geyserTimer.tick(geyserControl,now,epoch,ENABLE_SCHEDULED_GEYSER_ON,true);
#endif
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
#if ENABLE_GEYSER_CONTROL
// Separate client and task; an offline Geyser cannot block Motor's networking.
void geyserTask(void *) {
  for (;;) {
    xSemaphoreTake(stateLock,portMAX_DELAY);
    tickLocked();
    Action a=geyserControl.take(millis());
    xSemaphoreGive(stateLock);
    if (a!=Action::None) {
      bool ack=true,on=false,known=false;
      if (a==Action::Start) ack=geyserDevice.turnOn(true,GEYSER_RELAY_DP);
      if (a==Action::Stop) ack=geyserDevice.turnOff(true,GEYSER_RELAY_DP);
      if (a!=Action::Read) vTaskDelay(pdMS_TO_TICKS(300));
      known=geyserDevice.getRelayState(on,GEYSER_RELAY_DP);
      xSemaphoreTake(stateLock,portMAX_DELAY);
      tickLocked();
      geyserControl.complete(millis(),ack,known,on);
      xSemaphoreGive(stateLock);
      if (a!=Action::Read || !known)
        Serial.printf("Geyser %s: ack=%d, reported=%s\n",
                      a==Action::Start?"ON":a==Action::Stop?"OFF":"read",
                      int(ack),known?(on?"ON":"OFF"):"UNKNOWN");
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}
#endif
void sampleIfDue() {
  static SensorFilter filter;
  static uint32_t lastShot=0;
  static bool started=false;
  const uint32_t now=millis();
  if (started && now-lastShot<SENSOR_SHOT_MS) return;
  // Never combine echoes separated by a prolonged Wi-Fi/OTA/web-server stall.
  if (filter.attempts() && now-lastShot>SENSOR_BATCH_GAP_MS) filter.reset();
  lastShot=now;
  started=true;
  digitalWrite(TRIG_PIN,LOW); delayMicroseconds(5);
  digitalWrite(TRIG_PIN,HIGH); delayMicroseconds(300);
  digitalWrite(TRIG_PIN,LOW);
  // A 600 cm round trip is about 35 ms. Bound pulseIn blocking time.
  const unsigned long duration=pulseIn(ECHO_PIN,HIGH,40000);
  const float raw=duration ? duration/58.0f : NAN;
  const bool complete=filter.add(raw);
  if (duration) Serial.printf("Raw echo %u/%u: %.1f cm (%lu us)\n",
    unsigned(filter.attempts()),unsigned(SensorFilter::SAMPLE_COUNT),raw,duration);
  else Serial.printf("Raw echo %u/%u: timeout\n",
    unsigned(filter.attempts()),unsigned(SensorFilter::SAMPLE_COUNT));
  if (!complete) return;
  const auto result=filter.result();
  filter.reset();
  xSemaphoreTake(stateLock,portMAX_DELAY);
  sampled=true;
  lastSample=millis();
  distanceCm=result.distance; // NAN on disagreement: never republish a stale value as live.
  if (isfinite(result.distance)) {
    lastGoodDistanceCm=result.distance;
    lastGoodSample=lastSample;
  }
  xSemaphoreGive(stateLock);
  if (isfinite(result.distance))
    Serial.printf("Filtered distance %.1f cm (%u/%u agree)\n",result.distance,
      unsigned(result.agreeing),unsigned(SensorFilter::SAMPLE_COUNT));
  else Serial.printf("Sensor error: %u/%u valid, %u/%u agree\n",
    unsigned(result.valid),unsigned(SensorFilter::SAMPLE_COUNT),
    unsigned(result.agreeing),unsigned(SensorFilter::SAMPLE_COUNT));
}
void reading(float &distance,float &depth,int &level,const char *&sensor,uint32_t &age) {
  // Cache the last valid measurement for display even through rejected batches.
  // Health always describes the current batch; remote/scheduled start must still
  // require a live sensor. Never report a cached value as a fresh valid batch.
  const bool hasGood=isfinite(lastGoodDistanceCm);
  age=hasGood?millis()-lastGoodSample:sampled?millis()-lastSample:0;
  distance=0; depth=0; level=-1;
  sensor=!sampled?"Waiting":!isfinite(distanceCm)?"Sensor error":age>=13000?"Stale":"Live";
  if (hasGood) {
    distance=lastGoodDistanceCm;
    float full=SENSOR_TO_BOTTOM_CM-SENSOR_TO_FULL_CM;
    depth=fminf(full,fmaxf(0,SENSOR_TO_BOTTOM_CM-distance));
    level=lroundf(100*depth/full);
  }
}
void responseHeaders() {
  server.sendHeader("Cache-Control","no-store");
  server.sendHeader("X-Frame-Options","DENY");
}
String timerJson(const RelayTimer &t,uint32_t now,uint32_t epoch,bool allowOn) {
  char buf[350];
  snprintf(buf,sizeof(buf),R"({"supported":true,"allowOn":%s,"clock":%s,"action":"%s","mode":"%s","remaining":%u,"due":%u,"run":%u,"automatic":%s,"last":"%s"})",
    allowOn?"true":"false",epoch>=TIMER_VALID_CLOCK?"true":"false",t.actionName(),t.modeName(),
    unsigned(t.remaining(now,epoch)),unsigned(t.dueEpoch),unsigned(t.runSeconds),t.automatic?"true":"false",t.last);
  return String(buf);
}
String weeklyJson(const WeeklyBook &book,uint32_t epoch) {
  String out;out.reserve(1500);
  out=R"({"supported":true,"ready":)";
  out+=book.writable?"true":"false";
  out+=R"(,"clock":)";out+=epoch>=TIMER_VALID_CLOCK?"true":"false";
  out+=R"(,"last":")";out+=book.last;out+=R"(","entries":[)";
  bool first=true;
  for(unsigned slot=0;slot<WEEKLY_SLOTS;++slot) {
    const auto &e=book.data.entries[slot];if(!e.used())continue;
    if(!first)out+=',';first=false;
    char b[160];
    snprintf(b,sizeof(b),R"({"slot":%u,"days":%u,"minute":%u,"run":%u,"on":%s,"enabled":%s,"next":%u})",slot,unsigned(e.days),unsigned(e.minute),unsigned(e.run),e.on()?"true":"false",e.enabled()?"true":"false",unsigned(weeklyNext(e,epoch)));
    out+=b;
  }
  out+="]}";return out;
}
String makeStatus(bool remote, bool remoteGeyser) {
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  Control s=control;
  RelayTimer mt=motorTimer;
  WeeklyBook mw=motorWeekly;
  const uint32_t statusNow=millis(),epoch=timerEpoch();
#if ENABLE_GEYSER_CONTROL
  Control g=geyserControl;
  RelayTimer gt=geyserTimer;
  WeeklyBook gw=geyserWeekly;
  bool gAvailable=geyserWorkerReady;
#endif
  uint32_t seconds=s.desiredOn?(statusNow-s.started)/1000:0;
  float distance,depth; int level; const char *sensor; uint32_t age;
  reading(distance,depth,level,sensor,age);
  xSemaphoreGive(stateLock);
  char json[650];
  snprintf(json,sizeof(json),
    R"({"relay":%s,"pending":%s,"simulation":%s,"seconds":%u,"limit":%u,"age":%u,"sensor":"%s","level":%d,"distance":%.1f,"depth":%.1f,"block":"%s","lastStop":"%s","token":"%s-%u","remote":%s})",
    s.known?(s.actualOn?"true":"false"):"null",s.pending()?"true":"false",
    ENABLE_TUYA_CONTROL?"false":"true",unsigned(seconds),unsigned(MAX_RUN_SECONDS),
    unsigned(age/1000),sensor,level,distance,depth,s.blocked(),s.lastStop,bootId.c_str(),unsigned(s.revision),remote?"true":"false");
  String result(json);
  result.remove(result.length()-1);
  result+=",\"timer\":";
  result+=timerJson(mt,statusNow,epoch,ENABLE_SCHEDULED_MOTOR_ON);
  result+=",\"weekly\":";result+=weeklyJson(mw,epoch);
#if ENABLE_GEYSER_CONTROL
  char gj[450];
  const uint32_t gs=g.desiredOn?(statusNow-g.started)/1000:0;
  snprintf(gj,sizeof(gj),R"(,"geyser":{"configured":true,"relay":%s,"pending":%s,"seconds":%u,"limit":%u,"block":"%s","lastStop":"%s","token":"%s-g-%u","remote":%s}})",
    g.known?(g.actualOn?"true":"false"):"null",g.pending()?"true":"false",
    unsigned(gs),unsigned(GEYSER_MAX_RUN_SECONDS),g.blocked(),g.lastStop,bootId.c_str(),unsigned(g.revision),
    (remoteGeyser && gAvailable)?"true":"false");
  String gJson(gj);
  gJson.remove(gJson.length()-2);
  result+=gJson;
  result+=",\"timer\":";
  result+=timerJson(gt,statusNow,epoch,ENABLE_SCHEDULED_GEYSER_ON);
  result+=",\"weekly\":";result+=weeklyJson(gw,epoch);
  result+="}}";
#else
  result+=R"(,"geyser":{"configured":false}})";
#endif
  return result;
}
void sendStatus(int code) {
  responseHeaders();
  server.send(code,"application/json",makeStatus(false,false));
}
void command(bool start, bool forGeyser) {
  if (server.header("X-Tank-Control")!="manual") {
    responseHeaders(); server.send(403,"text/plain","Missing control header"); return;
  }
  String token=server.header("X-Start-Token");
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  bool ok=true;
  if (forGeyser) {
#if ENABLE_GEYSER_CONTROL
    ok=geyserWorkerReady;
    if (ok) {
      if (start) {
        ok=token==bootId+"-g-"+String(geyserControl.revision) && geyserControl.start(millis(),geyserControl.revision);
        if(ok)geyserTimer.manualStart(geyserControl);
      } else geyserTimer.manualStop(geyserControl,millis(),"Manual stop");
    }
#else
    ok=false;
#endif
  } else {
    if (start) {
      ok=token==bootId+"-"+String(control.revision) && control.start(millis(),control.revision);
      if(ok)motorTimer.manualStart(control);
    } else motorTimer.manualStop(control,millis(),"Manual stop");
  }
  xSemaphoreGive(stateLock);
  sendStatus(ok?202:409);
}
void timerCommand(bool forGeyser) {
  if (server.header("X-Tank-Control")!="manual") {
    responseHeaders(); server.send(403,"text/plain","Missing control header"); return;
  }
  const String spec=server.arg("spec"),token=server.header("X-Start-Token");
  TimerCommand cmd; WeeklyCommand wc;
  const bool recurring=parseWeekly(spec.c_str(),wc);
  if(spec.length()>64 || (!recurring&&!parseTimer(spec.c_str(),cmd))){
    sendStatus(409);return;
  }
  bool ok=false;
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  const uint32_t now=millis(),epoch=timerEpoch();
  if(forGeyser){
#if ENABLE_GEYSER_CONTROL
    if(geyserWorkerReady && token==bootId+"-g-"+String(geyserControl.revision))
      ok=recurring?geyserWeekly.apply(geyserControl,wc,ENABLE_SCHEDULED_GEYSER_ON,[](const WeeklyData &d){return storeWeekly("geyser",d);}):geyserTimer.configure(geyserControl,cmd,now,epoch,ENABLE_SCHEDULED_GEYSER_ON);
#endif
  }else if(token==bootId+"-"+String(control.revision))
    ok=recurring?motorWeekly.apply(control,wc,ENABLE_SCHEDULED_MOTOR_ON,[](const WeeklyData &d){return storeWeekly("motor",d);}):motorTimer.configure(control,cmd,now,epoch,ENABLE_SCHEDULED_MOTOR_ON);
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
void handleRemoteLine(const String &response, bool forGeyser, String &ackId, String &ackResult) {
  if (response.length()==0 || response.length()>=180 || response=="NONE") return;
  char id[37]={},action[65]={},token[40]={},extra=0;
  unsigned long expiry=0;
  if (sscanf(response.c_str(),"%36s %64s %39s %lu %c",id,action,token,&expiry,&extra)!=4 ||
      strlen(id)!=36) return;
  const bool on=!strcmp(action,"on"),off=!strcmp(action,"off");
  TimerCommand timerCmd; WeeklyCommand wc;
  const bool recurring=parseWeekly(action,wc);
  if(!on && !off && !recurring && !parseTimer(action,timerCmd))return;
  bool accepted=false;
  xSemaphoreTake(stateLock,portMAX_DELAY);
  tickLocked();
  time_t now=time(nullptr);
  const bool valid=WiFi.status()==WL_CONNECTED && now>=1700000000 &&
    expiry>static_cast<unsigned long>(now) && expiry-static_cast<unsigned long>(now)<=20;
  if (valid && !forGeyser && ALLOW_REMOTE_MOTOR && String(token)==bootId+"-"+String(control.revision)) {
    if (off) {motorTimer.manualStop(control,millis(),"Remote stop"); accepted=true;}
    else if (!on) accepted=recurring?motorWeekly.apply(control,wc,ENABLE_SCHEDULED_MOTOR_ON,[](const WeeklyData &d){return storeWeekly("motor",d);}):motorTimer.configure(control,timerCmd,millis(),timerEpoch(),ENABLE_SCHEDULED_MOTOR_ON);
    else {
      float d,depth; int level; const char *sensor; uint32_t age;
      reading(d,depth,level,sensor,age);
      if (strcmp(sensor,"Live")==0 && age<13000 && level>=0 && level<100) {
        accepted=control.start(millis(),control.revision);
        if(accepted)motorTimer.manualStart(control);
      }
    }
  }
#if ENABLE_GEYSER_CONTROL
  if (valid && forGeyser && ALLOW_REMOTE_GEYSER && geyserWorkerReady &&
      String(token)==bootId+"-g-"+String(geyserControl.revision)) {
    if (off) {geyserTimer.manualStop(geyserControl,millis(),"Remote stop"); accepted=true;}
    else if (!on) accepted=recurring?geyserWeekly.apply(geyserControl,wc,ENABLE_SCHEDULED_GEYSER_ON,[](const WeeklyData &d){return storeWeekly("geyser",d);}):geyserTimer.configure(geyserControl,timerCmd,millis(),timerEpoch(),ENABLE_SCHEDULED_GEYSER_ON);
    else {
      accepted=geyserControl.start(millis(),geyserControl.revision);
      if(accepted)geyserTimer.manualStart(geyserControl);
    }
  }
#endif
  xSemaphoreGive(stateLock);
  ackId=id; ackResult=accepted?"accepted":"rejected";
  Serial.printf("Remote %s %s: %s\n",forGeyser?"Geyser":"Motor",action,ackResult.c_str());
}
void tankCloudTask(void *) {
  String ackId,ackResult,gAckId,gAckResult;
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
        if (gAckId.length()) {
          http.addHeader("X-Geyser-Ack",gAckId);
          http.addHeader("X-Geyser-Result",gAckResult);
        }
        const bool gRemote=
#if ENABLE_GEYSER_CONTROL
          ALLOW_REMOTE_GEYSER;
#else
          false;
#endif
        int code=http.POST(makeStatus(ALLOW_REMOTE_MOTOR,gRemote));
        if (code==200) {
          String response=http.getString();
          ackId=""; ackResult=""; gAckId=""; gAckResult="";
          if (response.length()<360) {
            int split=response.indexOf('\n');
            if (split<0) handleRemoteLine(response,false,ackId,ackResult);
            else {
              handleRemoteLine(response.substring(0,split),false,ackId,ackResult);
              handleRemoteLine(response.substring(split+1),true,gAckId,gAckResult);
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
    motorTimer.clear(control,"Timer cancelled for OTA");
    control.beginOtaUpdate(millis());
#if ENABLE_GEYSER_CONTROL
    geyserTimer.clear(geyserControl,"Timer cancelled for OTA");
    geyserControl.beginOtaUpdate(millis());
#endif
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
#if ENABLE_GEYSER_CONTROL
    geyserControl.finishOtaUpdate(millis());
#endif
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
  bool safe=control.beginOtaPoll();
#if ENABLE_GEYSER_CONTROL
  const bool gSafe=geyserControl.beginOtaPoll();
  safe=safe && gSafe;
  if (!safe) {control.endOtaPoll(); geyserControl.endOtaPoll();}
#endif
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
#if ENABLE_GEYSER_CONTROL
  geyserControl.finishOtaUpdate(millis());
  geyserControl.endOtaPoll();
#endif
  xSemaphoreGive(stateLock);
}
#endif

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN,OUTPUT); digitalWrite(TRIG_PIN,LOW);
  pinMode(ECHO_PIN,INPUT_PULLDOWN);
  Serial.println("Sensor filter: 9 shots, 150 ms, 6 agree within 2.5 cm");
  stateLock=xSemaphoreCreateMutex();
  if (!stateLock) {Serial.println("Cannot allocate state mutex"); for (;;) delay(1000);}
  bootId=String(esp_random(),HEX)+"-"+String(esp_random(),HEX);
  weeklyPrefsReady=weeklyPrefs.begin("tankweekly",false);
  loadWeekly(motorWeekly,"motor");
#if ENABLE_GEYSER_CONTROL
  loadWeekly(geyserWeekly,"geyser");
#endif
  nin.setTimeout(2000);
  setupWiFi();
#if ENABLE_TANK_OTA
  configureOTA();
#endif
  if (xTaskCreate(tuyaTask,"tuya",8192,nullptr,2,nullptr)!=pdPASS) {
    Serial.println("Could not start Tuya worker; no control available");
    for (;;) delay(1000);
  }
#if ENABLE_GEYSER_CONTROL
  geyserDevice.setTimeout(2000);
  // Reject a copied local key as well as a duplicate address.
  if (strcmp(TUYA_LOCAL_KEY,GEYSER_LOCAL_KEY)!=0) {
    xSemaphoreTake(stateLock,portMAX_DELAY);
    geyserWorkerReady=xTaskCreate(geyserTask,"geyser",8192,nullptr,2,nullptr)==pdPASS;
    xSemaphoreGive(stateLock);
  }
  if (!geyserWorkerReady) Serial.println("Geyser task unavailable; check independent configuration");
#endif
#if ENABLE_TANK_CLOUD
  if (xTaskCreate(tankCloudTask,"tankCloud",12288,nullptr,1,nullptr)!=pdPASS)
    Serial.println("Cloud task unavailable; local control remains available");
#endif
  const char *headers[]={"X-Tank-Control","X-Start-Token"};
  server.collectHeaders(headers,2);
  server.on("/",HTTP_GET,[](){responseHeaders();server.send_P(200,"text/html; charset=utf-8",PAGE);});
  server.on("/reading",HTTP_GET,serveReading);
  server.on("/api/status",HTTP_GET,[](){sendStatus(200);});
  server.on("/api/motor/on",HTTP_POST,[](){command(true,false);});
  server.on("/api/motor/off",HTTP_POST,[](){command(false,false);});
  server.on("/api/geyser/on",HTTP_POST,[](){command(true,true);});
  server.on("/api/geyser/off",HTTP_POST,[](){command(false,true);});
  server.on("/api/motor/timer",HTTP_POST,[](){timerCommand(false);});
  server.on("/api/geyser/timer",HTTP_POST,[](){timerCommand(true);});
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



