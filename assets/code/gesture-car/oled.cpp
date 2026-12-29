#include "oled.h"

OLEDDisplay::OLEDDisplay()
  : _display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET) {
}

bool OLEDDisplay::begin() {
  if (!_display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    return false;
  }
  _display.clearDisplay();
  _display.setTextColor(SSD1306_WHITE);

  _display.setTextSize(1);
  _display.setCursor(0, 0);
  _display.print(F("DHT11 Sensor"));
  _display.display();

  return true;
}

void OLEDDisplay::clear() {
  _display.clearDisplay();
}

void OLEDDisplay::display() {
  _display.display();
}

void OLEDDisplay::drawText(int x, int y, int size, const char* text) {
  _display.setTextSize(size);
  _display.setCursor(x, y);
  _display.print(text);
}

void OLEDDisplay::drawCenterText(int y, int size, const char* text) {
  _display.setTextSize(size);
  int16_t x1, y1;
  uint16_t w, h;
  _display.getTextBounds(text, 0, 0, &x1, &y1, &w, &h);
  int x = (SCREEN_WIDTH - w) / 2;
  _display.setCursor(x, y);
  _display.print(text);
}

void OLEDDisplay::drawLine(int x0, int y0, int x1, int y1) {
  _display.drawLine(x0, y0, x1, y1, SSD1306_WHITE);
}

void OLEDDisplay::drawRect(int x, int y, int w, int h) {
  _display.drawRect(x, y, w, h, SSD1306_WHITE);
}

void OLEDDisplay::drawCircle(int x, int y, int r) {
  _display.drawCircle(x, y, r, SSD1306_WHITE);
}

void OLEDDisplay::showWelcome(const char* line1, const char* line2) {
  _display.clearDisplay();
  drawCenterText(10, 2, line1);
  if (line2 != nullptr) {
    drawCenterText(35, 1, line2);
  }
  _display.display();
}

void OLEDDisplay::showTempHumidity(float temp, float humidity) {
  _display.clearDisplay();

  _display.setTextSize(1);
  _display.setCursor(0, 0);
  _display.print(F("=== DHT11 Sensor ==="));

  drawLine(0, 12, SCREEN_WIDTH, 12);

  _display.setTextSize(2);
  _display.setCursor(10, 22);
  _display.print(F("T:"));
  _display.print(temp, 1);
  _display.print(F("C"));

  _display.setTextSize(2);
  _display.setCursor(10, 44);
  _display.print(F("H:"));
  _display.print(humidity, 1);
  _display.print(F("%"));

  _display.display();
}

void OLEDDisplay::showAll(float temp, float humidity, float distance) {
  _display.clearDisplay();

  _display.setTextSize(2);

  _display.setCursor(0, 0);
  _display.print(F("T:"));
  _display.print(temp, 1);
  _display.print(F("C"));

  _display.setCursor(0, 22);
  _display.print(F("H:"));
  _display.print(humidity, 1);
  _display.print(F("%"));

  _display.setCursor(0, 44);
  _display.print(F("D:"));
  _display.print(distance, 1);
  _display.print(F("cm"));

  _display.display();
}

Adafruit_SSD1306& OLEDDisplay::getDisplay() {
  return _display;
}

void OLEDDisplay::showStatus(const char* action) {
  _display.clearDisplay();
  drawCenterText(20, 3, action);
  _display.display();
}

void OLEDDisplay::showAction(const char* action, float temp, float humidity, float distance) {
  _display.clearDisplay();

  _display.setTextSize(1);
  _display.setCursor(0, 0);
  _display.print(F("Status: "));
  _display.print(action);

  drawLine(0, 11, SCREEN_WIDTH, 11);

  _display.setTextSize(2);
  _display.setCursor(0, 16);
  _display.print(F("T:"));
  _display.print(temp, 1);
  _display.print(F("C"));

  _display.setCursor(0, 36);
  _display.print(F("H:"));
  _display.print(humidity, 1);
  _display.print(F("%"));

  _display.setTextSize(1);
  _display.setCursor(0, 56);
  _display.print(F("D:"));
  _display.print(distance, 1);
  _display.print(F("cm"));

  _display.display();
}