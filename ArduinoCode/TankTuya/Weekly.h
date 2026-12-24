#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "Timer.h"

// PKT wall-clock rules. The only state that persists is configuration and the
// last considered local date; no active ON request survives a reboot.
constexpr unsigned WEEKLY_SLOTS=10;
constexpr uint32_t PKT_OFFSET=5*3600, WEEKLY_MAX_RUN=25200;
constexpr uint32_t WEEKLY_MAGIC=0x574b4c31;
enum class WeeklyOp { Set, Enable, Delete };
struct WeeklyCommand {
  WeeklyOp op=WeeklyOp::Set;
  uint8_t slot=0, days=0;
  uint16_t minute=0;
  uint32_t run=0;
  bool enabled=false,on=false;
};
// weekly:set:<slot>:<days bitmask>:<minute of day>:<run seconds>:<on|off>
// weekly:enable:<slot>:<0|1>  or weekly:delete:<slot>
inline bool parseWeekly(const char *s,WeeklyCommand &c) {
  c=WeeklyCommand{};
  unsigned slot=0,days=0,minute=0,run=0,enabled=0; char a[4]={},tail=0,canon[65];
  if(sscanf(s,"weekly:set:%u:%u:%u:%u:%3s%c",&slot,&days,&minute,&run,a,&tail)==5){
    snprintf(canon,sizeof(canon),"weekly:set:%u:%u:%u:%u:%s",slot,days,minute,run,a);
    if(strcmp(canon,s)||slot>=WEEKLY_SLOTS||days<1||days>127||minute>1439||run>WEEKLY_MAX_RUN||
       (strcmp(a,"on")&&strcmp(a,"off"))||(!strcmp(a,"on")?run==0:run!=0))return false;
    c.slot=slot;c.days=days;c.minute=minute;c.run=run;c.enabled=true;c.on=!strcmp(a,"on");return true;
  }
  if(sscanf(s,"weekly:enable:%u:%u%c",&slot,&enabled,&tail)==2){
    snprintf(canon,sizeof(canon),"weekly:enable:%u:%u",slot,enabled);
    if(strcmp(canon,s)||slot>=WEEKLY_SLOTS||enabled>1)return false;
    c.op=WeeklyOp::Enable;c.slot=slot;c.enabled=enabled;return true;
  }
  if(sscanf(s,"weekly:delete:%u%c",&slot,&tail)==1){
    snprintf(canon,sizeof(canon),"weekly:delete:%u",slot);
    if(strcmp(canon,s)||slot>=WEEKLY_SLOTS)return false;
    c.op=WeeklyOp::Delete;c.slot=slot;return true;
  }
  return false;
}
struct WeeklyEntry {
  uint32_t lastDay=0,run=0;
  uint16_t minute=0;
  uint8_t days=0,flags=0;
  bool enabled() const {return flags&1;}
  bool on() const {return flags&2;}
  bool used() const {return days!=0;}
};
struct WeeklyData {
  uint32_t magic=WEEKLY_MAGIC;
  WeeklyEntry entries[WEEKLY_SLOTS]={};
  bool valid() const {
    if(magic!=WEEKLY_MAGIC)return false;
    for(const auto &e:entries){
      if(e.lastDay>50000||e.flags>3||e.days>127||e.minute>1439||e.run>WEEKLY_MAX_RUN)return false;
      if(e.used()?(e.on()?e.run==0:e.run!=0):(e.flags||e.minute||e.run))return false;
    }
    return true;
  }
};
static_assert(sizeof(WeeklyEntry)==12 && sizeof(WeeklyData)==124,"Weekly NVS format");
inline uint32_t pktDay(uint32_t epoch){return uint32_t((uint64_t(epoch)+PKT_OFFSET)/86400);}
inline uint8_t weekdayBit(uint32_t day){return uint8_t(1U<<((day+3)%7));} // Monday bit 0
inline uint32_t weeklyNext(const WeeklyEntry &e,uint32_t epoch){
  if(!e.used()||!e.enabled()||epoch<TIMER_VALID_CLOCK)return 0;
  const uint32_t day=pktDay(epoch);
  for(unsigned i=0;i<8;++i){
    const uint32_t dt=day+i;
    const uint64_t due=uint64_t(dt)*86400+uint32_t(e.minute)*60-PKT_OFFSET;
    if(dt>e.lastDay&&(e.days&weekdayBit(dt))&&due>epoch&&due<=UINT32_MAX)return uint32_t(due);
  }return 0;
}
struct WeeklyBook {
  WeeklyData data;
  bool loaded=false,writable=false;
  uint32_t previousEpoch=0,previousMs=0;
  const char *last="No recurring schedule";
  void restore(const WeeklyData &saved,bool ok){
    loaded=writable=ok&&saved.valid();
    data=loaded?saved:WeeklyData{};
    previousEpoch=previousMs=0;
    last=loaded?"Recurring schedules ready":"Recurring storage unavailable";
  }
  template<class Save>
  bool apply(Control &c,const WeeklyCommand &cmd,bool allowOn,Save save){
    if(!loaded||!writable||c.otaActive||cmd.slot>=WEEKLY_SLOTS)return false;
    WeeklyData next=data;auto &e=next.entries[cmd.slot];
    if(cmd.op==WeeklyOp::Delete){
      if(!e.used())return false;
      const auto prior=e.lastDay;e=WeeklyEntry{};e.lastDay=prior;
    }else if(cmd.op==WeeklyOp::Enable){
      if(!e.used())return false;
      if(cmd.enabled&&e.on()&&(!allowOn||e.run>c.limitMs/1000))return false;
      e.flags=(e.flags&2)|(cmd.enabled?1:0);
    }else{
      if(cmd.days<1||cmd.days>127||cmd.minute>1439||
         (cmd.on?(!allowOn||cmd.run==0||cmd.run>c.limitMs/1000):cmd.run!=0))return false;
      e.days=cmd.days;e.minute=cmd.minute;e.run=cmd.run;e.flags=1|(cmd.on?2:0);
    }
    if(!next.valid()||!save(next)){writable=false;last="Recurring save failed";++c.revision;return false;}
    data=next;last="Recurring schedule updated";++c.revision;return true;
  }
  template<class Save>
  void tick(Control &c,RelayTimer &timer,uint32_t now,uint32_t epoch,bool allowOn,bool startCondition,Save save){
    if(!loaded||epoch<TIMER_VALID_CLOCK){previousEpoch=0;return;}
    if(epoch==previousEpoch)return;
    const uint32_t prior=previousEpoch,elapsed=now-previousMs;
    previousEpoch=epoch;previousMs=now;
    // A valid continuously advancing clock is required. Never catch up starts
    // after reboot or a jump. Evaluate only a fresh crossing of a deadline.
    if(!prior||epoch<=prior||epoch-prior>5||elapsed>6000)return;
    const int32_t skew=int32_t((epoch-prior)*1000)-int32_t(elapsed);
    if(skew>2500||skew< -2500)return;
    const uint32_t day=pktDay(epoch);bool due=false,stop=false;uint32_t run=0;
    for(auto &e:data.entries){
      if(!e.used()||!e.enabled()||e.lastDay>=day||!(e.days&weekdayBit(day)))continue;
      const uint64_t deadline=uint64_t(day)*86400+uint32_t(e.minute)*60-PKT_OFFSET;
      if(deadline<=prior||deadline>epoch||epoch-deadline>5)continue;
      due=true;e.lastDay=day;
      if(!e.on())stop=true;else if(!run||e.run<run)run=e.run;
    }
    if(!due)return;
    // Mark due rules persistently before a possible start. Flash errors never
    // authorize a start, but still allow an OFF request from a loaded schedule.
    if(writable&&!save(data))writable=false;
    ++c.revision;
    if(stop){timer.manualStop(c,now,"Recurring OFF");last="Recurring OFF requested";return;}
    last="Recurring ON skipped";
    if(!run||!writable||!allowOn||!startCondition||run>c.limitMs/1000||timer.active()||
       !c.start(now,c.revision))return;
    timer.action=TimerAction::Off;timer.mode=TimerMode::Delay;timer.dueMs=now+run*1000UL;
    timer.dueEpoch=timer.runSeconds=0;timer.automatic=true;
    timer.last="Recurring ON requested; automatic OFF armed";
    last="Recurring ON requested";
  }
};
