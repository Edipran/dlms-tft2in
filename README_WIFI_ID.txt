GBL AUDIO DLMS v1.1 - WIFI ACCESS POINT
=======================================

MODE
- ESP32-S3 creates its own Wi-Fi Access Point.
- SSID: GBL_AUDIO_DLMS
- Password: GBL-DLMS123
- Web address: http://192.168.4.1
- No router or internet is required.
- For menu-only testing without ADC/DAC modules, set MENU_ONLY to 1 in
  config.h, then compile and upload. TFT, rotary controls, Wi-Fi, and presets
  remain active; audio I2S is not initialized or processed. Set it back to 0
  before compiling the normal audio firmware.

CONTROL
- TFT ILI9341 and rotary encoder remain enabled.
- Phone browser controls routing, input gain, output gain, HPF, LPF,
  delay, limiter threshold, 31-band EQ per output, and 5 named preset slots.
- Browser refreshes parameter state every 4 seconds so local changes
  made from the encoder are reflected on the phone.
- Parameter changes are applied by the ESP32 main loop's web server.
- The TFT EQ page shows 31 vertical gain sliders for the selected output.
- From an EQ OUT menu entry, press the encoder to enter band selection. Rotate
  to select a band; press to edit its gain, then rotate to adjust it in 0.5 dB
  steps. Press again to select another band. Hold the encoder to return to
  the menu.
- Each output has 31 peaking filters centered at fixed 1/3-octave frequencies
  from 20 Hz to 20 kHz. Gain is adjustable from -12 to +12 dB and filter Q is
  fixed to 4.318. The web page controls EQ gain only.
- Presets can be saved, loaded, and renamed from the TFT/rotary menu or web
  page. On TFT, open PRESET MANAGER, select a slot and action; rotate to
  change a name character, press to move to the next character, and hold to
  save. Names are 1-16 letters, numbers, spaces, hyphens, or underscores.

LIBRARIES
- ESP32 Arduino core 3.x
- Adafruit GFX Library
- Adafruit ILI9341
- Adafruit BusIO (required dependency of Adafruit GFX)

INSTALL
1. Extract the ZIP.
2. Open GBL_AUDIO_DLMS/GBL_AUDIO_DLMS.ino in Arduino IDE.
3. Install the libraries above.
4. Select ESP32S3 Dev Module and compile/upload.
5. Connect phone to Wi-Fi GBL_AUDIO_DLMS using password GBL-DLMS123.
6. Open http://192.168.4.1 in Chrome/Safari.

IMPORTANT ENGINEERING NOTES
- This adds Wi-Fi control to the previous v1.0 source; it does not certify
  the existing I2S clocking, PCM1808 master-clock requirements, or the
  second DAC synchronization arrangement.
- The previous I2S1 configuration uses a separate slave clock input and
  must be validated electrically; GPIO38/39 are not automatically driven
  by I2S0 clocks. Do not assume the two DACs are sample-synchronous until
  clock wiring and hardware mode are verified.
- The EQ uses 31 peaking biquads per output with fixed 1/3-octave centers and
  Q 4.318. Existing presets remain loadable; their saved frequency and Q
  fields are normalized to the new fixed graphic-EQ values when loaded.
- Limiter implementation in v1.0 is a simple peak envelope limiter with
  immediate attack and fixed release; the web interface controls threshold.
- Audio DSP and Wi-Fi coexistence, CPU load, latency, clipping, thermal
  behavior and sustained operation must be bench-tested before live use.
- If Wi-Fi UI becomes unresponsive during missing I2S clock/data, inspect
  the blocking I2S read in audio_engine.cpp. The audio task should be moved
  to a dedicated high-priority FreeRTOS task for production firmware.

SECURITY
Change AP_PASS in web_control.cpp before deployment. This is an open local
control network only in the sense that no internet is required; use a
non-default password in a public environment.
