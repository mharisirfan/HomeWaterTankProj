#include "../Manual.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  Manual expired(60000,95);
  expired.tick(0,true,false);
  expired.reading(0,50,900,600);
  assert(!expired.on(5001,expired.revision));
  Manual m(60000,95);
  assert(!m.running && !m.on(0,m.revision));
  m.tick(0,true,false);
  assert(!m.on(0,m.revision));
  m.reading(1,25,1200,300);
  auto token=m.revision;
  assert(!m.running && m.on(2,token));
  assert(!m.on(3,token) && m.started==2);
  m.off("Manual stop");
  assert(!m.running && !m.on(4,token));
  token=m.revision;
  m.off("Manual stop");
  assert(!m.on(5,token)); // delayed ON after OFF
  assert(m.on(6,m.revision));
  m.tick(15000,true,false);
  assert(m.running);
  m.tick(15001,true,false);
  assert(!m.running && !m.valid);
  m.reading(16000,20,1260,240);
  assert(!m.running && m.on(16001,m.revision));
  m.reading(16002,95,360,1140);
  assert(!m.running && !m.on(16003,m.revision));
  m.reading(17000,30,1140,360);
  assert(!m.running && m.on(17001,m.revision));
  m.reading(18000,-1,0,0);
  assert(!m.valid && !m.running);
  m.reading(20000,20,1260,240);
  assert(m.on(20000,m.revision));
  m.tick(20001,false,false);
  assert(!m.running && !m.valid);
  m.tick(20002,true,false);
  assert(!m.on(20002,m.revision));
  m.reading(21000,20,1260,240);
  assert(m.on(21000,m.revision));
  m.tick(21100,true,true);
  assert(!m.running && !m.on(21101,m.revision));
  m.tick(21200,true,false);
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
  Manual cached(60000,95);
  cached.tick(0,true,false);
  cached.reading(100,50,900,600,100);
  assert(cached.on(200,cached.revision));
  cached.reading(9800,50,900,600,9800);
  assert(cached.startBlock(9800));
  cached.tick(14999,true,false);
  assert(cached.running);
  cached.tick(15000,true,false);
  assert(!cached.running && !cached.valid);
  puts("Manual interlocks passed");
}
