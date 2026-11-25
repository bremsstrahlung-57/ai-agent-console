// Display-only test. Shows steady red, green, blue, and white bars.
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>

#define TFT_CS 10
#define TFT_DC 8
#define TFT_RST 9

Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);

void setup() {
  Serial.begin(115200);
  SPI.begin(12, 13, 11, 10);  // SCK, MISO, MOSI, CS
  // Use a slow SPI clock to check for signal loss on jumper wires.
  tft.begin(1000000);  // 1 MHz
  tft.setRotation(0);
  int band = tft.width() / 4;
  tft.fillScreen(ILI9341_WHITE);
  tft.fillRect(0, 0, band, tft.height(), ILI9341_RED);
  tft.fillRect(band, 0, band, tft.height(), ILI9341_GREEN);
  tft.fillRect(band * 2, 0, band, tft.height(), ILI9341_BLUE);
  Serial.println("display color bars ready");
}

void loop() {}
