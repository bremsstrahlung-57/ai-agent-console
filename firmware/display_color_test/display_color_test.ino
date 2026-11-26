#include <TFT_eSPI.h>

TFT_eSPI tft;

void setup() {
  tft.init();
  tft.setRotation(1);
}

void loop() {
  tft.fillScreen(TFT_RED);
  delay(700);

  tft.fillScreen(TFT_GREEN);
  delay(700);

  tft.fillScreen(TFT_BLUE);
  delay(700);

  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.print("ESP32-S3 TFT OK");
  delay(2000);
}
