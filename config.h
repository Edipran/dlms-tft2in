#pragma once
#include <Arduino.h>

// Target: ESP32-S3 N16R8, Arduino-ESP32 core 3.x
#ifndef MENU_ONLY
#define MENU_ONLY 0
#endif

static constexpr uint32_t AUDIO_SAMPLE_RATE = 48000;
static constexpr size_t AUDIO_BLOCK_FRAMES = 128;
static constexpr float AUDIO_FS = 48000.0f;

// I2S0 full duplex: PCM1808 RX + PCM5102A #1 TX
static constexpr int PIN_I2S0_BCLK = 4;
static constexpr int PIN_I2S0_LRCK = 5;
static constexpr int PIN_ADC_DOUT  = 7;
static constexpr int PIN_DAC1_DIN  = 6;
static constexpr int PIN_ADC_MCLK  = 15;

// I2S1 simplex TX: PCM5102A #2
static constexpr int PIN_I2S1_BCLK = 38;
static constexpr int PIN_I2S1_LRCK = 39;
static constexpr int PIN_DAC2_DIN  = 21;

// ILI9341 SPI TFT (Adafruit_ILI9341 + Adafruit_GFX)
static constexpr int PIN_TFT_SCLK = 12;
static constexpr int PIN_TFT_MOSI = 13;
static constexpr int PIN_TFT_CS   = 10;
static constexpr int PIN_TFT_DC   = 9;
static constexpr int PIN_TFT_RST  = 8;

// Rotary encoder
static constexpr int PIN_ENC_A  = 16;
static constexpr int PIN_ENC_B  = 17;
static constexpr int PIN_ENC_SW = 18;

static constexpr uint8_t DSP_INPUTS = 2;
static constexpr uint8_t DSP_OUTPUTS = 4;
static constexpr uint8_t EQ_BANDS = 31;
static constexpr uint8_t PRESET_COUNT = 5;
static constexpr size_t PRESET_NAME_MAX = 16;
static constexpr uint16_t MAX_DELAY_MS = 250;
static constexpr uint32_t PRESET_MAGIC = 0x47424C31; // "GBL1"
