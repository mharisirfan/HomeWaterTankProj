#include <cassert>
#include <iostream>
#include "../Timer.h"
static Control ready(uint32_t now=1) {
  Control c(6000000);c.tick(now,true);assert(c.take(now)==Action::Stop);c.complete(now,true,true,false);return c;
}
int main(){
  TimerCommand cmd;
  assert(parseTimer("timer:off:delay:60:0",cmd));
  assert(!parseTimer("timer:off:delay:60:1",cmd));
  assert(!parseTimer("timer:on:delay:60:0",cmd));
  assert(!parseTimer("timer:off:delay:-1:0",cmd));
  assert(!parseTimer("timer:off:delay:4294967296:0",cmd));
  assert(!parseTimer("timer:off:delay:1:0junk",cmd));
  assert(!parseTimer("timer:off:delay:01:0",cmd));
  Control m=ready(),g=ready();RelayTimer mt,gt;
  assert(parseTimer("timer:off:delay:10:0",cmd));
  assert(mt.configure(m,cmd,1,1800000000,false));
  assert(mt.remaining(1,1800000000)==10);
  assert(parseTimer("timer:off:delay:20:0",cmd));assert(gt.configure(g,cmd,1,1800000000,false));
  mt.tick(m,10001,1800000010,false,true);
  assert(m.stopRequired&&!mt.active());assert(gt.active()&&!g.stopRequired);
  gt.manualStop(g,10001,"Manual OFF");assert(!gt.active()&&g.stopRequired);
  // Rollover, wall-clock forward/backward and late clock ON.
  m=ready(0xfffffff0);assert(parseTimer("timer:off:delay:1:0",cmd));assert(mt.configure(m,cmd,0xfffffff0,0,false));
  mt.tick(m,0xfffffff0+1000U,0,false,true);assert(!mt.active()&&m.stopRequired);
  m=ready();assert(parseTimer("timer:off:at:1800000010:0",cmd));assert(mt.configure(m,cmd,1,1800000000,false));
  mt.tick(m,10001,1800000001,false,true);assert(m.stopRequired&&!mt.active());
  m=ready();assert(parseTimer("timer:on:delay:5:10",cmd));assert(!mt.configure(m,cmd,1,1800000000,false));
  assert(mt.configure(m,cmd,1,1800000000,true));mt.tick(m,5001,1800000005,true,true);
  assert(m.desiredOn&&mt.automatic&&mt.remaining(5001,1800000005)==10);
  assert(parseTimer("timer:off:delay:120:0",cmd));assert(!mt.configure(m,cmd,5001,1800000005,true));
  mt.tick(m,15001,1800000015,true,true);assert(m.stopRequired&&!mt.active());
  m=ready();assert(parseTimer("timer:on:delay:5:10",cmd));assert(mt.configure(m,cmd,1,1800000000,true));
  mt.tick(m,12001,1800000012,true,true);assert(!m.desiredOn&&!mt.active());
  m=ready();assert(mt.configure(m,cmd,1,1800000000,true));m.tick(2,false);mt.tick(m,2,1800000000,true,true);assert(!mt.active());
  m=ready();assert(mt.configure(m,cmd,1,1800000000,true));mt.tick(m,5001,1800000005,true,false);assert(!m.desiredOn&&!mt.active());
  m=ready();assert(parseTimer("timer:on:at:1800000010:10",cmd));assert(mt.configure(m,cmd,1,1800000000,true));mt.tick(m,1001,1800000010,true,true);assert(!m.desiredOn&&!mt.active());
  m=ready();assert(parseTimer("timer:on:delay:5:10",cmd));assert(mt.configure(m,cmd,1,1800000000,true));mt.tick(m,5001,1800000005,true,true);
  assert(parseTimer("cancel",cmd));assert(mt.configure(m,cmd,6001,1800000006,true));assert(m.stopRequired&&!m.desiredOn&&!mt.active());
  // The configured run limit is per relay, including a seven-hour Geyser.
  Control longG(25200000UL);longG.tick(1,true);
  assert(longG.take(1)==Action::Stop);longG.complete(1,true,true,false);
  m=ready();RelayTimer longTimer;
  assert(parseTimer("timer:on:delay:60:25200",cmd));
  assert(!mt.configure(m,cmd,1,1800000000,true));
  assert(longTimer.configure(longG,cmd,1,1800000000,true));
  assert(parseTimer("timer:on:delay:60:25201",cmd));
  assert(!longTimer.configure(longG,cmd,1,1800000000,true));
  assert(longTimer.runSeconds==25200);
  std::cout<<"Independent timer, seven-hour bound, expiry, rollover, interlock and cancellation tests passed\n";
}
