#include <Arduino.h>
#include <WiFi.h>
#include <driver/i2s.h>
#include "audio_data.h"

// --- WIFI SETTINGS ---
const char* WIFI_SSID = "jis";
const char* WIFI_PASS = "jak333.";

// Built-in LED on standard ESP32 is GPIO 2
#define LED_PIN 2

WiFiServer server(5005);
WiFiClient pythonClient;

// INMP441 Microphone on I2S_NUM_0 (RX)
#define MIC_WS        25
#define MIC_SD        32
#define MIC_SCK       33
#define I2S_MIC_PORT  I2S_NUM_0

// Speaker Amplifier / DAC on I2S_NUM_1 (TX)
#define SPK_BCLK      26
#define SPK_LRC       27
#define SPK_DOUT      22
#define I2S_SPK_PORT  I2S_NUM_1

#define MIC_BUF_LEN   512
int16_t sBuffer[MIC_BUF_LEN];

bool micInstalled = false;
bool spkInstalled = false;

void installMic() {
  if (micInstalled) return;

  const i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 4,
    .dma_buf_len = MIC_BUF_LEN,
    .use_apll = false,
    .tx_desc_auto_clear = false,
    .fixed_mclk = 0
  };

  const i2s_pin_config_t pin_config = {
    .bck_io_num = MIC_SCK,
    .ws_io_num = MIC_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = MIC_SD
  };

  i2s_driver_install(I2S_MIC_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_MIC_PORT, &pin_config);
  i2s_zero_dma_buffer(I2S_MIC_PORT);
  i2s_start(I2S_MIC_PORT);
  micInstalled = true;
}

void uninstallMic() {
  if (!micInstalled) return;
  i2s_stop(I2S_MIC_PORT);
  i2s_driver_uninstall(I2S_MIC_PORT);
  micInstalled = false;
}

void installSpeaker() {
  if (spkInstalled) return;

  const i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = AUDIO_SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  const i2s_pin_config_t pin_config = {
    .bck_io_num = SPK_BCLK,
    .ws_io_num = SPK_LRC,
    .data_out_num = SPK_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  i2s_driver_install(I2S_SPK_PORT, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_SPK_PORT, &pin_config);
  i2s_zero_dma_buffer(I2S_SPK_PORT);
  i2s_start(I2S_SPK_PORT);
  spkInstalled = true;
}

void uninstallSpeaker() {
  if (!spkInstalled) return;
  i2s_stop(I2S_SPK_PORT);
  i2s_driver_uninstall(I2S_SPK_PORT);
  spkInstalled = false;
}

void playCustomAudio() {
  size_t bytes_written = 0;
  int16_t buffer[64];

  uninstallMic();
  installSpeaker();

  for (int i = 0; i < AUDIO_LENGTH; i += 32) {
    int chunk = min(32, AUDIO_LENGTH - i);

    for (int j = 0; j < chunk; j++) {
      int16_t sample = (int16_t)pgm_read_word(&custom_audio[i + j]);
      buffer[j * 2]     = sample;
      buffer[j * 2 + 1] = sample;
    }

    i2s_write(I2S_SPK_PORT, buffer, chunk * 4, &bytes_written, portMAX_DELAY);
  }

  uninstallSpeaker();
  installMic();
}

void setup() {
  Serial.begin(115200);
  delay(200);

  // Initialize Pin 2 (Built-in LED) as OUTPUT and start OFF
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("\n==================================");
  Serial.print("ESP32 IP ADDRESS: ");
  Serial.println(WiFi.localIP());
  Serial.println("==================================");

  playCustomAudio(); // Startup test sound
  server.begin();
  installMic();
}

void loop() {
  if (server.hasClient()) {
    if (pythonClient) pythonClient.stop();
    pythonClient = server.available();
    pythonClient.setNoDelay(true);
    Serial.println("Python client connected!");
  }

  if (pythonClient && pythonClient.connected()) {
    // 1. Stream audio to Python
    size_t bytesIn = 0;
    esp_err_t result = i2s_read(I2S_MIC_PORT, sBuffer, sizeof(sBuffer), &bytesIn, pdMS_TO_TICKS(20));

    if (result == ESP_OK && bytesIn > 0) {
      pythonClient.write((uint8_t*)sBuffer, bytesIn);
    }

    // 2. Execute commands sent from Python
    if (pythonClient.available()) {
      String cmd = pythonClient.readStringUntil('\n');
      cmd.trim();

      if (cmd == "HELLO") {
        Serial.println("Heard 'hello' -> Pin 2 ON + Playing reply");
        digitalWrite(LED_PIN, HIGH); // Turn ON Built-in LED / Pin 2
        playCustomAudio();

        while (pythonClient.available()) pythonClient.read();
      } 
      else if (cmd == "BYE") {
        Serial.println("Heard 'bye' -> Pin 2 OFF");
        digitalWrite(LED_PIN, LOW);  // Turn OFF Built-in LED / Pin 2
      }
    }
  }
}
