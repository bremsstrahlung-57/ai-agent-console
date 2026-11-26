#include <TFT_eSPI.h>

constexpr uint8_t ENC_CLK = 4;
constexpr uint8_t ENC_DT = 5;
constexpr uint8_t ENC_SW = 14;
constexpr uint8_t ACTION_PIN = 16;
constexpr uint8_t BACK_PIN = 15;
constexpr uint8_t LED_PIN = 21;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 25;
constexpr uint32_t LED_TOGGLE_MS = 500;
constexpr int VALUE_X = 152;
constexpr int ENCODER_Y = 54;
constexpr int LED_Y = 174;

struct Button {
  uint8_t pin;
  const char* label;
  int row;
  bool samplePressed;
  bool pressed;
  uint32_t sampleChangedAt;
};

TFT_eSPI tft;
Button buttons[] = {
  {ENC_SW, "Knob press", 84, false, false, 0},
  {ACTION_PIN, "Action", 114, false, false, 0},
  {BACK_PIN, "Back", 144, false, false, 0}
};
uint8_t encoderState = 0;
int8_t encoderTransitions = 0;
long encoderCount = 0;
bool ledOn = false;
uint32_t ledChangedAt = 0;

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
  for (Button& button : buttons) {
    pinMode(button.pin, INPUT_PULLUP);
    button.pressed = digitalRead(button.pin) == LOW;
    button.samplePressed = button.pressed;
  }
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawString("Console hardware test", 16, 16);
  tft.drawString("Encoder", 16, ENCODER_Y);
  for (const Button& button : buttons) {
    tft.drawString(button.label, 16, button.row);
  }
  tft.drawString("Status LED", 16, LED_Y);
  tft.fillRect(16, 208, 72, 16, TFT_RED);
  tft.fillRect(88, 208, 72, 16, TFT_GREEN);
  tft.fillRect(160, 208, 72, 16, TFT_BLUE);
  tft.fillRect(232, 208, 72, 16, TFT_WHITE);

  tft.setTextPadding(152);
  tft.drawNumber(encoderCount, VALUE_X, ENCODER_Y);
  for (const Button& button : buttons) {
    tft.drawString(button.pressed ? "Pressed" : "Released", VALUE_X, button.row);
  }
  tft.drawString("OFF", VALUE_X, LED_Y);
  encoderState = readEncoderPins();
  ledChangedAt = millis();
}

void loop() {
  const int8_t step = readEncoderStep();
  if (step != 0) {
    encoderCount += step;
    tft.drawNumber(encoderCount, VALUE_X, ENCODER_Y);
  }

  const uint32_t now = millis();
  for (Button& button : buttons) {
    const bool pressed = digitalRead(button.pin) == LOW;
    if (pressed != button.samplePressed) {
      button.samplePressed = pressed;
      button.sampleChangedAt = now;
    }
    if (button.samplePressed != button.pressed && now - button.sampleChangedAt >= BUTTON_DEBOUNCE_MS) {
      button.pressed = button.samplePressed;
      tft.drawString(button.pressed ? "Pressed" : "Released", VALUE_X, button.row);
    }
  }

  if (now - ledChangedAt >= LED_TOGGLE_MS) {
    ledChangedAt = now;
    ledOn = !ledOn;
    digitalWrite(LED_PIN, ledOn ? HIGH : LOW);
    tft.drawString(ledOn ? "ON" : "OFF", VALUE_X, LED_Y);
  }
}
