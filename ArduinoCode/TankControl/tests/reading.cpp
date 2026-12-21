#include "../Reading.h"
#include <cassert>
#include <cstdio>
int main() {
  Reading r;
  assert(r.parse(R"({"state":"Live","distance":42.3,"depth":20.7,"level":55})"));
  assert(r.distanceMm==423 && r.depthMm==207 && r.level==55);
  assert(!r.parse(R"({"state":"Sensor error"})") && r.level==-1);
  assert(!r.parse(R"({"state":"Waiting"})"));
  assert(!r.parse(R"({"state":"Live","level":40,"distance":60})"));
  assert(!r.parse(R"({"state":"Live","distance":24,"depth":21,"level":60})"));
  assert(!r.parse(R"({"state":"Live","distance":25,"depth":21,"level":101})"));
  assert(!r.parse("not a reading"));
  assert(r.parse(R"({"state":"Live","distance":150.0,"depth":0.0,"level":0})"));
  assert(r.parse(R"({"state":"Live","level":50,"distance":90,"depth":60,"ageMs":9999})") && r.ageMs==9999);
  assert(!r.parse(R"({"state":"Live","level":50,"distance":90,"depth":60,"ageMs":10000})"));
  puts("TankLocal format checks passed");
}
