#include "rotary_encoder.h"
#include "config.h"
#include <Arduino.h>

static int lastA=1, delta=0;
static bool lastButton=HIGH, clickEvent=false;
static uint32_t lastButtonMs=0;

void rotaryBegin() {
  pinMode(PIN_ENC_A,INPUT_PULLUP);
  pinMode(PIN_ENC_B,INPUT_PULLUP);
  pinMode(PIN_ENC_SW,INPUT_PULLUP);
  lastA=digitalRead(PIN_ENC_A);
}
void rotaryUpdate() {
  int a=digitalRead(PIN_ENC_A);
  if(a!=lastA) {
    if(a==LOW) delta += (digitalRead(PIN_ENC_B)==HIGH)?1:-1;
    lastA=a;
  }
  bool b=digitalRead(PIN_ENC_SW);
  uint32_t now=millis();
  if(lastButton==HIGH && b==LOW && now-lastButtonMs>180) {
    clickEvent=true; lastButtonMs=now;
  }
  lastButton=b;
}
int rotaryTakeDelta(){int d=delta;delta=0;return d;}
bool rotaryTakeClick(){bool c=clickEvent;clickEvent=false;return c;}
