GBL AUDIO DLMS v1.1 - WIFI ACCESS POINT
=======================================

MODE
- ESP32-S3 creates its own Wi-Fi Access Point.
- SSID: GBL_AUDIO_DLMS
- Password: GBL-DLMS123
- Web address: http://192.168.4.1
- No router or internet is required.

CONTROL
- TFT ILI9341 and rotary encoder remain enabled.
- Phone browser controls routing, input gain, output gain, HPF, LPF,
  delay, limiter threshold, 31-band EQ per output, and 8 preset slots.
- Browser refreshes parameter state every 4 seconds so local changes
  made from the encoder are reflected on the phone.
- Parameter changes are applied by the ESP32 main loop's web server.
- The TFT EQ page shows the combined response curve for the selected output.
- From an EQ OUT menu entry, press the encoder to enter EQ editing. Rotate to
  select one of 31 bands; press to cycle through frequency, gain, and Q.
  Rotate to adjust the active value. Press after Q to exit editing, then rotate
  to return to the main menu.
- Each output has 31 peaking filters. Frequency is adjustable from 20 Hz to
  20 kHz, gain from -12 to +12 dB, and Q from 0.3 to 10. The web page still
  controls EQ gain only.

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
- The current EQ implementation is 31 peaking biquads per output, not a
  standards-compliant octave graphic-EQ filter bank. The TFT graph displays
  the combined filter response; measure and tune before speaker use.
- Previously saved presets remain loadable; their EQ frequencies and Q values
  are initialized to the original 31-band frequency list and Q 1.414.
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
