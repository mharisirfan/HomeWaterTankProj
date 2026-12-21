#include "../Manual.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  Manual m(60000);
  assert(!m.running && !m.on(0,m.revision));
  m.tick(0,true,false);
  auto token=m.revision;
  assert(m.on(1,token)); // no sensor at boot
  assert(!m.on(2,token) && m.started==1);
  m.off("Manual stop");
  assert(!m.on(3,token));
  token=m.revision;
  m.off("Manual stop");
  assert(!m.on(5,token));
  m.reading(10,50,900,600);
  assert(m.on(6010,m.revision)); // older than five seconds
  m.tick(15010,true,false);
  assert(m.running && !m.valid);
  m.off("Manual stop");
  assert(m.on(15011,m.revision)); // offline
  m.reading(16000,100,300,1200);
  assert(m.running);
  m.off("Manual stop");
  assert(m.on(16001,m.revision)); // full
  m.reading(17000,-1,0,0);
  assert(!m.valid && m.running);
  m.off("Manual stop");
  assert(m.on(17001,m.revision)); // sensor error
  m.tick(77001,true,false);
  assert(!m.running && !strcmp(m.lastStop,"Time limit"));
  assert(m.on(77002,m.revision));
  m.tick(77003,false,false);
  assert(!m.running && !m.on(77004,m.revision));
  m.tick(77005,true,false);
  assert(!m.running && m.on(77006,m.revision));
  m.tick(77007,true,true);
  assert(!m.running && !m.on(77008,m.revision));
  m.tick(77009,true,false);
  assert(!m.running);
  // Max runtime with valid traffic, including across millis rollover.
  uint32_t t=UINT32_MAX-30000;
  m.reading(t,0,1500,0);
  assert(m.on(t,m.revision));
  for(uint32_t i=10000;i<60000;i+=10000) {
    m.reading(t+i,0,1500,0);
    assert(m.running && !m.on(t+i,m.revision));
  }
  m.tick(t+60000,true,false);
  assert(!m.running && !strcmp(m.lastStop,"Time limit"));
  m.reading(t+61000,0,1500,0);
  assert(!m.running);
  Manual cached(60000);
  cached.tick(0,true,false);
  cached.reading(100,50,900,600,100);
  assert(cached.on(200,cached.revision));
  cached.reading(9800,50,900,600,9800);
  assert(!cached.blocked());
  cached.tick(14999,true,false);
  assert(cached.running);
  cached.tick(15000,true,false);
  assert(cached.running && !cached.valid);
  puts("Manual interlocks passed");
}
