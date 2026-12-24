#include "../Weekly.h"
#include <assert.h>
#include <stdio.h>
int main(){
  WeeklyCommand cmd;
  assert(parseWeekly("weekly:set:0:31:360:1800:on",cmd));
  assert(!parseWeekly("weekly:set:10:31:360:1800:on",cmd));
  assert(!parseWeekly("weekly:set:0:0:360:1800:on",cmd));
  assert(!parseWeekly("weekly:set:0:128:360:1800:on",cmd));
  assert(!parseWeekly("weekly:set:0:31:1440:1800:on",cmd));
  assert(!parseWeekly("weekly:set:0:31:360:0:on",cmd));
  assert(!parseWeekly("weekly:set:0:31:360:1:off",cmd));
  assert(!parseWeekly("weekly:set:0:31:0360:1800:on",cmd));
  assert(!parseWeekly("weekly:delete:0 ",cmd));
  assert(parseWeekly("weekly:enable:9:0",cmd));
  assert(parseWeekly("weekly:delete:9",cmd));
  // 2026-12-28 Monday, 06:00 Pakistan time.
  constexpr uint32_t epoch=1798419600;
  const uint32_t day=pktDay(epoch);
  assert(weekdayBit(day)==1);
  assert(epoch+PKT_OFFSET==day*86400+360*60);
  Control c(6000000);RelayTimer t;WeeklyBook book;WeeklyData saved;
  const auto save=[&](const WeeklyData &d){saved=d;return true;};
  const auto ready=[&](){c.ready=c.known=true;c.actualOn=c.desiredOn=c.stopRequired=false;c.inFlight=Action::None;};
  ready();book.restore(saved,true);
  assert(parseWeekly("weekly:set:0:31:360:1800:on",cmd));
  assert(!book.apply(c,cmd,false,save));
  assert(book.apply(c,cmd,true,save));
  assert(weeklyNext(book.data.entries[0],epoch-1)==epoch);
  book.tick(c,t,1000,epoch-1,true,true,save);
  book.tick(c,t,2000,epoch,true,true,save);
  assert(c.desiredOn&&t.automatic&&t.action==TimerAction::Off&&t.remaining(2000,epoch)==1800);
  assert(saved.entries[0].lastDay==day);
  t.tick(c,1802000,epoch+1800,true,true);assert(!c.desiredOn&&c.stopRequired);
  // Reboot and replay of same day are ignored.
  ready();book.restore(saved,true);
  book.tick(c,t,1000,epoch-1,true,true,save);book.tick(c,t,2000,epoch,true,true,save);
  assert(!c.desiredOn);
  assert(weeklyNext(book.data.entries[0],epoch)==epoch+86400);
  // Large time jump / boot at due time never catches up ON.
  book.tick(c,t,3000,epoch+86400,true,true,save);assert(!c.desiredOn);
  book.restore(saved,true);book.tick(c,t,1000,epoch+86400,true,true,save);assert(!c.desiredOn);
  // Fresh date, stale sensor, no start.
  book.tick(c,t,2000,epoch+2*86400-1,true,false,save);book.tick(c,t,3000,epoch+2*86400,true,false,save);
  assert(!c.desiredOn);
  // OFF takes precedence over ON at the same deadline.
  assert(parseWeekly("weekly:set:1:31:360:0:off",cmd));assert(book.apply(c,cmd,true,save));
  book.tick(c,t,4000,epoch+3*86400-1,true,true,save);book.tick(c,t,5000,epoch+3*86400,true,true,save);
  assert(!c.desiredOn&&c.stopRequired);
  assert(parseWeekly("weekly:enable:1:0",cmd));assert(book.apply(c,cmd,true,save));
  assert(!book.data.entries[1].enabled());
  assert(parseWeekly("weekly:delete:1",cmd));assert(book.apply(c,cmd,true,save));
  assert(!book.data.entries[1].used());assert(book.data.entries[1].lastDay==day+3);
  ready();book.tick(c,t,6000,epoch+4*86400-1,true,true,save);
  book.tick(c,t,7000,epoch+4*86400,true,true,[](const WeeklyData&){return false;});
  assert(!c.desiredOn&&!book.writable);
  assert(!book.apply(c,cmd,true,save));
  // Timer already active => recurring ON must not replace it.
  WeeklyBook independent;RelayTimer existing;Control g(25200000);g.ready=g.known=true;g.stopRequired=false;
  independent.restore(WeeklyData{},true);
  assert(parseWeekly("weekly:set:0:127:360:25200:on",cmd));
  assert(!independent.apply(c,cmd,true,save));assert(independent.apply(g,cmd,true,save));
  TimerCommand off;assert(parseTimer("timer:off:delay:600:0",off));assert(existing.configure(g,off,1000,epoch-1,true));
  independent.tick(g,existing,1000,epoch-1,true,true,save);independent.tick(g,existing,2000,epoch,true,true,save);
  assert(!g.desiredOn&&existing.action==TimerAction::Off&&!existing.automatic);
  puts("Weekly recurrence, persistence, weekday/clock, OFF precedence, and safety checks passed.");
}
