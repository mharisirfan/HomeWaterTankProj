#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "Control.h"

// Single one-shot timer per relay, all calls serialized by stateLock.
// Countdown uses wrap-safe monotonic time. Absolute times also use an expected
// monotonic deadline so a backward wall-clock adjustment cannot extend an OFF.
enum class TimerAction { None, On, Off };
enum class TimerMode { None, Delay, At };
constexpr uint32_t TIMER_MAX_DELAY=86400, TIMER_MAX_AT=7*86400;
constexpr uint32_t TIMER_VALID_CLOCK=1700000000;
struct TimerCommand {
  bool cancel=false;
  TimerAction action=TimerAction::None;
  TimerMode mode=TimerMode::None;
  uint32_t value=0, run=0;
};
// Strict wire format: cancel OR timer:on|off:delay|at:value:run.
// Canonicalize by comparing the reconstructed string (reject signs, spaces,
// trailing bytes, overflow or alternate representations).
inline bool parseTimer(const char *str, TimerCommand &c) {
  c=TimerCommand{};
  if (!strcmp(str,"cancel")) {c.cancel=true; return true;}
  char a[4]={},m[6]={},tail;
  unsigned long long v=0,r=0;
  if (sscanf(str,"timer:%3[^:]:%5[^:]:%llu:%llu%c",a,m,&v,&r,&tail)!=4 ||
      v>UINT32_MAX || r>UINT32_MAX) return false;
  char canon[65];
  snprintf(canon,sizeof(canon),"timer:%s:%s:%llu:%llu",a,m,v,r);
  if (strcmp(canon,str)) return false;
  c.action=!strcmp(a,"on")?TimerAction::On:!strcmp(a,"off")?TimerAction::Off:TimerAction::None;
  c.mode=!strcmp(m,"delay")?TimerMode::Delay:!strcmp(m,"at")?TimerMode::At:TimerMode::None;
  c.value=uint32_t(v);c.run=uint32_t(r);
  return c.action!=TimerAction::None && c.mode!=TimerMode::None &&
    c.value>0 && (c.action==TimerAction::On ? c.run>0 : c.run==0);
}
struct RelayTimer {
  TimerAction action=TimerAction::None;
  TimerMode mode=TimerMode::None;
  uint32_t dueMs=0,dueEpoch=0,runSeconds=0;
  bool automatic=false;
  const char *last="No timer";
  bool active() const {return action!=TimerAction::None;}
  const char *actionName() const {return action==TimerAction::On?"on":action==TimerAction::Off?"off":"none";}
  const char *modeName() const {return mode==TimerMode::Delay?"delay":mode==TimerMode::At?"at":"none";}
  uint32_t remaining(uint32_t now,uint32_t epoch) const {
    if (!active())return 0;
    int32_t ms=int32_t(dueMs-now);
    uint32_t mono=ms<=0?0:(uint32_t(ms)+999)/1000;
    if (mode==TimerMode::At && epoch>=TIMER_VALID_CLOCK) {
      uint32_t wall=epoch>=dueEpoch?0:dueEpoch-epoch;
      return wall<mono?wall:mono;
    }
    return mono;
  }
  void clear(Control &c,const char *why) {
    if (!active())return;
    action=TimerAction::None; mode=TimerMode::None; dueMs=dueEpoch=runSeconds=0;
    automatic=false;last=why;++c.revision;
  }
  void manualStop(Control &c,uint32_t now,const char *why) {
    clear(c,"Cancelled by manual OFF");c.stop(now,why);
  }
  void manualStart(Control &c) {
    if (action==TimerAction::On)clear(c,"Cancelled by manual ON");
  }
  bool configure(Control &c,const TimerCommand &cmd,uint32_t now,uint32_t epoch,bool allowOn) {
    if (cmd.cancel) {
      if (automatic) {manualStop(c,now,"Automatic OFF timer cancelled; stopping");return true;}
      clear(c,"Timer cancelled");return true;
    }
    // An automatic OFF deadline cannot be replaced to extend a scheduled run.
    if (automatic || c.otaActive || !c.ready) return false;
    if (cmd.action==TimerAction::On &&
       (!allowOn || !c.known || *c.blocked() || cmd.run<1 || cmd.run>c.limitMs/1000))return false;
    if (cmd.action==TimerAction::Off && cmd.run!=0)return false;
    uint32_t delay=cmd.value;
    if(cmd.mode==TimerMode::At){
      if(epoch<TIMER_VALID_CLOCK || cmd.value<=epoch || cmd.value-epoch>TIMER_MAX_AT)return false;
      delay=cmd.value-epoch;
    }else if(cmd.mode!=TimerMode::Delay || delay<1 || delay>TIMER_MAX_DELAY)return false;
    if (cmd.action!=TimerAction::On && cmd.action!=TimerAction::Off)return false;
    action=cmd.action;mode=cmd.mode;dueMs=now+delay*1000UL;
    dueEpoch=cmd.mode==TimerMode::At?cmd.value:0;
    runSeconds=cmd.run;automatic=false;last="Timer scheduled";++c.revision;return true;
  }
  void tick(Control &c,uint32_t now,uint32_t epoch,bool allowOn,bool startCondition) {
    if(!active())return;
    if(action==TimerAction::On && (!allowOn || !c.ready || c.otaActive)){
      clear(c,"Scheduled ON cancelled; controller unavailable");return;
    }
    if(remaining(now,epoch)>0)return;
    if(action==TimerAction::Off){clear(c,"OFF timer elapsed");c.stop(now,"Timer OFF");return;}
    const uint32_t run=runSeconds;
    // Never start late, or from a large forward/backward clock correction.
    int32_t late=int32_t(now-dueMs);
    bool clockOk=mode!=TimerMode::At ||
      (epoch>=TIMER_VALID_CLOCK && epoch>=dueEpoch && epoch-dueEpoch<=5);
    // Wall clock is integer seconds; it can reach the target slightly before
    // the monotonic deadline. Wait that fractional second, not a large jump.
    if(mode==TimerMode::At && clockOk && late<0 && late>=-1000)return;
    clear(c,"Scheduled ON skipped");
    if(!startCondition || !clockOk || late<0 || late>5000 ||
       !c.start(now,c.revision))return;
    action=TimerAction::Off;mode=TimerMode::Delay;dueMs=now+run*1000UL;
    automatic=true;last="Scheduled ON requested; automatic OFF armed";runSeconds=0;
  }
};
