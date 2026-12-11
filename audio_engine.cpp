#include "audio_engine.h"
#include "config.h"
#include "dsp.h"
#include "driver/i2s_std.h"
#include "esp_err.h"

static i2s_chan_handle_t tx0=nullptr, rx0=nullptr, tx1=nullptr;
static bool running=false;
static int32_t rxBuf[AUDIO_BLOCK_FRAMES*2];
static int32_t txBuf0[AUDIO_BLOCK_FRAMES*2];
static int32_t txBuf1[AUDIO_BLOCK_FRAMES*2];

static bool initI2S0() {
  i2s_chan_config_t ch=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0,I2S_ROLE_MASTER);
  ch.dma_desc_num=8;
  ch.dma_frame_num=AUDIO_BLOCK_FRAMES;
  esp_err_t e=i2s_new_channel(&ch,&tx0,&rx0);
  if(e!=ESP_OK) { Serial.printf("I2S0 alloc: %s\n",esp_err_to_name(e)); return false; }

  i2s_std_config_t cfg={};
  cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE);
  cfg.clk_cfg.mclk_multiple=I2S_MCLK_MULTIPLE_256;
  cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO);
  cfg.gpio_cfg.mclk=(gpio_num_t)PIN_ADC_MCLK;
  cfg.gpio_cfg.bclk=(gpio_num_t)PIN_I2S0_BCLK;
  cfg.gpio_cfg.ws=(gpio_num_t)PIN_I2S0_LRCK;
  cfg.gpio_cfg.dout=(gpio_num_t)PIN_DAC1_DIN;
  cfg.gpio_cfg.din=(gpio_num_t)PIN_ADC_DOUT;
  cfg.gpio_cfg.invert_flags.mclk_inv=false;
  cfg.gpio_cfg.invert_flags.bclk_inv=false;
  cfg.gpio_cfg.invert_flags.ws_inv=false;

  e=i2s_channel_init_std_mode(tx0,&cfg);
  if(e!=ESP_OK) { Serial.printf("I2S0 TX init: %s\n",esp_err_to_name(e)); return false; }
  e=i2s_channel_init_std_mode(rx0,&cfg);
  if(e!=ESP_OK) { Serial.printf("I2S0 RX init: %s\n",esp_err_to_name(e)); return false; }
  if(i2s_channel_enable(tx0)!=ESP_OK || i2s_channel_enable(rx0)!=ESP_OK) return false;
  return true;
}
static bool initI2S1() {
  i2s_chan_config_t ch=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1,I2S_ROLE_SLAVE);
  ch.dma_desc_num=8;
  ch.dma_frame_num=AUDIO_BLOCK_FRAMES;
  esp_err_t e=i2s_new_channel(&ch,&tx1,nullptr);
  if(e!=ESP_OK) { Serial.printf("I2S1 alloc: %s\n",esp_err_to_name(e)); return false; }

  i2s_std_config_t cfg={};
  cfg.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(AUDIO_SAMPLE_RATE);
  cfg.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,I2S_SLOT_MODE_STEREO);
  cfg.gpio_cfg.mclk=I2S_GPIO_UNUSED;
  cfg.gpio_cfg.bclk=(gpio_num_t)PIN_I2S1_BCLK;
  cfg.gpio_cfg.ws=(gpio_num_t)PIN_I2S1_LRCK;
  cfg.gpio_cfg.dout=(gpio_num_t)PIN_DAC2_DIN;
  cfg.gpio_cfg.din=I2S_GPIO_UNUSED;
  cfg.gpio_cfg.invert_flags.mclk_inv=false;
  cfg.gpio_cfg.invert_flags.bclk_inv=false;
  cfg.gpio_cfg.invert_flags.ws_inv=false;

  e=i2s_channel_init_std_mode(tx1,&cfg);
  if(e!=ESP_OK) { Serial.printf("I2S1 TX init: %s\n",esp_err_to_name(e)); return false; }
  return i2s_channel_enable(tx1)==ESP_OK;
}
bool audioBegin() {
  if(!initI2S0()) return false;
  if(!initI2S1()) return false;
  running=true;
  return true;
}
bool audioIsRunning(){return running;}

static inline int32_t floatToI2S(float x) {
  int32_t s=(int32_t)(clampf(x,-0.999999f,0.999999f)*8388607.0f);
  return (int32_t)(s<<8); // 24-bit sample left-aligned in 32-bit slot
}
void audioProcess() {
  if(!running) return;
  size_t bytesRead=0;
  esp_err_t er=i2s_channel_read(rx0,rxBuf,sizeof(rxBuf),&bytesRead,portMAX_DELAY);
  if(er!=ESP_OK || bytesRead==0) return;
  size_t frames=bytesRead/(sizeof(int32_t)*2);
  if(frames>AUDIO_BLOCK_FRAMES) frames=AUDIO_BLOCK_FRAMES;

  for(size_t i=0;i<frames;i++) {
    // PCM1808 24-bit I2S in 32-bit slot, sign-extended after shift.
    float l=(float)(rxBuf[i*2]>>8)/8388608.0f;
    float r=(float)(rxBuf[i*2+1]>>8)/8388608.0f;
    float o[4];
    dspProcessFrame(l,r,o);
    txBuf0[i*2]=floatToI2S(o[0]);
    txBuf0[i*2+1]=floatToI2S(o[1]);
    txBuf1[i*2]=floatToI2S(o[2]);
    txBuf1[i*2+1]=floatToI2S(o[3]);
  }
  size_t written=0;
  i2s_channel_write(tx0,txBuf0,frames*2*sizeof(int32_t),&written,portMAX_DELAY);
  i2s_channel_write(tx1,txBuf1,frames*2*sizeof(int32_t),&written,portMAX_DELAY);
}
