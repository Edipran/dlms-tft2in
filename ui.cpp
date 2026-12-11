#include "ui.h"
#include "config.h"
#include "dsp.h"
#include "rotary_encoder.h"
#include "preset_manager.h"
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <math.h>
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
enum EqEditField { EQ_FIELD_BAND, EQ_FIELD_FREQ, EQ_FIELD_GAIN, EQ_FIELD_Q };
static int selected=0, eqBand=15;
static EqEditField eqField=EQ_FIELD_BAND;
static bool editing=false;
static char statusText[32]="BOOTING";

static int wrapIndex(int value, int count) {
  return (value%count+count)%count;
}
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
  *v += d*step;
  if(selected<=5) *v=clampf(*v,-60,12);
  else if(selected>=6 && selected<=13) *v=clampf(*v,20,20000);
  else if(selected>=14 && selected<=17) *v=clampf(*v,0,MAX_DELAY_MS);
  else *v=clampf(*v,-24,0);
  dspRebuildFilters();
}
static void changeEqValue(int d) {
  OutputConfig &out=gDsp.out[selected-22];
  switch(eqField) {
    case EQ_FIELD_BAND:
      eqBand=wrapIndex(eqBand+d,EQ_BANDS);
      return;
    case EQ_FIELD_FREQ:
      out.eqFreqHz[eqBand]=clampf(out.eqFreqHz[eqBand]*powf(2.0f,d/12.0f),20.0f,20000.0f);
      break;
    case EQ_FIELD_GAIN:
      out.eqDb[eqBand]=clampf(out.eqDb[eqBand]+d*0.5f,-12.0f,12.0f);
      break;
    case EQ_FIELD_Q:
      out.eqQ[eqBand]=clampf(out.eqQ[eqBand]+d*0.1f,0.3f,10.0f);
      break;
  }
  dspRebuildFilters();
}
static int graphY(float db) {
  float bounded=clampf(db,-12.0f,12.0f);
  return 76+(int)((12.0f-bounded)*86.0f/24.0f);
}
static int graphX(float frequencyHz) {
  float position=logf(clampf(frequencyHz,20.0f,20000.0f)/20.0f)/logf(1000.0f);
  return 34+(int)(position*272.0f);
}
static void drawEqScreen() {
  int output=selected-22;
  OutputConfig &out=gDsp.out[output];
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.print("PARAMETRIC EQ");
  tft.setTextSize(1); tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(8,44); tft.printf("OUTPUT %d | 31 PEAKING BANDS",output+1);

  const int left=34, right=306, top=76, bottom=162;
  for(int db=12;db>=-12;db-=6) {
    int y=graphY((float)db);
    uint16_t color=(db==0)?ILI9341_LIGHTGREY:ILI9341_DARKGREY;
    tft.drawFastHLine(left,y,right-left+1,color);
    tft.setTextColor(ILI9341_LIGHTGREY);
    tft.setCursor(2,y-3); tft.printf("%+d",db);
  }
  tft.drawFastVLine(left,top,bottom-top+1,ILI9341_DARKGREY);
  tft.drawFastVLine(right,top,bottom-top+1,ILI9341_DARKGREY);

  int previousX=left, previousY=graphY(dspEqResponseDb(output,20.0f));
  for(int i=1;i<64;i++) {
    float fraction=(float)i/63.0f;
    float frequency=20.0f*powf(1000.0f,fraction);
    int x=left+(int)(fraction*(right-left));
    int y=graphY(dspEqResponseDb(output,frequency));
    tft.drawLine(previousX,previousY,x,y,ILI9341_CYAN);
    previousX=x; previousY=y;
  }
  int markerX=graphX(out.eqFreqHz[eqBand]);
  int markerY=graphY(dspEqResponseDb(output,out.eqFreqHz[eqBand]));
  tft.fillCircle(markerX,markerY,3,ILI9341_YELLOW);
  tft.setTextColor(ILI9341_LIGHTGREY);
  tft.setCursor(left,166); tft.print("20Hz");
  tft.setCursor(137,166); tft.print("1kHz");
  tft.setCursor(274,166); tft.print("20k");

  char frequencyLabel[16];
  if(out.eqFreqHz[eqBand]>=1000.0f)
    snprintf(frequencyLabel,sizeof(frequencyLabel),"%.1fk",out.eqFreqHz[eqBand]/1000.0f);
  else snprintf(frequencyLabel,sizeof(frequencyLabel),"%.0fHz",out.eqFreqHz[eqBand]);

  tft.setTextColor(editing && eqField==EQ_FIELD_BAND?ILI9341_YELLOW:ILI9341_WHITE);
  tft.setCursor(8,185); tft.printf("BAND %02d/%02d",eqBand+1,EQ_BANDS);
  tft.setTextColor(editing && eqField==EQ_FIELD_FREQ?ILI9341_YELLOW:ILI9341_WHITE);
  tft.setCursor(100,185); tft.printf("F %s",frequencyLabel);
  tft.setTextColor(editing && eqField==EQ_FIELD_GAIN?ILI9341_YELLOW:ILI9341_WHITE);
  tft.setCursor(205,185); tft.printf("G %+.1f",out.eqDb[eqBand]);
  tft.setTextColor(editing && eqField==EQ_FIELD_Q?ILI9341_YELLOW:ILI9341_WHITE);
  tft.setCursor(8,201); tft.printf("Q %.2f",out.eqQ[eqBand]);
  tft.setTextColor(ILI9341_GREEN);
  tft.setCursor(8,219);
  tft.print(editing?"Rotate: adjust  Push: next":"Push: edit EQ  Rotate: menu");
}
static void drawMenu() {
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.print("GBL AUDIO DLMS");
  tft.setTextSize(1); tft.setCursor(8,43);
  tft.setTextColor(ILI9341_CYAN); tft.print("48 kHz | 24-bit | 2 IN / 4 OUT");
  for(int i=0;i<6;i++) {
    int idx=(selected/6)*6+i;
    if(idx>=MENU_COUNT) break;
    int y=61+i*22;
    if(idx==selected) {
      tft.fillRoundRect(5,y-3,310,21,4,ILI9341_DARKCYAN);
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
  tft.drawFastHLine(5,198,310,ILI9341_DARKGREY);
  tft.setTextColor(ILI9341_YELLOW); tft.setCursor(8,202);
  tft.printf("%s | %s",editing?"EDIT":"SELECT",statusText);
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,219);
  tft.print("Rotate: select/edit  Push: enter");
}
static void drawUI() {
  if(selected>=22 && selected<=25) drawEqScreen();
  else drawMenu();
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
      if(selected>=22 && selected<=25) changeEqValue(d);
      else changeValue(d);
    } else selected=wrapIndex(selected+d,MENU_COUNT);
  }
  if(rotaryTakeClick()) {
    if(selected>=22 && selected<=25) {
      if(!editing) { editing=true; eqField=EQ_FIELD_BAND; }
      else if(eqField<EQ_FIELD_Q) eqField=(EqEditField)(eqField+1);
      else { editing=false; eqField=EQ_FIELD_BAND; }
    } else editing=!editing;
  }
  if(millis()-lastDraw>100) { drawUI(); lastDraw=millis(); }
}
