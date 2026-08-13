#include "audioHandler.h"
#include "config.h"
#include <driver/i2s.h>


static void setupMicI2S() {
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_I2S_MSB,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 256,
        .use_apll = false
    };


    i2s_pin_config_t pin_config = { 
        .bck_io_num = I2C_MIC_SCK_PIN,
        .ws_io_num = I2S_MIC_WS,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = I2C_MIC_SD_PIN
    };

    i2s_driver_install(I2S_MIC_PORT,  &i2s_config, 0, NULL);
    i2s_set_pin(I2S_MIC_PORT, &pin_config);
}



static void setupSpeakerI2S() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 256,
    .use_apll = false
  };




  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SPK_BCLK_PIN,
    .ws_io_num = I2S_SPK_LRC_PIN,
    .data_out_num = I2S_SPK_DIN_PIN,
    .data_in_num = I2S_PIN_NO_CHANGE
  };
 
  i2s_driver_install(I2S_SPK_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_SPK_PORT, &pin_config);
}
 
void audioInit() {
  setupMicI2S();
  setupSpeakerI2S();
}
 
uint8_t* recordAudio(size_t* outLength) {
  uint8_t* buffer = (uint8_t*)malloc(RECORD_BUFFER_SIZE);
  if (!buffer) {
    Serial.println("Failed to allocate audio buffer");
    *outLength = 0;
    return nullptr;
  }
 
  size_t bytesRead = 0;
  size_t totalRead = 0;
  Serial.println("Recording...");
 
  while (totalRead < RECORD_BUFFER_SIZE) {
    i2s_read(I2S_MIC_PORT, buffer + totalRead,
              RECORD_BUFFER_SIZE - totalRead, &bytesRead, portMAX_DELAY);
    totalRead += bytesRead;
  }
 
  Serial.println("Recording done");
  *outLength = totalRead;
  return buffer;
}
 
void playAudio(const uint8_t* data, size_t length) {
  size_t bytesWritten = 0;
  i2s_write(I2S_SPK_PORT, data, length, &bytesWritten, portMAX_DELAY);
}