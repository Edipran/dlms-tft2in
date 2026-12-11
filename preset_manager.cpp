#include "preset_manager.h"
#include "dsp.h"
#include "config.h"
#include <Preferences.h>
#include <ctype.h>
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
static void presetNameKey(uint8_t slot, char *key, size_t keySize) {
  snprintf(key,keySize,"name%u",slot);
}
static void defaultPresetName(uint8_t slot, char *name, size_t nameSize) {
  snprintf(name,nameSize,"PRESET %u",slot+1);
}
void presetBegin(){prefs.begin("gbl-dlms",false);}
bool presetSave(uint8_t slot) {
  if(slot>=PRESET_COUNT) return false;
  PresetBlob p; p.magic=PRESET_MAGIC; p.config=gDsp;
  char key[12]; snprintf(key,sizeof(key),"preset%u",slot);
  return prefs.putBytes(key,&p,sizeof(p))==sizeof(p);
}
bool presetLoad(uint8_t slot) {
  if(slot>=PRESET_COUNT) return false;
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
bool presetGetName(uint8_t slot, char *name, size_t nameSize) {
  if(slot>=PRESET_COUNT || !name || nameSize==0) return false;
  char key[12];
  presetNameKey(slot,key,sizeof(key));
  if(prefs.getString(key,name,nameSize)==0)
    defaultPresetName(slot,name,nameSize);
  name[nameSize-1]='\0';
  return true;
}
bool presetSetName(uint8_t slot, const char *name) {
  if(slot>=PRESET_COUNT || !name) return false;
  char normalized[PRESET_NAME_MAX+1];
  size_t length=strlen(name);
  if(length==0 || length>PRESET_NAME_MAX) return false;
  for(size_t i=0;i<length;i++) {
    unsigned char c=(unsigned char)name[i];
    if(!(isalnum(c) || c==' ' || c=='-' || c=='_')) return false;
    normalized[i]=(char)toupper(c);
  }
  normalized[length]='\0';
  size_t first=0;
  while(normalized[first]==' ') first++;
  while(length>first && normalized[length-1]==' ') length--;
  if(first==length) return false;
  size_t trimmedLength=length-first;
  memmove(normalized,normalized+first,trimmedLength);
  normalized[trimmedLength]='\0';
  char key[12];
  presetNameKey(slot,key,sizeof(key));
  return prefs.putString(key,normalized)>0;
}
