#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <time.h>
#include <math.h>
#include <pgmspace.h>

#include "secrets.h"
#include "watchface.h"

#define TFT_CS   5
#define TFT_DC   2
#define TFT_RST  4
#define TFT_SCK  18
#define TFT_MOSI 23

#define CX 120
#define CY 120

const uint16_t LUME      = 0xE6D7;
const uint16_t LUME_EDGE = 0xBDB0;
const uint16_t SECOND    = 0x8A24;
const uint16_t HUB_OUTER = 0xD6B4;
const uint16_t HUB_INNER = 0x8A24;

const uint32_t NTP_REFRESH_MS = 3600000UL; // 1 hour

Arduino_DataBus *bus = new Arduino_ESP32SPI(TFT_DC, TFT_CS, TFT_SCK, TFT_MOSI, -1);
Arduino_GFX *gfx = new Arduino_GC9A01(bus, TFT_RST, 0, true);

bool timeReady = false;
bool haveOldSecond = false;

time_t baseEpoch = 0;
uint32_t baseMillis = 0;
uint32_t lastNtpRefresh = 0;

float oldSecondDeg = 0;
int lastMinute = -1;
int lastQuarterMinute = -1;

uint16_t bgPixel(int x, int y) {
  if (x < 0 || x >= 240 || y < 0 || y >= 240) return BLACK;
  return pgm_read_word(&watchface[y * 240 + x]);
}

void restoreDot(int x, int y, int r) {
  for (int yy = -r; yy <= r; yy++) {
    for (int xx = -r; xx <= r; xx++) {
      if (xx * xx + yy * yy <= r * r) {
        int px = x + xx;
        int py = y + yy;
        gfx->drawPixel(px, py, bgPixel(px, py));
      }
    }
  }
}

void restoreLine(int x0, int y0, int x1, int y1, int r) {
  int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
  int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;

  while (true) {
    restoreDot(x0, y0, r);
    if (x0 == x1 && y0 == y1) break;

    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}

void drawWatchHand(float deg, int len, int tail, int halfWidth, uint16_t fill, uint16_t edge) {
  float rad = (deg - 90.0f) * DEG_TO_RAD;
  float ux = cos(rad), uy = sin(rad);
  float px = -uy, py = ux;

  int tipX = CX + ux * len;
  int tipY = CY + uy * len;
  int baseX = CX - ux * tail;
  int baseY = CY - uy * tail;

  int leftX  = CX + px * halfWidth;
  int leftY  = CY + py * halfWidth;
  int rightX = CX - px * halfWidth;
  int rightY = CY - py * halfWidth;

  gfx->fillTriangle(tipX, tipY, leftX, leftY, rightX, rightY, fill);
  gfx->fillTriangle(baseX, baseY, leftX, leftY, rightX, rightY, fill);

  gfx->drawLine(tipX, tipY, leftX, leftY, edge);
  gfx->drawLine(tipX, tipY, rightX, rightY, edge);
  gfx->drawLine(baseX, baseY, leftX, leftY, edge);
  gfx->drawLine(baseX, baseY, rightX, rightY, edge);
}

void secondGeometry(float deg, int &tailX, int &tailY, int &tipX, int &tipY) {
  float rad = (deg - 90.0f) * DEG_TO_RAD;

  tipX  = CX + cos(rad) * 88;
  tipY  = CY + sin(rad) * 88;
  tailX = CX - cos(rad) * 24;
  tailY = CY - sin(rad) * 24;
}

void eraseSecondHand(float deg) {
  int tailX, tailY, tipX, tipY;
  secondGeometry(deg, tailX, tailY, tipX, tipY);
  restoreLine(tailX, tailY, tipX, tipY, 1);
}

void drawSecondHand(float deg) {
  int tailX, tailY, tipX, tipY;
  secondGeometry(deg, tailX, tailY, tipX, tipY);
  gfx->drawLine(tailX, tailY, tipX, tipY, SECOND);
}

void drawHub() {
  gfx->fillCircle(CX, CY, 8, HUB_OUTER);
  gfx->drawCircle(CX, CY, 8, LUME_EDGE);
  gfx->fillCircle(CX, CY, 3, HUB_INNER);
}

bool syncNtp() {
  if (WiFi.status() != WL_CONNECTED) return false;

  configTzTime("EST5EDT,M3.2.0/2,M11.1.0/2", "pool.ntp.org", "time.nist.gov");

  struct tm now;
  if (!getLocalTime(&now, 5000)) return false;

  time(&baseEpoch);
  Serial.printf("Epoch: %ld\n", baseEpoch);
  baseMillis = millis();
  lastNtpRefresh = millis();
  timeReady = true;

  Serial.println("NTP synced.");
  return true;
}

time_t currentEpoch() {
  if (!timeReady) return 0;
  return baseEpoch + ((millis() - baseMillis) / 1000);
}

void getAngles(float &hourDeg, float &minuteDeg, float &secondDeg, int &minuteNow) {
  if (timeReady) {
    uint32_t elapsedMs = millis() - baseMillis;

    time_t epoch = baseEpoch + (elapsedMs / 1000);

    struct tm now;
    localtime_r(&epoch, &now);

    uint32_t msIntoSecond = elapsedMs % 1000;
    float beat = floor(msIntoSecond / 125.0f) / 8.0f;

    float sec = now.tm_sec + beat;
    float min = now.tm_min + sec / 60.0f;
    float hour = (now.tm_hour % 12) + min / 60.0f;

    secondDeg = sec * 6.0f;
    minuteDeg = min * 6.0f;
    hourDeg = hour * 30.0f;
    minuteNow = now.tm_min;
    return;
  }

  uint32_t ms = millis();
  float sec = ((ms / 125) % 480) / 8.0f;
  float min = 10 + sec / 60.0f;
  float hour = 10 + min / 60.0f;

  secondDeg = sec * 6.0f;
  minuteDeg = min * 6.0f;
  hourDeg = hour * 30.0f;
  minuteNow = (int)min;
}

void drawHourMinute(float hourDeg, float minuteDeg) {
  drawWatchHand(hourDeg,   48, 10, 7, LUME, LUME_EDGE);
  drawWatchHand(minuteDeg, 74, 12, 5, LUME, LUME_EDGE);
}

void fullRedraw(float hourDeg, float minuteDeg, float secondDeg) {
  gfx->draw16bitRGBBitmap(0, 0, watchface, 240, 240);
  drawHourMinute(hourDeg, minuteDeg);
  drawSecondHand(secondDeg);
  drawHub();

  oldSecondDeg = secondDeg;
  haveOldSecond = true;
}

void updateSecondOnly(float hourDeg, float minuteDeg, float secondDeg) {
  if (haveOldSecond) eraseSecondHand(oldSecondDeg);

  drawHourMinute(hourDeg, minuteDeg);
  drawSecondHand(secondDeg);
  drawHub();

  oldSecondDeg = secondDeg;
  haveOldSecond = true;
}

void connectWifi() {
  Serial.println("Connecting WiFi...");
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 12000) {
    delay(250);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi connected.");
  } else {
    Serial.printf("WiFi failed, status=%d\n", WiFi.status());
  }
}

