#include <TFT_eSPI.h>

TFT_eSPI tft;
TFT_eSprite scene(&tft);

const int sceneHeight = 112;

const char *const ship[] = {
  "      /\\",
  "  ___/==\\___",
  " <___[==]___>",
  "     \\__/"
};

const char *const exhaust[] = {"..", "::", "**", "::"};

int starOffset = 0;
int frame = 0;

void setup() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);

  tft.setTextColor(TFT_GREEN, TFT_BLACK);
  tft.setTextSize(2);
  tft.drawCentreString("ASCII SPACEFLIGHT", tft.width() / 2, 28, 1);

  // Draw each frame in memory before sending it to the screen.
  scene.setColorDepth(8);
  scene.createSprite(tft.width(), sceneHeight);
}

void loop() {
  const int width = tft.width();
  const int bob[] = {0, 2, 4, 2, 0, -2, -4, -2};
  const int shipX = (width - 13 * 12) / 2;
  const int shipY = 24 + bob[frame];

  scene.fillSprite(TFT_BLACK);

  scene.setTextSize(1);
  scene.setTextColor(TFT_DARKGREY);
  for (int i = 0; i < 28; i++) {
    int x = (i * 73 + width - starOffset) % width;
    int y = (i * 31) % (sceneHeight - 8);
    scene.drawChar(i % 5 == 0 ? '+' : '.', x, y);
  }

  scene.setTextSize(2);
  scene.setTextColor(TFT_CYAN);
  for (int row = 0; row < 4; row++) {
    scene.drawString(ship[row], shipX, shipY + row * 16, 1);
  }

  scene.setTextColor(TFT_ORANGE);
  scene.drawString(exhaust[frame % 4], shipX + 6 * 12, shipY + 64, 1);

  scene.pushSprite(0, 70);

  starOffset = (starOffset + 3) % width;
  frame = (frame + 1) % 8;
  delay(65);
}