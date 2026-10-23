#include <driver/i2s.h>

// Define I2S connections
#define I2S_WS 25
#define I2S_SD 32
#define I2S_SCK 33

// I2S port configuration
#define I2S_PORT I2S_NUM_0

// Define input buffer length
#define bufferLen 64
int16_t sBuffer[bufferLen];

void i2s_install() {
  // Set up I2S Processor configuration
  const i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 44100,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  // Configure the I2S driver and pins
  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);
}

void i2s_setpin() {
  // Set I2S pin configuration
  const i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_set_pin(I2S_PORT, &pin_config);
}

void setup() {
  Serial.begin(115200);
  Serial.println("Initializing I2S...");

  // Setup I2S
  i2s_install();
  i2s_setpin();
  i2s_start(I2S_PORT);
  
  delay(500);
}

void loop() {
  size_t bytesIn = 0;
  
  // Read data from the I2S peripheral
  esp_err_t result = i2s_read(I2S_PORT, &sBuffer, sizeof(sBuffer), &bytesIn, portMAX_DELAY);
  
  if (result == ESP_OK) {
    // Read the first sample in the buffer and print to Serial Plotter
    int16_t samples_read = bytesIn / 2;
    if (samples_read > 0) {
      Serial.println(sBuffer[0]); 
    }
  }
}
