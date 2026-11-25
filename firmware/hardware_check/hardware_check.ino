#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <driver/i2s.h>

// Pin assignments match pin_map.md.
constexpr int TFT_CS = 10;
constexpr int TFT_DC = 8;
constexpr int TFT_RST = 9;
constexpr int ENC_CLK = 4;
constexpr int ENC_DT = 5;
constexpr int ENC_SW = 6;
constexpr int BTN_TALK = 7;
constexpr int BTN_BACK = 15;
constexpr int LED_PIN = 21;
constexpr int MIC_SCK = 16;
constexpr int MIC_WS = 17;
constexpr int MIC_SD = 18;

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

struct Button {
  const char *name;
  uint8_t pin;
  bool stableState;
  bool lastReading;
  unsigned long changedAt;
};

Button buttons[] = {
  {"Encoder switch", ENC_SW, HIGH, HIGH, 0},
  {"Talk button", BTN_TALK, HIGH, HIGH, 0},
  {"Back button", BTN_BACK, HIGH, HIGH, 0}
};

uint8_t previousEncoder = 0;
unsigned long lastLedChange = 0;
bool ledOn = false;
unsigned long lastMicReport = 0;
int32_t micSamples[256];

void startMicrophone() {
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX);
  config.sample_rate = 16000;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  config.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = 0;
  config.dma_buf_count = 4;
  config.dma_buf_len = 256;
  config.use_apll = false;
  config.tx_desc_auto_clear = false;
  config.fixed_mclk = 0;

  i2s_pin_config_t pins = {};
  pins.bck_io_num = MIC_SCK;
  pins.ws_io_num = MIC_WS;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = MIC_SD;

  esp_err_t result = i2s_driver_install(I2S_NUM_0, &config, 0, nullptr);
  if (result == ESP_OK) result = i2s_set_pin(I2S_NUM_0, &pins);
  if (result == ESP_OK) result = i2s_zero_dma_buffer(I2S_NUM_0);

  Serial.printf("Microphone I2S setup: %s (%d)\n",
                result == ESP_OK ? "OK" : "FAILED", result);
}

void drawScreen() {
  tft.fillScreen(ILI9341_BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(2);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(12, 12);
  tft.println("Hardware check");

  const uint16_t colors[] = {
    ILI9341_RED, ILI9341_GREEN, ILI9341_BLUE,
    ILI9341_YELLOW, ILI9341_CYAN, ILI9341_MAGENTA
  };
  for (int i = 0; i < 6; ++i) {
    int x = 12 + (i % 3) * 72;
    int y = 52 + (i / 3) * 45;
    tft.fillRect(x, y, 60, 32, colors[i]);
    tft.drawRect(x, y, 60, 32, ILI9341_WHITE);
  }

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_WHITE);
  tft.setCursor(12, 160);
  tft.println("Turn encoder: see Serial Monitor");
  tft.setCursor(12, 178);
  tft.println("Press each button: see Serial Monitor");
  tft.setCursor(12, 196);
  tft.println("LED should blink once per second");
  tft.setCursor(12, 214);
  tft.println("Tap near mic: watch mic peak in Serial");
}

void checkButtons() {
  const unsigned long now = millis();
  for (Button &button : buttons) {
    bool reading = digitalRead(button.pin);
    if (reading != button.lastReading) {
      button.lastReading = reading;
      button.changedAt = now;
    }
    if (reading != button.stableState && now - button.changedAt >= 30) {
      button.stableState = reading;
      if (button.stableState == LOW) {
        Serial.printf("BUTTON: %s pressed\n", button.name);
      }
    }
  }
}

void checkEncoder() {
  static const int8_t transitions[16] = {
    0, -1, 1, 0, 1, 0, 0, -1,
    -1, 0, 0, 1, 0, 1, -1, 0
  };
  static int8_t quarterSteps = 0;
  uint8_t current = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
  quarterSteps += transitions[(previousEncoder << 2) | current];
  previousEncoder = current;

  if (quarterSteps >= 4) {
    quarterSteps = 0;
    Serial.println("ENCODER: clockwise");
  } else if (quarterSteps <= -4) {
    quarterSteps = 0;
    Serial.println("ENCODER: counter-clockwise");
  }
}

void checkMicrophone() {
  size_t bytesRead = 0;
  esp_err_t result = i2s_read(I2S_NUM_0, micSamples, sizeof(micSamples),
                              &bytesRead, 0);
  if (result != ESP_OK || bytesRead == 0) return;

  size_t sampleCount = bytesRead / sizeof(micSamples[0]);
  int32_t peak = 0;
  uint64_t sum = 0;
  for (size_t i = 0; i < sampleCount; ++i) {
    // INMP441 audio is 24-bit data in a 32-bit I2S slot.
    int32_t sample = micSamples[i] >> 8;
    int32_t magnitude = sample < 0 ? -sample : sample;
    if (magnitude > peak) peak = magnitude;
    sum += static_cast<uint64_t>(magnitude);
  }

  if (millis() - lastMicReport >= 500) {
    lastMicReport = millis();
    uint32_t average = sampleCount ? sum / sampleCount : 0;
    Serial.printf("MIC: peak=%ld average=%lu (speak or tap near mic)\n",
                  static_cast<long>(peak), static_cast<unsigned long>(average));
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nESP32-S3 component check");

  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  for (Button &button : buttons) pinMode(button.pin, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  previousEncoder = (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);

  SPI.begin(12, 13, 11, TFT_CS);
  tft.begin();
  tft.setRotation(0);
  drawScreen();
  Serial.println("TFT initialized; check for color bars and text on screen.");

  startMicrophone();
}

void loop() {
  checkEncoder();
  checkButtons();
  checkMicrophone();

  if (millis() - lastLedChange >= 500) {
    lastLedChange = millis();
    ledOn = !ledOn;
    digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
  }
}
