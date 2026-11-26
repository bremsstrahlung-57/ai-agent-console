#include <TFT_eSPI.h>

constexpr uint8_t ENC_CLK = 4;
constexpr uint8_t ENC_DT = 5;
constexpr uint8_t ENC_SW = 14;
constexpr uint32_t SWITCH_DEBOUNCE_MS = 25;
constexpr int VALUE_X = 136;
constexpr int COUNT_Y = 66;
constexpr int TURN_Y = 102;
constexpr int SWITCH_Y = 138;

TFT_eSPI tft;
uint8_t encoderState = 0;
int8_t encoderTransitions = 0;
long count = 0;
int8_t lastTurn = 0;
bool switchSample = false;
bool switchPressed = false;
uint32_t switchChangedAt = 0;

uint8_t readEncoderPins() {
  return (digitalRead(ENC_CLK) << 1) | digitalRead(ENC_DT);
}

int8_t readEncoderStep() {
  static const int8_t transitions[16] = {
    0, -1, 1, 0,
    1, 0, 0, -1,
    -1, 0, 0, 1,
    0, 1, -1, 0
  };
  const uint8_t state = readEncoderPins();
  if ((encoderState ^ state) == 3) {
    encoderTransitions = 0;
  } else {
    encoderTransitions += transitions[(encoderState << 2) | state];
  }
  encoderState = state;

  // Count four valid transitions as one turn step.
  if (encoderTransitions == 4 || encoderTransitions == -4) {
    const int8_t step = encoderTransitions / 4;
    encoderTransitions = 0;
    return step;
  }
  return 0;
}

void setup() {
  pinMode(ENC_CLK, INPUT_PULLUP);
  pinMode(ENC_DT, INPUT_PULLUP);
  pinMode(ENC_SW, INPUT_PULLUP);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("Rotary encoder test", 16, 16);
  tft.drawString("Count", 16, COUNT_Y);
  tft.drawString("Last turn", 16, TURN_Y);
  tft.drawString("Switch", 16, SWITCH_Y);
  tft.drawString("Turn and press the knob.", 16, 190);

  encoderState = readEncoderPins();
  switchPressed = digitalRead(ENC_SW) == LOW;
  switchSample = switchPressed;
  tft.setTextPadding(168);
  tft.drawNumber(count, VALUE_X, COUNT_Y);
  tft.drawString("--", VALUE_X, TURN_Y);
  tft.drawString(switchPressed ? "Pressed" : "Released", VALUE_X, SWITCH_Y);
}

void loop() {
  const int8_t step = readEncoderStep();
  if (step != 0) {
    count += step;
    tft.drawNumber(count, VALUE_X, COUNT_Y);
    if (step != lastTurn) {
      lastTurn = step;
      tft.drawString(step > 0 ? "Increasing" : "Decreasing", VALUE_X, TURN_Y);
    }
  }

  const bool pressed = digitalRead(ENC_SW) == LOW;
  const uint32_t now = millis();
  if (pressed != switchSample) {
    switchSample = pressed;
    switchChangedAt = now;
  }
  if (switchSample != switchPressed && now - switchChangedAt >= SWITCH_DEBOUNCE_MS) {
    switchPressed = switchSample;
    tft.drawString(switchPressed ? "Pressed" : "Released", VALUE_X, SWITCH_Y);
  }
}
