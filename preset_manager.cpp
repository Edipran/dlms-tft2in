#include "preset_manager.h"
#include "dsp.h"
#include "config.h"
#include <Preferences.h>
#include <string.h>

static Preferences prefs;
struct PresetBlob {
  uint32_t magic;
  DspConfig config;
};
struct LegacyOutputConfig {
  float gainDb, hpfHz, lpfHz, delayMs, limiterDb;
  float eqDb[EQ_BANDS];
};
struct LegacyDspConfig {
  float inputGainDb[2];
  float routeDb[2][4];
  LegacyOutputConfig out[4];
};
struct LegacyPresetBlob {
  uint32_t magic;
  LegacyDspConfig config;
};
void presetBegin(){prefs.begin("gbl-dlms",false);}
bool presetSave(uint8_t slot) {
  if(slot>7) return false;
  PresetBlob p; p.magic=PRESET_MAGIC; p.config=gDsp;
  char key[12]; snprintf(key,sizeof(key),"preset%u",slot);
  return prefs.putBytes(key,&p,sizeof(p))==sizeof(p);
}
bool presetLoad(uint8_t slot) {
  if(slot>7) return false;
  char key[12]; snprintf(key,sizeof(key),"preset%u",slot);
  size_t size=prefs.getBytesLength(key);
  if(size==sizeof(PresetBlob)) {
    PresetBlob p;
    if(prefs.getBytes(key,&p,sizeof(p))!=sizeof(p) || p.magic!=PRESET_MAGIC) return false;
    gDsp=p.config;
  } else if(size==sizeof(LegacyPresetBlob)) {
    LegacyPresetBlob p;
    if(prefs.getBytes(key,&p,sizeof(p))!=sizeof(p) || p.magic!=PRESET_MAGIC) return false;
    memcpy(gDsp.inputGainDb,p.config.inputGainDb,sizeof(gDsp.inputGainDb));
    memcpy(gDsp.routeDb,p.config.routeDb,sizeof(gDsp.routeDb));
    for(int o=0;o<DSP_OUTPUTS;o++) {
      gDsp.out[o].gainDb=p.config.out[o].gainDb;
      gDsp.out[o].hpfHz=p.config.out[o].hpfHz;
      gDsp.out[o].lpfHz=p.config.out[o].lpfHz;
      gDsp.out[o].delayMs=p.config.out[o].delayMs;
      gDsp.out[o].limiterDb=p.config.out[o].limiterDb;
      memcpy(gDsp.out[o].eqDb,p.config.out[o].eqDb,sizeof(gDsp.out[o].eqDb));
    }
  } else return false;
  dspRebuildFilters();
  dspResetState();
  return true;
}
