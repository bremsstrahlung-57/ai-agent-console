// Receives mono PCM from pc_mp3_player.py and plays it through a MAX98357A.
// Requires Arduino-ESP32 core 3.x (ESP_I2S.h).
#include <ESP_I2S.h>
#include <string.h>

const int PIN_I2S_BCLK = 16;
const int PIN_I2S_LRC = 17;
const int PIN_I2S_DIN = 18;

const int PIN_ENC_CLK = 1;
const int PIN_ENC_DT = 2;
const int PIN_ENC_SW = 14;

const uint32_t SAMPLE_RATE = 22050;
const size_t FRAMES_PER_CHUNK = 512;
const size_t PCM_BYTES_PER_CHUNK = FRAMES_PER_CHUNK * sizeof(int16_t);

I2SClass audio;
int16_t monoBuffer[FRAMES_PER_CHUNK];
int16_t stereoBuffer[FRAMES_PER_CHUNK * 2];

uint8_t volumePercent = 50;
bool playing = true;
int lastEncoderClock = HIGH;
uint32_t lastEncoderStepAt = 0;
volatile bool pauseButtonPending = false;
uint32_t lastPauseToggleAt = 0;

void IRAM_ATTR onPauseButtonPress() {
  pauseButtonPending = true;
}

void updateControls() {
  const uint32_t now = millis();
  const int encoderClock = digitalRead(PIN_ENC_CLK);

  if (lastEncoderClock == HIGH && encoderClock == LOW && now - lastEncoderStepAt >= 3) {
    lastEncoderStepAt = now;
    if (digitalRead(PIN_ENC_DT) == HIGH) {
      if (volumePercent < 100) volumePercent = min(100, volumePercent + 5);
    } else if (volumePercent > 0) {
      volumePercent = (volumePercent >= 5) ? volumePercent - 5 : 0;
    }
    Serial.printf("CTRL:VOLUME:%u\n", (unsigned)volumePercent);
  }
  lastEncoderClock = encoderClock;

  noInterrupts();
  const bool pausePressed = pauseButtonPending;
  pauseButtonPending = false;
  interrupts();
  if (pausePressed && now - lastPauseToggleAt >= 200) {
    lastPauseToggleAt = now;
    playing = !playing;
    if (!playing) {
      memset(stereoBuffer, 0, sizeof(stereoBuffer));
      audio.write(stereoBuffer, sizeof(stereoBuffer));
    }
    Serial.println(playing ? "CTRL:PLAY" : "CTRL:PAUSE");
  }
}

void playPcmChunk() {
  for (size_t i = 0; i < FRAMES_PER_CHUNK; ++i) {
    const int32_t sample = (int32_t)monoBuffer[i] * volumePercent / 100;
    stereoBuffer[i * 2] = (int16_t)sample;
    stereoBuffer[i * 2 + 1] = (int16_t)sample;
  }
  audio.write(stereoBuffer, sizeof(stereoBuffer));
}

void setup() {
  Serial.begin(921600);
  Serial.setTimeout(30);

  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT_PULLUP);
  lastEncoderClock = digitalRead(PIN_ENC_CLK);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_SW), onPauseButtonPress, FALLING);

  audio.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN);
  if (!audio.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    Serial.println("ERR:I2S");
    while (true) delay(1000);
  }

  Serial.println("READY");
}

void loop() {
  updateControls();
  if (playing && Serial.available() >= (int)PCM_BYTES_PER_CHUNK) {
    const size_t received = Serial.readBytes((char *)monoBuffer, PCM_BYTES_PER_CHUNK);
    if (received == PCM_BYTES_PER_CHUNK) playPcmChunk();
  }
}
