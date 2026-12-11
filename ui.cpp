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
 "EQ OUT 1","EQ OUT 2","EQ OUT 3","EQ OUT 4",
 "PRESET MANAGER"
};
static constexpr int MENU_COUNT=sizeof(menuNames)/sizeof(menuNames[0]);
enum EqEditField { EQ_FIELD_BAND, EQ_FIELD_GAIN };
enum PresetPageState { PRESET_LIST, PRESET_ACTIONS, PRESET_RENAME };
static int selected=0, eqBand=15;
static EqEditField eqField=EQ_FIELD_BAND;
static PresetPageState presetPageState=PRESET_LIST;
static int presetSlot=0, presetAction=0, presetNameCursor=0;
static bool editing=false;
static bool presetPage=false;
static char statusText[32]="BOOTING";
static char presetNameEdit[PRESET_NAME_MAX+1];
static const char presetNameChars[]=" ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
static const char* const eqFrequencyLabels[EQ_BANDS]={
  "20","25","31","40","50","63","80","100","125","160","200",
  "250","315","400","500","630","800","1k","1.2","1.6","2k",
  "2.5","3.1","4k","5k","6.3","8k","10k","12k","16k","20k"
};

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
  if(selected>=26) return 0;
  return *selectedValue();
}
static void changeValue(int d) {
  if(selected>=26) return;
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
static void changeEqGain(int d) {
  OutputConfig &out=gDsp.out[selected-22];
  out.eqDb[eqBand]=clampf(out.eqDb[eqBand]+d*0.5f,-12.0f,12.0f);
  dspRebuildFilters();
}
static int eqSliderY(float db) {
  return 120-(int)(clampf(db,-12.0f,12.0f)*4.0f);
}
static void drawEqScreen() {
  int output=selected-22;
  OutputConfig &out=gDsp.out[output];
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_BLACK);
  tft.setTextColor(ILI9341_GREEN); tft.setTextSize(2);
  tft.setCursor(8,5); tft.print("GRAPHIC EQ");
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(1);
  tft.setCursor(8,24); tft.printf("OUTPUT %d | 1/3 OCT | kHz > 1k",output+1);

  const int centerY=120, top=72, bottom=168;
  const int firstX=23, spacing=9;
  tft.setTextColor(ILI9341_LIGHTGREY);
  tft.setCursor(0,top-3); tft.print("+12");
  tft.setCursor(6,centerY-3); tft.print("0");
  tft.setCursor(0,bottom-3); tft.print("-12");
  tft.drawFastHLine(firstX-4,top,289,ILI9341_DARKGREY);
  tft.drawFastHLine(firstX-4,centerY,289,ILI9341_LIGHTGREY);
  tft.drawFastHLine(firstX-4,bottom,289,ILI9341_DARKGREY);

  for(int band=0;band<EQ_BANDS;band++) {
    int x=firstX+band*spacing;
    int knobY=eqSliderY(out.eqDb[band]);
    uint16_t color=band==eqBand?ILI9341_YELLOW:ILI9341_LIGHTGREY;
    tft.drawFastVLine(x,top,bottom-top+1,ILI9341_DARKGREY);
    if(out.eqDb[band]>0)
      tft.fillRect(x-2,knobY,5,centerY-knobY,band==eqBand?ILI9341_YELLOW:ILI9341_GREEN);
    else if(out.eqDb[band]<0)
      tft.fillRect(x-2,centerY,5,knobY-centerY,band==eqBand?ILI9341_YELLOW:ILI9341_GREEN);
    tft.fillRoundRect(x-4,knobY-3,9,7,2,color);

    tft.setTextColor(band==eqBand?ILI9341_YELLOW:ILI9341_LIGHTGREY);
    tft.setCursor(x-(strlen(eqFrequencyLabels[band])*3),band%2?190:178);
    tft.print(eqFrequencyLabels[band]);
  }

  tft.setTextColor(ILI9341_WHITE); tft.setCursor(8,205);
  if(gEqFreq[eqBand]>=1000.0f)
    tft.printf("BAND %02d/%02d  %.2f kHz  %+.1f dB",eqBand+1,EQ_BANDS,
               gEqFreq[eqBand]/1000.0f,out.eqDb[eqBand]);
  else
    tft.printf("BAND %02d/%02d  %.1f Hz  %+.1f dB",eqBand+1,EQ_BANDS,
               gEqFreq[eqBand],out.eqDb[eqBand]);
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,222);
  if(!editing) tft.print("Rotate: menu  Push: edit  Hold: menu");
  else if(eqField==EQ_FIELD_BAND) tft.print("Rotate: band  Push: gain  Hold: menu");
  else tft.print("Rotate: gain  Push: bands  Hold: menu");
}
static void drawPresetList() {
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.print("PRESETS");
  tft.setTextSize(1); tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(8,43); tft.print("SELECT A PRESET SLOT");
  for(int i=0;i<PRESET_COUNT;i++) {
    char name[PRESET_NAME_MAX+1];
    presetGetName(i,name,sizeof(name));
    int y=61+i*26;
    if(i==presetSlot) {
      tft.fillRoundRect(5,y-3,310,23,4,ILI9341_DARKCYAN);
      tft.setTextColor(ILI9341_WHITE);
    } else tft.setTextColor(ILI9341_LIGHTGREY);
    tft.setCursor(12,y+4); tft.printf("%d. %s",i+1,name);
  }
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,219);
  tft.print("Rotate: select  Push: options  Hold: menu");
}
static void drawPresetActions() {
  char name[PRESET_NAME_MAX+1];
  presetGetName(presetSlot,name,sizeof(name));
  const char* actions[]={"SAVE CURRENT","LOAD PRESET","EDIT NAME","BACK"};
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.printf("PRESET %d",presetSlot+1);
  tft.setTextSize(1); tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(8,43); tft.print(name);
  for(int i=0;i<4;i++) {
    int y=65+i*30;
    if(i==presetAction) {
      tft.fillRoundRect(5,y-4,310,24,4,ILI9341_DARKCYAN);
      tft.setTextColor(ILI9341_WHITE);
    } else tft.setTextColor(ILI9341_LIGHTGREY);
    tft.setCursor(12,y+3); tft.print(actions[i]);
  }
  tft.setTextColor(ILI9341_YELLOW); tft.setCursor(8,198);
  tft.print(statusText);
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,219);
  tft.print("Rotate: action  Push: select  Hold: menu");
}
static void drawPresetRename() {
  tft.fillScreen(ILI9341_BLACK);
  tft.fillRect(0,0,320,36,ILI9341_NAVY);
  tft.setTextColor(ILI9341_WHITE); tft.setTextSize(2);
  tft.setCursor(8,9); tft.print("EDIT PRESET NAME");
  tft.setTextSize(1); tft.setTextColor(ILI9341_CYAN);
  tft.setCursor(8,48); tft.printf("PRESET %d | MAX %d CHARACTERS",presetSlot+1,(int)PRESET_NAME_MAX);
  tft.fillRect(7+presetNameCursor*12,86,13,25,ILI9341_DARKCYAN);
  tft.setTextSize(2); tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(8,90);
  tft.print(presetNameEdit);
  tft.setTextSize(1); tft.setTextColor(ILI9341_YELLOW);
  tft.setCursor(8,145); tft.print(statusText);
  tft.setTextColor(ILI9341_GREEN); tft.setCursor(8,219);
  tft.print("Rotate: char  Push: next  Hold: save");
}
static void drawPresetScreen() {
  if(presetPageState==PRESET_LIST) drawPresetList();
  else if(presetPageState==PRESET_ACTIONS) drawPresetActions();
  else drawPresetRename();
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
  if(presetPage) drawPresetScreen();
  else if(selected>=22 && selected<=25) drawEqScreen();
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
    if(presetPage) {
      if(presetPageState==PRESET_LIST)
        presetSlot=wrapIndex(presetSlot+d,PRESET_COUNT);
      else if(presetPageState==PRESET_ACTIONS)
        presetAction=wrapIndex(presetAction+d,4);
      else {
        const char *found=strchr(presetNameChars,presetNameEdit[presetNameCursor]);
        int charIndex=found?(int)(found-presetNameChars):0;
        int charCount=sizeof(presetNameChars)-1;
        charIndex=wrapIndex(charIndex+d,charCount);
        presetNameEdit[presetNameCursor]=presetNameChars[charIndex];
      }
    } else if(editing) {
      if(selected>=22 && selected<=25) {
        if(eqField==EQ_FIELD_BAND) eqBand=wrapIndex(eqBand+d,EQ_BANDS);
        else changeEqGain(d);
      } else changeValue(d);
    } else selected=wrapIndex(selected+d,MENU_COUNT);
  }
  if(rotaryTakeLongPress()) {
    if(presetPage) {
      if(presetPageState==PRESET_RENAME) {
        bool ok=presetSetName(presetSlot,presetNameEdit);
        strncpy(statusText,ok?"NAME SAVED":"NAME REQUIRED",sizeof(statusText)-1);
        statusText[sizeof(statusText)-1]='\0';
        if(ok) presetPageState=PRESET_ACTIONS;
      } else {
        presetPage=false;
      }
    } else if(selected>=22 && selected<=25) {
      editing=false;
      eqField=EQ_FIELD_BAND;
    }
  }
  if(rotaryTakeClick()) {
    if(presetPage) {
      if(presetPageState==PRESET_LIST) {
        presetPageState=PRESET_ACTIONS;
        presetAction=0;
        strncpy(statusText,"READY",sizeof(statusText)-1);
        statusText[sizeof(statusText)-1]='\0';
      } else if(presetPageState==PRESET_ACTIONS) {
        if(presetAction==0) {
          bool ok=presetSave(presetSlot);
          strncpy(statusText,ok?"PRESET SAVED":"SAVE FAILED",sizeof(statusText)-1);
          statusText[sizeof(statusText)-1]='\0';
        } else if(presetAction==1) {
          bool ok=presetLoad(presetSlot);
          strncpy(statusText,ok?"PRESET LOADED":"LOAD FAILED",sizeof(statusText)-1);
          statusText[sizeof(statusText)-1]='\0';
        } else if(presetAction==2) {
          presetGetName(presetSlot,presetNameEdit,sizeof(presetNameEdit));
          size_t length=strlen(presetNameEdit);
          while(length<PRESET_NAME_MAX) presetNameEdit[length++]=' ';
          presetNameEdit[PRESET_NAME_MAX]='\0';
          presetNameCursor=0;
          presetPageState=PRESET_RENAME;
          strncpy(statusText,"EDIT NAME",sizeof(statusText)-1);
          statusText[sizeof(statusText)-1]='\0';
        } else {
          presetPageState=PRESET_LIST;
        }
      } else {
        presetNameCursor=(presetNameCursor+1)%PRESET_NAME_MAX;
      }
    } else if(selected>=22 && selected<=25) {
      if(!editing) { editing=true; eqField=EQ_FIELD_BAND; }
      else eqField=eqField==EQ_FIELD_BAND?EQ_FIELD_GAIN:EQ_FIELD_BAND;
    } else if(selected==26) {
      presetPage=true;
      presetPageState=PRESET_LIST;
      presetSlot=0;
    } else editing=!editing;
  }
  if(millis()-lastDraw>100) { drawUI(); lastDraw=millis(); }
}
