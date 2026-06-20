#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include "watchface.h"

#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4
#define TFT_SCK  18
#define TFT_MOSI 23

#define CX 120
#define CY 120

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, -1);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true);

void drawBackground() {
    gfx->draw16bitRGBBitmap(0, 0, watchface, 240, 240);
}

void drawPulse(int frame) {
  int r = 5 + (frame % 12);

  gfx->fillCircle(CX, CY, 20, BLACK);
  gfx->drawCircle(CX, CY, r, CYAN);
  gfx->drawCircle(CX, CY, r + 6, BLUE);
  gfx->fillCircle(CX, CY, 4, GREEN);
}

void drawStatus(int frame) {
  gfx->fillRect(74, 205, 92, 18, BLACK);

  gfx->setTextSize(2);
  gfx->setTextColor((frame / 10) % 2 ? GREEN : CYAN);
  gfx->setCursor(82, 207);
  gfx->print("ONLINE");
}

void setup() {
  Serial.begin(115200);
  gfx->begin();

  drawBackground();
}

void loop() {
  static int frame = 0;

  if (frame % 80 == 0) {
    drawBackground();
  }

  drawPulse(frame);
  drawStatus(frame);

  frame++;
  delay(45);
}