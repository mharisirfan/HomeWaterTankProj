#include "../Control.h"
#include <cassert>
#include <cstdio>
int main() {
  Control c(60000);
  c.tick(0,true);
  assert(!c.start(0,c.revision));
  assert(c.take(0)==Action::Stop);
  c.complete(10,true,true,false);
  assert(c.known && !c.actualOn && !c.pending());
  assert(c.nextAt==1010); // Healthy relay polling remains independent of sensor sampling.
  auto token=c.revision;
  assert(c.start(11,token));
  assert(!c.start(11,token));
  assert(c.take(11)==Action::Start);
  c.complete(12,true,true,true);
  assert(c.known && c.actualOn && !c.pending());
  c.tick(60011,true);
  assert(c.pending() && !c.desiredOn);
  assert(c.take(60011)==Action::Stop);
  c.complete(60012,false,false,false);
  assert(!c.known && c.pending());
  assert(c.take(60013)==Action::None);
  assert(c.take(62012)==Action::Stop);
  c.complete(62013,true,true,false);
  assert(c.known && !c.actualOn && !c.pending());
  assert(c.start(62014,c.revision));
  assert(c.take(62014)==Action::Start);
  c.stop(62015,"Manual stop");
  c.complete(62016,true,true,true);
  assert(c.pending() && c.take(62016)==Action::Stop);
  c.complete(62017,true,true,false);
  assert(c.start(62018,c.revision));
  assert(c.take(62018)==Action::Start);
  c.tick(62019,false);
  c.tick(62020,true);
  c.complete(62021,true,true,true);
  assert(!c.known && !c.desiredOn && c.stopRequired);
  assert(c.take(62021)==Action::Stop);
  c.complete(62022,true,true,false);
  assert(c.take(64022)==Action::Read);
  c.complete(64023,true,true,true);
  assert(c.pending() && !c.desiredOn);
  assert(c.take(64023)==Action::Stop);
  c.complete(64024,true,true,false);
  assert(c.start(64025,c.revision));
  assert(c.take(64025)==Action::Start);
  c.complete(64026,false,true,true);
  assert(c.pending() && !c.desiredOn);
  assert(c.take(64026)==Action::Stop);
  c.complete(64027,true,true,false);
  assert(c.start(64028,c.revision));
  assert(c.take(64028)==Action::Start);
  c.complete(64029,true,true,true);
  assert(c.take(66029)==Action::Read);
  c.complete(66030,true,true,false);
  assert(!c.desiredOn && c.stopRequired);
  assert(c.take(66030)==Action::Stop);
  c.complete(66031,true,true,false);
  // Start queued while a normal read is in flight.
  assert(c.take(68031)==Action::Read);
  assert(c.start(68032,c.revision));
  c.complete(68033,true,true,false);
  assert(c.take(68033)==Action::Start);
  c.complete(68034,true,true,true);
  c.tick(74200,true);
  assert(!c.known && c.stopRequired);
  // OTA never opens with an unknown/pending/on relay. It excludes starts
  // during the synchronous ArduinoOTA handle, including cloud requests.
  Control o(60000);
  assert(!o.beginOtaPoll());
  o.tick(0,true);
  assert(!o.beginOtaPoll());
  assert(o.take(0)==Action::Stop);
  o.complete(1,true,true,false);
  assert(o.beginOtaPoll());
  assert(!o.start(2,o.revision));
  o.endOtaPoll();
  assert(o.start(3,o.revision));
  assert(!o.beginOtaPoll());
  assert(o.take(3)==Action::Start);
  o.complete(4,true,true,true);
  assert(!o.beginOtaPoll());
  o.stop(5,"Manual stop");
  assert(!o.beginOtaPoll());
  assert(o.take(5)==Action::Stop);
  o.complete(6,true,true,false);
  assert(o.beginOtaPoll());
  auto preUpdate=o.revision;
  o.beginOtaUpdate(7);
  assert(o.otaActive && o.stopRequired && o.revision!=preUpdate);
  assert(!o.start(8,o.revision));
  assert(o.take(8)==Action::Stop);
  o.complete(9,true,true,false);
  assert(!o.start(10,o.revision));
  o.finishOtaUpdate(11);
  o.endOtaPoll();
  assert(!o.otaActive && o.stopRequired && !o.beginOtaPoll());
  assert(o.take(11)==Action::Stop);
  o.complete(12,true,true,false);
  assert(o.beginOtaPoll());
  o.endOtaPoll();
  o.tick(6013,true);
  assert(!o.beginOtaPoll());
  // Independent relay state and timers: Geyser expiration or network loss does not alter Motor.
  Control motor(6000000),geyser(60000);
  motor.tick(0,true);geyser.tick(0,true);
  assert(motor.take(0)==Action::Stop && geyser.take(0)==Action::Stop);
  motor.complete(1,true,true,false);geyser.complete(1,true,true,false);
  assert(geyser.start(2,geyser.revision));assert(geyser.take(2)==Action::Start);geyser.complete(3,true,true,true);
  assert(!motor.actualOn && motor.known && !motor.pending());
  assert(motor.beginOtaPoll());assert(!geyser.beginOtaPoll());motor.endOtaPoll();geyser.endOtaPoll();
  geyser.tick(4,false);assert(motor.known && !motor.actualOn && !motor.pending());
  // Seven-hour Geyser run with healthy verification up to the configured deadline.
  const uint32_t sevenHours=25200UL*1000UL, begin=10;
  Control longGeyser(sevenHours);
  longGeyser.tick(0,true);
  assert(longGeyser.take(0)==Action::Stop);
  longGeyser.complete(1,true,true,false);
  assert(longGeyser.start(begin,longGeyser.revision));
  assert(longGeyser.take(begin)==Action::Start);
  longGeyser.complete(begin,true,true,true);
  for(uint32_t t=begin+1000;t<begin+sevenHours;t+=1000){
    longGeyser.tick(t,true);
    assert(longGeyser.take(t)==Action::Read);
    longGeyser.complete(t,true,true,true);
    assert(longGeyser.desiredOn&&!longGeyser.stopRequired);
  }
  longGeyser.tick(begin+sevenHours,true);
  assert(!longGeyser.desiredOn&&longGeyser.take(begin+sevenHours)==Action::Stop);
  puts("Tuya control, seven-hour limit and OTA interlock tests passed");
}

