#pragma once
#include <Arduino.h>
#include "config.h"

struct Biquad {
  float b0=1, b1=0, b2=0, a1=0, a2=0;
  float z1=0, z2=0;
  inline float process(float x) {
    float y = b0*x + z1;
    z1 = b1*x - a1*y + z2;
    z2 = b2*x - a2*y;
    return y;
  }
  void reset() { z1=0; z2=0; }
};

struct OutputConfig {
  float gainDb = 0.0f;
  float hpfHz = 35.0f;
  float lpfHz = 18000.0f;
  float delayMs = 0.0f;
  float limiterDb = -1.0f;
  float eqFreqHz[EQ_BANDS];
  float eqDb[EQ_BANDS] = {};
  float eqQ[EQ_BANDS];
};

struct DspConfig {
  float inputGainDb[2] = {0.0f, 0.0f};
  // Routing gain in dB. -90 dB is treated as muted.
  float routeDb[2][4] = {
    {0.0f, 0.0f, -90.0f, -90.0f},
    {-90.0f, -90.0f, 0.0f, 0.0f}
  };
  OutputConfig out[4];
};

extern DspConfig gDsp;
extern const float gEqFreq[EQ_BANDS];

void dspBegin();
void dspProcessFrame(float inL, float inR, float out[4]);
void dspRebuildFilters();
void dspResetState();
float dspEqResponseDb(uint8_t output, float frequencyHz);
float dbToLinear(float db);
float clampf(float x, float lo, float hi);
