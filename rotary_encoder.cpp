#include "rotary_encoder.h"
#include "config.h"
#include <Arduino.h>

static int lastA=1, delta=0;
static bool lastButton=HIGH, clickEvent=false, longPressEvent=false;
static bool buttonDown=false;
static uint32_t buttonPressedAt=0, lastClickMs=0;

void rotaryBegin() {
  pinMode(PIN_ENC_A,INPUT_PULLUP);
  pinMode(PIN_ENC_B,INPUT_PULLUP);
  pinMode(PIN_ENC_SW,INPUT_PULLUP);
  lastA=digitalRead(PIN_ENC_A);
  lastButton=digitalRead(PIN_ENC_SW);
  buttonDown=lastButton==LOW;
  buttonPressedAt=millis();
}
void rotaryUpdate() {
  int a=digitalRead(PIN_ENC_A);
  if(a!=lastA) {
    if(a==LOW) delta += (digitalRead(PIN_ENC_B)==HIGH)?1:-1;
    lastA=a;
  }
  bool b=digitalRead(PIN_ENC_SW);
  uint32_t now=millis();
  if(lastButton==HIGH && b==LOW) {
    buttonPressedAt=now;
    buttonDown=true;
  } else if(lastButton==LOW && b==HIGH && buttonDown) {
    uint32_t pressDuration=now-buttonPressedAt;
    if(pressDuration>=650) {
      longPressEvent=true;
    } else if(pressDuration>=30 && now-lastClickMs>180) {
      clickEvent=true;
      lastClickMs=now;
    }
    buttonDown=false;
  }
  lastButton=b;
}
int rotaryTakeDelta(){int d=delta;delta=0;return d;}
bool rotaryTakeClick(){bool c=clickEvent;clickEvent=false;return c;}
bool rotaryTakeLongPress(){bool c=longPressEvent;longPressEvent=false;return c;}
