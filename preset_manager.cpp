#include "preset_manager.h"
#include "dsp.h"
#include "config.h"
#include <Preferences.h>

static Preferences prefs;
struct PresetBlob {
  uint32_t magic;
  DspConfig config;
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
  if(prefs.getBytesLength(key)!=sizeof(PresetBlob)) return false;
  PresetBlob p;
  if(prefs.getBytes(key,&p,sizeof(p))!=sizeof(p) || p.magic!=PRESET_MAGIC) return false;
  gDsp=p.config;
  dspRebuildFilters();
  dspResetState();
  return true;
}
