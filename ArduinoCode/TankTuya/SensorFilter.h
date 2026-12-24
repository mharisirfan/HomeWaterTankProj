#pragma once
#include <math.h>
#include <stdint.h>

// Fixed-size, allocation-free batch. All attempts count, even missing echoes.
class SensorFilter {
public:
  static constexpr uint8_t SAMPLE_COUNT = 9;
  static constexpr uint8_t MIN_AGREE = 6;
  static constexpr float TOLERANCE_CM = 2.5f;
  struct Result {
    float distance;
    uint8_t valid;
    uint8_t agreeing;
  };

  bool add(float cm) {
    if (attempts_ >= SAMPLE_COUNT) return true;
    ++attempts_;
    if (isfinite(cm) && cm >= 25.0f && cm <= 600.0f)
      values_[valid_++] = cm;
    return attempts_ == SAMPLE_COUNT;
  }
  uint8_t attempts() const { return attempts_; }
  Result result() const {
    Result r{NAN, valid_, 0};
    if (attempts_ != SAMPLE_COUNT || !valid_) return r;
    float sorted[SAMPLE_COUNT];
    for (uint8_t i=0; i<valid_; ++i) {
      uint8_t j=i;
      while (j>0 && sorted[j-1]>values_[i]) {
        sorted[j]=sorted[j-1];
        --j;
      }
      sorted[j]=values_[i];
    }
    const float median=valid_%2 ? sorted[valid_/2] :
      (sorted[valid_/2-1]+sorted[valid_/2])*0.5f;
    for (uint8_t i=0; i<valid_; ++i)
      if (fabsf(sorted[i]-median)<=TOLERANCE_CM) ++r.agreeing;
    if (r.agreeing>=MIN_AGREE) r.distance=median;
    return r;
  }
  void reset() { attempts_=0; valid_=0; }

private:
  float values_[SAMPLE_COUNT]{};
  uint8_t attempts_=0, valid_=0;
};
