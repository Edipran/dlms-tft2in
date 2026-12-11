#include "config.h"
#include "audio_engine.h"
#include "dsp.h"
#include "ui.h"
#include "rotary_encoder.h"
#include "preset_manager.h"
#include "web_control.h"

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nGBL AUDIO DLMS v1.0");

  rotaryBegin();
  dspBegin();
  presetBegin();
  presetLoad(0); // Load factory/default slot if available

  if (!uiBegin()) Serial.println("TFT initialization failed");
  if (!audioBegin()) {
    Serial.println("Audio initialization failed. Check I2S pins and wiring.");
    while (true) delay(1000);
  }

  if (webControlBegin()) uiSetStatus("WIFI 192.168.4.1");
  else uiSetStatus("WIFI AP ERROR");
  Serial.println("Audio engine ready: 48 kHz / 24-bit / 2-in / 4-out");
}

void loop() {
  rotaryUpdate();
  uiUpdate();
  webControlUpdate();
  audioProcess();
}
