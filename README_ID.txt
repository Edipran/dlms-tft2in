GBL AUDIO DLMS v1.0
Target: ESP32-S3 N16R8, Arduino IDE, ESP32 Arduino core 3.x

LIBRARIES:
- Adafruit GFX Library
- Adafruit ILI9341
No external DSP library is required.

INSTALL:
1. Create folder GBL_AUDIO_DLMS.
2. Put all .ino/.h/.cpp files in that folder.
3. Open GBL_AUDIO_DLMS.ino in Arduino IDE.
4. Select ESP32S3 Dev Module (or the exact board variant).
5. Enable PSRAM if supported by your N16R8 board.
6. Compile and upload.

IMPORTANT HARDWARE:
- I2S0 is configured full duplex: PCM1808 RX + PCM5102A #1 TX.
- I2S1 is configured TX for PCM5102A #2.
- PCM1808 is expected in SLAVE mode, I2S 24-bit format, with external MCLK 256fs.
- GPIO15 should output 12.288 MHz MCLK at 48 kHz.
- PCM5102A modules use their normal I2S mode; no MCLK connection is required.
- I2S1 is configured as a SLAVE transmitter to synchronize DAC2 to I2S0.
- Physically jumper GPIO4 (I2S0 BCLK) to GPIO38 (I2S1 BCLK input), and
  GPIO5 (I2S0 LRCK) to GPIO39 (I2S1 LRCK input). GPIO38/39 are clock inputs
  for I2S1, not clock outputs in this design.
- The I2S0 TX/RX share BCLK/WS by design.
- TFT is ILI9341 SPI, no touch controller is used.
- Confirm that GPIO 38/39/21 are exposed and free on your ESP32-S3 board.
- Confirm display module logic is 3.3V compatible.

FIRST POWER-UP:
1. Do not connect amplifier/speakers initially.
2. Verify I2S clocks with an oscilloscope or logic analyzer.
3. Verify ADC input and DAC outputs with a low-level test signal.
4. Start with all amplifier gains low.

KNOWN IMPLEMENTATION SCOPE:
This is the initial functional firmware framework. It implements 2x4 routing,
31 peaking-EQ sections per output, 2nd-order HPF/LPF, delay, output limiter,
input/output gain, rotary menu, and Preferences preset save/load.
The current UI exposes the main parameters and EQ-band selection. The menu
does not yet expose every route matrix crosspoint or all EQ band values as
separate pages; those are the next UI expansion.
The limiter uses a peak detector with a simple release smoother; it is not
a standards-certified loudspeaker protection limiter.
The two independent I2S controllers are clocked at the same nominal sample
rate but are not hardware phase-locked. For phase-critical multiway systems,
measure inter-output timing and use a shared external clock architecture or
a verified synchronization method.
