#include "ui.h"
#include "config.h"
#include "dsp.h"
#include "rotary_encoder.h"
#include "preset_manager.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <string.h>

static SPIClass tftSPI(FSPI);
static Adafruit_ILI9341 tft(&tftSPI,PIN_TFT_CS,PIN_TFT_DC,PIN_TFT_RST);
static const char* menuNames[]={
 "INPUT 1 GAIN","INPUT 2 GAIN",
 "OUT 1 GAIN","OUT 2 GAIN","OUT 3 GAIN","OUT 4 GAIN",
 "OUT 1 HPF","OUT 1 LPF","OUT 2 HPF","OUT 2 LPF",
 "OUT 3 HPF","OUT 3 LPF","OUT 4 HPF","OUT 4 LPF",
 "OUT 1 DELAY","OUT 2 DELAY","OUT 3 DELAY","OUT 4 DELAY",
 "OUT 1 LIMIT","OUT 2 LIMIT","OUT 3 LIMIT","OUT 4 LIMIT",
 "EQ OUT 1 BAND","EQ OUT 2 BAND","EQ OUT 3 BAND","EQ OUT 4 BAND",
 "SAVE PRESET 0","LOAD PRESET 0"
};
static constexpr int MENU_COUNT=sizeof(menuNames)/sizeof(menuNames[0]);
static int selected=0, eqBand=15;
static bool editing=false;
static bool eqBandAdjust=false;
static char statusText[32]="BOOTING";

static float* selectedValue() {
  if(selected==0) return &gDsp.inputGainDb[0];
  if(selected==1) return &gDsp.inputGainDb[1];
  if(selected>=2 && selected<=5) return &gDsp.out[selected-2].gainDb;
  if(selected>=6 && selected<=13) {
    int o=(selected-6)/2;
    return ((selected-6)%2==0)?&gDsp.out[o].hpfHz:&gDsp.out[o].lpfHz;
  }
  if(selected>=14 && selected<=17) return &gDsp.out[selected-14].delayMs;
  if(selected>=18 && selected<=21) return &gDsp.out[selected-18].limiterDb;
  return &gDsp.out[selected-22].eqDb[eqBand];
}
static float getValue() {
  if(selected>=26) return selected==26?0:1;
  return *selectedValue();
}
static void changeValue(int d) {
  if(selected==26) { if(d) presetSave(0); return; }
  if(selected==27) { if(d) presetLoad(0); return; }
  float *v=selectedValue();
  float step=0.5f;
  if(selected>=6 && selected<=13) step=10.0f;
  if(selected>=14 && selected<=17) step=0.5f;
  if(selected>=22 && selected<=25) step=0.5f;
  *v += d*step;
  if(selected<=5) *v=clampf(*v,-60,12);
  else if(selected>=6 && selected<=13) *v=clampf(*v,20,20000);
  else if(selected>=14 && selected<=17) *v=clampf(*v,0,MAX_DELAY_MS);
  else if(selected>=18 && selected<=21) *v=clampf(*v,-24,0);
  else *v=clampf(*v,-12,12);
  dspRebuildFilters();
}
static void drawUI() {
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.print("GBL AUDIO DLMS");
  tft.setTextSize(1); tft.setCursor(8,43);
  tft.setTextColor(ILI9341_CYAN); tft.print("48 kHz | 24-bit | 2 IN / 4 OUT");
  for(int i=0;i<6;i++) {
    int idx=(selected/6)*6+i;
    if(idx>=MENU_COUNT) break;
    int y=62+i*27;
    if(idx==selected) {
      tft.fillRoundRect(5,y-3,310,23,4,ILI9341_DARKCYAN);
      tft.setTextColor(ILI9341_WHITE);
    } else tft.setTextColor(ILI9341_LIGHTGREY);
    tft.setCursor(12,y+3); tft.setTextSize(1);
    tft.print(menuNames[idx]);
    if(idx==selected && idx<26) {
      tft.setCursor(205,y+3);
      if(idx>=6 && idx<=13) tft.printf("%.0f Hz",getValue());
      else if(idx>=14 && idx<=17) tft.printf("%.1f ms",getValue());
      else tft.printf("%.1f",getValue());
    }
  }
  tft.drawFastHLine(5,232,310,ILI9341_DARKGREY);
  tft.setTextColor(ILI9341_YELLOW); tft.setCursor(8,241);
  tft.printf("%s  |  %s",editing?"EDIT":"SELECT",statusText);
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,260);
  tft.print("Rotate: select/edit  Push: enter");
  if(selected>=22 && selected<=25) {
    tft.setCursor(8,282); tft.printf("EQ band %02d: %.1f Hz  Gain %.1f dB",
      eqBand+1,gEqFreq[eqBand],gDsp.out[selected-22].eqDb[eqBand]);
  }
}
bool uiBegin() {
  tftSPI.begin(PIN_TFT_SCLK,-1,PIN_TFT_MOSI,PIN_TFT_CS);
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);
  drawUI();
  return true;
}
void uiSetStatus(const char *s) {
  strncpy(statusText,s,sizeof(statusText)-1); statusText[sizeof(statusText)-1]=0;
}
void uiUpdate() {
  static uint32_t lastDraw=0;
  int d=rotaryTakeDelta();
  if(d) {
    if(editing) {
      if(selected>=22 && selected<=25 && !eqBandAdjust)
        eqBand=(eqBand+d+EQ_BANDS)%EQ_BANDS;
      else changeValue(d);
    } else selected=(selected+d+MENU_COUNT)%MENU_COUNT;
  }
  if(rotaryTakeClick()) {
    if(selected>=22 && selected<=25) {
      if(!editing) { editing=true; eqBandAdjust=false; }
      else if(!eqBandAdjust) eqBandAdjust=true;
      else { eqBandAdjust=false; editing=false; }
    } else editing=!editing;
  }
  if(millis()-lastDraw>100) { drawUI(); lastDraw=millis(); }
}