void maybeRefreshNtp() {
  static uint32_t lastRetry = 0;
  int lastQuarterMinute = -1;

  if (!timeReady) {
    if (millis() - lastRetry >= 10000UL) {
      lastRetry = millis();
      Serial.println("Retrying NTP...");
      if (syncNtp()) {
        float h, m, s;
        int minuteNow;
        getAngles(h, m, s, minuteNow);
        fullRedraw(h, m, s);
        lastMinute = minuteNow;
      }
    }
    return;
  }

  if (millis() - lastNtpRefresh >= NTP_REFRESH_MS) {
    Serial.println("Hourly NTP refresh...");
    syncNtp();
  }
}

void setup() {
  Serial.begin(115200);

  gfx->begin(40000000);

  float h, m, s;
  int minuteNow;
  getAngles(h, m, s, minuteNow);
  fullRedraw(h, m, s);

  lastMinute = minuteNow;
  lastQuarterMinute = (minuteNow * 4) + ((int)(s / 90.0f));

  connectWifi();
  syncNtp();

  getAngles(h, m, s, minuteNow);
  fullRedraw(h, m, s);
  lastMinute = minuteNow;
  lastQuarterMinute = (minuteNow * 4) + ((int)(s / 90.0f));
}

void loop() {
  static uint32_t lastBeat = 0;

  maybeRefreshNtp();

  if (millis() - lastBeat >= 125) {
    lastBeat += 125;

    float h, m, s;
    int minuteNow;
    getAngles(h, m, s, minuteNow);

    int quarterMinute = (minuteNow * 4) + ((int)(s / 90.0f));

    if (quarterMinute != lastQuarterMinute) {
    fullRedraw(h, m, s);
    lastQuarterMinute = quarterMinute;
    lastMinute = minuteNow;
    } else {
    updateSecondOnly(h, m, s);
    }

    // if (minuteNow != lastMinute) {
    //   fullRedraw(h, m, s);
    //   lastMinute = minuteNow;
    // } else {
    //   updateSecondOnly(h, m, s);
    // }
  }
}