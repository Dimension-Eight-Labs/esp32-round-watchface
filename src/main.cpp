#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <time.h>
#include <math.h>
#include "watchface.h"

#define WIFI_SSID "yourssid" // replace with your Wi-Fi SSID
#define WIFI_PASS "yourpassword"

#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4
#define TFT_SCK  18
#define TFT_MOSI 23

#define CX 120
#define CY 120

const uint16_t LUME   = 0xE73C; // warm off-white
const uint16_t SECOND = RED;
const uint16_t HUB    = 0x39E7;

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, -1);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true);

void drawHand(float deg, int len, int tail, uint16_t color, int width) {
  float rad = (deg - 90) * DEG_TO_RAD;

  int x1 = CX - cos(rad) * tail;
  int y1 = CY - sin(rad) * tail;
  int x2 = CX + cos(rad) * len;
  int y2 = CY + sin(rad) * len;

  for (int i = -width; i <= width; i++) {
    gfx->drawLine(x1 + i, y1, x2 + i, y2, color);
    gfx->drawLine(x1, y1 + i, x2, y2 + i, color);
  }
}

// void drawClockHands() {
//   struct tm now;
//   if (!getLocalTime(&now)) return;

//   uint32_t ms = millis() % 1000;

//   // 8-beat mechanical style second hand
//   float beat = floor(ms / 125.0f) / 8.0f;

//   float sec = now.tm_sec + beat;
//   float min = now.tm_min + sec / 60.0f;
//   float hour = (now.tm_hour % 12) + min / 60.0f;

//   float secondDeg = sec * 6.0f;
//   float minuteDeg = min * 6.0f;
//   float hourDeg = hour * 30.0f;

//   gfx->draw16bitRGBBitmap(0, 0, watchface, 240, 240);

//   drawHand(hourDeg,   48, 8,  LUME,   4);
//   drawHand(minuteDeg, 74, 10, LUME,   3);
//   drawHand(secondDeg, 88, 18, SECOND, 0);

//   gfx->fillCircle(CX, CY, 8, HUB);
//   gfx->drawCircle(CX, CY, 8, LUME);
//   gfx->fillCircle(CX, CY, 3, SECOND);
// }

void drawClockHands() {
  uint32_t ms = millis();

  float sec = ((ms / 125) % 480) / 8.0f; // 8 beats/sec, 60 sec loop
  float min = 10 + sec / 60.0f;
  float hour = 10 + min / 60.0f;

  float secondDeg = sec * 6.0f;
  float minuteDeg = min * 6.0f;
  float hourDeg = hour * 30.0f;

  gfx->draw16bitRGBBitmap(0, 0, watchface, 240, 240);

  drawHand(hourDeg,   48, 8,  LUME,   4);
  drawHand(minuteDeg, 74, 10, LUME,   3);
  drawHand(secondDeg, 88, 18, SECOND, 0);

  gfx->fillCircle(CX, CY, 8, HUB);
  gfx->drawCircle(CX, CY, 8, LUME);
  gfx->fillCircle(CX, CY, 3, SECOND);
}

void connectWifiAndTime() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
  }

  // Eastern time with DST
  configTzTime("EST5EDT,M3.2.0/2,M11.1.0/2", "pool.ntp.org", "time.nist.gov");

  struct tm now;
  while (!getLocalTime(&now)) {
    delay(250);
  }
}

void setup() {
  Serial.begin(115200);

  gfx->begin();
  gfx->draw16bitRGBBitmap(0, 0, watchface, 240, 240);

//   connectWifiAndTime();
}

void loop() {
  static uint32_t last = 0;

  if (millis() - last >= 125) {
    last = millis();
    drawClockHands();
  }
}