#include "dsp.h"
#include <math.h>
#include <string.h>

DspConfig gDsp;

const float gEqFreq[EQ_BANDS] = {
  20,25,31.5,40,50,63,80,100,125,160,200,250,315,400,500,630,
  800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,
  12500,16000,20000
};
static constexpr float GRAPHIC_EQ_Q = 4.318f;

static Biquad eqFilter[4][EQ_BANDS];
static Biquad hpf[4], lpf[4];
static float delayBuf[4][(AUDIO_SAMPLE_RATE * MAX_DELAY_MS / 1000) + 4];
static uint32_t delayWrite[4] = {0,0,0,0};
static uint32_t delaySamples[4] = {0,0,0,0};
static float limiterEnv[4] = {0,0,0,0};

float clampf(float x, float lo, float hi) {
  return x < lo ? lo : (x > hi ? hi : x);
}
float dbToLinear(float db) {
  if (db <= -89.9f) return 0.0f;
  return powf(10.0f, db / 20.0f);
}

static void normalize(Biquad &q, float b0,float b1,float b2,float a0,float a1,float a2) {
  if (fabsf(a0) < 1e-12f) { q = Biquad(); return; }
  q.b0=b0/a0; q.b1=b1/a0; q.b2=b2/a0;
  q.a1=a1/a0; q.a2=a2/a0;
}
static void makePeaking(Biquad &q, float fs, float f0, float gainDb, float Q) {
  float A=powf(10.0f,gainDb/40.0f), w=2.0f*PI*f0/fs;
  float c=cosf(w), s=sinf(w), alpha=s/(2.0f*Q);
  normalize(q,1+alpha*A,-2*c,1-alpha*A,1+alpha/A,-2*c,1-alpha/A);
}
static void makeLowpass(Biquad &q,float fs,float fc,float Q) {
  fc=clampf(fc,10.0f,fs*0.45f);
  float w=2*PI*fc/fs,c=cosf(w),s=sinf(w),a=s/(2*Q);
  normalize(q,(1-c)/2,1-c,(1-c)/2,1+a,-2*c,1-a);
}
static void makeHighpass(Biquad &q,float fs,float fc,float Q) {
  fc=clampf(fc,10.0f,fs*0.45f);
  float w=2*PI*fc/fs,c=cosf(w),s=sinf(w),a=s/(2*Q);
  normalize(q,(1+c)/2,-(1+c),(1+c)/2,1+a,-2*c,1-a);
}

void dspRebuildFilters() {
  for (int o=0;o<4;o++) {
    for (int b=0;b<EQ_BANDS;b++) {
      gDsp.out[o].eqFreqHz[b]=gEqFreq[b];
      gDsp.out[o].eqQ[b]=GRAPHIC_EQ_Q;
      makePeaking(eqFilter[o][b], AUDIO_FS,
                  gEqFreq[b],
                  clampf(gDsp.out[o].eqDb[b],-12,12),
                  GRAPHIC_EQ_Q);
    }
    makeHighpass(hpf[o], AUDIO_FS, gDsp.out[o].hpfHz, 0.7071f);
    makeLowpass(lpf[o], AUDIO_FS, gDsp.out[o].lpfHz, 0.7071f);
    delaySamples[o]=(uint32_t)(clampf(gDsp.out[o].delayMs,0,MAX_DELAY_MS)*AUDIO_FS/1000.0f);
  }
}
float dspEqResponseDb(uint8_t output, float frequencyHz) {
  if (output >= DSP_OUTPUTS || frequencyHz <= 0.0f) return 0.0f;
  float w=2.0f*PI*frequencyHz/AUDIO_FS;
  float c1=cosf(w), s1=sinf(w), c2=cosf(2.0f*w), s2=sinf(2.0f*w);
  float responseDb=0.0f;
  for(int b=0;b<EQ_BANDS;b++) {
    const Biquad &q=eqFilter[output][b];
    float nr=q.b0+q.b1*c1+q.b2*c2;
    float ni=-q.b1*s1-q.b2*s2;
    float dr=1.0f+q.a1*c1+q.a2*c2;
    float di=-q.a1*s1-q.a2*s2;
    float numerator=nr*nr+ni*ni;
    float denominator=dr*dr+di*di;
    if(numerator>1e-20f && denominator>1e-20f)
      responseDb+=10.0f*log10f(numerator/denominator);
  }
  return responseDb;
}
void dspResetState() {
  for(int o=0;o<4;o++) {
    hpf[o].reset(); lpf[o].reset(); limiterEnv[o]=0; delayWrite[o]=0;
    for(int b=0;b<EQ_BANDS;b++) eqFilter[o][b].reset();
    memset(delayBuf[o],0,sizeof(delayBuf[o]));
  }
}
void dspBegin() {
  for(int o=0;o<DSP_OUTPUTS;o++)
    for(int b=0;b<EQ_BANDS;b++) {
      gDsp.out[o].eqFreqHz[b]=gEqFreq[b];
      gDsp.out[o].eqQ[b]=GRAPHIC_EQ_Q;
    }
  dspRebuildFilters();
  dspResetState();
}

void dspProcessFrame(float inL,float inR,float out[4]) {
  float in[2] = {
    inL * dbToLinear(gDsp.inputGainDb[0]),
    inR * dbToLinear(gDsp.inputGainDb[1])
  };
  for(int o=0;o<4;o++) {
    float x = in[0]*dbToLinear(gDsp.routeDb[0][o]) +
              in[1]*dbToLinear(gDsp.routeDb[1][o]);
    x *= dbToLinear(gDsp.out[o].gainDb);

    x=hpf[o].process(x);
    x=lpf[o].process(x);
    for(int b=0;b<EQ_BANDS;b++) x=eqFilter[o][b].process(x);

    // Circular delay. Zero delay bypasses the buffer.
    if(delaySamples[o]) {
      uint32_t cap=(uint32_t)(AUDIO_SAMPLE_RATE*MAX_DELAY_MS/1000)+4;
      uint32_t rd=(delayWrite[o]+cap-delaySamples[o])%cap;
      float delayed=delayBuf[o][rd];
      delayBuf[o][delayWrite[o]]=x;
      delayWrite[o]=(delayWrite[o]+1)%cap;
      x=delayed;
    }

    // Peak limiter with immediate attack and smoothed release.
    float peak=fabsf(x);
    float threshold=dbToLinear(clampf(gDsp.out[o].limiterDb,-24,0));
    if(peak>limiterEnv[o]) limiterEnv[o]=peak;
    else limiterEnv[o]=0.9990f*limiterEnv[o]+0.0010f*peak;
    if(limiterEnv[o]>threshold && limiterEnv[o]>1e-9f)
      x *= threshold/limiterEnv[o];
    out[o]=clampf(x,-0.9999f,0.9999f);
  }
}
