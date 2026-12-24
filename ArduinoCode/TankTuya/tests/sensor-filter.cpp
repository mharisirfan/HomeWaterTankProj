#include "../SensorFilter.h"
#include <cassert>
#include <cstdio>

static SensorFilter::Result batch(const float (&samples)[9]) {
  SensorFilter f;
  assert(!isfinite(f.result().distance));
  for (unsigned i=0; i<9; ++i) assert(f.add(samples[i])==(i==8));
  SensorFilter::Result r=f.result();
  f.reset();
  assert(f.attempts()==0 && !isfinite(f.result().distance));
  return r;
}
int main() {
  const auto good=batch({48.3f,47.4f,58.1f,56,48.2f,48.2f,47.4f,57.2f,48.0f});
  assert(isfinite(good.distance) && fabsf(good.distance-48.2f)<0.001f && good.agreeing==6);
  const auto mixed=batch({48,48,48,48,48,57,57,57,57});
  assert(!isfinite(mixed.distance) && mixed.agreeing==5);
  const auto invalid=batch({NAN,0,24,601,NAN,48,48,48,48});
  assert(!isfinite(invalid.distance) && invalid.valid==4);
  const auto missed=batch({48,48,48,48,48,48,NAN,0,650});
  assert(missed.distance==48 && missed.valid==6 && missed.agreeing==6);
  const auto other=batch({80,81,79,80,81,79,81,48,120});
  assert(other.distance==80 && other.agreeing==7);
  const auto noEcho=batch({NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN,NAN});
  assert(!isfinite(noEcho.distance) && noEcho.agreeing==0);
  const auto persistent=batch({57,57,57,57,57,57,48,48,48});
  assert(persistent.distance==57); // Persistence alone cannot identify the true echo.
  puts("Sensor filter tests passed");
}
