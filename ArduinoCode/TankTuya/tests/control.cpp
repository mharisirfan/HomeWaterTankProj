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
  puts("Tuya control state tests passed");
}
