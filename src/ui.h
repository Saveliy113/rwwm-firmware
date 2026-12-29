// UI layer: pages, drawing primitives, progress rings, touch handling, and panel buttons
#pragma once
#include "display.h"
#include "hardware.h"
#include "settings.h"
#include "utils.h"
#include "wash.h"
#include "wifi_setup.h"
#include <qrcode.h>

// Nextion image IDs
const int PIC_MAIN = 8, PIC_PAGE = 9;
const int RING_BLUE = 10, RING_YELLOW = 11, RING_ORANGE = 12, RING_GREEN = 13;
const int BTN = 14, BTN_ACTIVE = 15, BTN_GREEN = 16, BTN_RED = 17, BTN_INFO = 18;
const int PIC_ICONS = 19;

// Nextion font IDs and RGB565 colors
const int SMALL = 0, BIG = 1;
const int WHITE = 65535, GREY = 40377, GREEN = 13967;

enum Page { PAGE_MAIN, PAGE_SETTINGS, PAGE_WASH, PAGE_TEMP, PAGE_TIME, PAGE_AIR, PAGE_AUTO,
            PAGE_DATE, PAGE_WIFI, PAGE_QR, PAGE_UPDATE, PAGE_CHECK };
enum Kind { KIND_BUTTON, KIND_ROW, KIND_BACK, KIND_GEAR, KIND_CIRCLE, KIND_FIELD };
// OPEN opens a page, PICK selects a field, QUICK sets a preset value, ADD_ONE steps by +1/-1
enum Action { NOTHING, GO_BACK, OPEN, PICK, QUICK, ADD_ONE, SWITCH_HEAT, SWITCH_AIR,
              START, START_NOW, PAUSE, RESUME, STOP, RUN_UPDATE };

struct Button {
  int x, y, w, h;
  Kind kind;
  int pic;
  String text;
  String info;    // label above a value or right-aligned text in a row
  int font;
  Action action;
  int number;     // target page, field index, preset value, or step direction
};

Page page = PAGE_MAIN;
Page previousPage = PAGE_MAIN;    // where GO_BACK returns from shared pages
String statusText = "";           // message shown on the update page
String versionText = "";          // current firmware version string
Button buttons[12];               // buttons active on the current page
int buttonCount = 0;
bool onlyChanges = false;         // true = redraw only buttons whose content/pic changed
int field = 0;                    // selected field on -/+ number pages
unsigned long touchBlockedUntil = 0;
bool displayOpened = false;      // false until display sends MAIN

// ---------- Drawing primitives ----------

// Draw a cropped region from picture `pic`: source (sx, sy) -> screen (x, y)
void drawPart(int x, int y, int w, int h, int sx, int sy, int pic) {
  draw("xpic " + String(x) + "," + String(y) + "," + String(w) + "," + String(h) + "," +
       String(sx) + "," + String(sy) + "," + String(pic));
}

// Draw text. back: picture ID or RGB565 color if solid. align: 0 left, 1 center, 2 right
void drawText(int x, int y, int w, int h, int font, int color, int back, bool solid, int align, String text) {
  text.replace("\\", "/");
  text.replace("\"", "'");
  draw("xstr " + String(x) + "," + String(y) + "," + String(w) + "," + String(h) + "," +
       String(font) + "," + String(color) + "," + String(back) + "," + String(align) + ",1," +
       String(solid ? 1 : 0) + ",\"" + text + "\"");
}

int buttonColor(int pic) {  // inner RGB565 color matching each button sprite
  const int colors[] = {4423, 11256, 7113, 35142, 2277};
  return colors[pic - BTN];
}

// Draw a rounded box of any size using 4 corner crops of the 344x58 button sprite
void drawBox(int x, int y, int w, int h, int pic) {
  drawPart(x, y, w - 8, h - 8, 0, 0, pic);
  drawPart(x + w - 8, y, 8, h - 8, 336, 0, pic);
  drawPart(x, y + h - 8, w - 8, 8, 0, 50, pic);
  drawPart(x + w - 8, y + h - 8, 8, 8, 336, 50, pic);
}

void drawButton(const Button& b, bool active) {
  if (b.kind == KIND_CIRCLE) return;  // ring circles have no press highlight
  if (b.kind == KIND_BACK) {
    if (active) drawPart(286, 14, 92, 32, 48, 32, PIC_ICONS);
    else drawPart(286, 14, 92, 32, 286, 14, PIC_PAGE);
    return;
  }
  if (b.kind == KIND_GEAR) {
    if (active) drawPart(336, 14, 42, 32, 0, 32, PIC_ICONS);
    else drawPart(336, 14, 42, 32, 336, 14, PIC_MAIN);
    return;
  }
  int pic = active ? BTN_ACTIVE : b.pic;
  int inside = buttonColor(pic);
  drawBox(b.x, b.y, b.w, b.h, pic);
  if (b.kind == KIND_ROW) {
    int infoWidth = b.info == "" ? 0 : 150;
    drawText(b.x + 14, b.y + 4, b.w - 46 - infoWidth, b.h - 8, b.font, WHITE, inside, true, 0, b.text);
    if (infoWidth > 0) {
      drawText(b.x + b.w - 32 - infoWidth, b.y + 4, infoWidth, b.h - 8, b.font, pic == BTN_ACTIVE ? WHITE : GREY,
               inside, true, 2, b.info);
    }
    drawPart(b.x + b.w - 24, b.y + b.h / 2 - 10, 14, 20, active ? 120 : 100, 0, PIC_ICONS);
  } else if (b.kind == KIND_FIELD) {
    drawText(b.x + 4, b.y + 4, b.w - 8, 18, SMALL, pic == BTN_ACTIVE ? WHITE : GREY, inside, true, 1, b.info);
    drawText(b.x + 4, b.y + 23, b.w - 8, 28, BIG, WHITE, inside, true, 1, b.text);
  } else if (b.action == ADD_ONE) {  // draw - and + as bars (font glyphs are too small)
    int x = b.x + b.w / 2, y = b.y + b.h / 2;
    draw("fill " + String(x - 11) + "," + String(y - 2) + ",22,4,65535");
    if (b.number > 0) draw("fill " + String(x - 2) + "," + String(y - 11) + ",4,22,65535");
  } else {
    drawText(b.x + 6, b.y + 4, b.w - 12, b.h - 8, b.font, WHITE, inside, true, 1, b.text);
  }
}

void addButton(int x, int y, int w, int h, Kind kind, int pic, String text, String info, int font, Action action,
               int number = 0) {
  if (buttonCount >= 12) return;
  Button& b = buttons[buttonCount];
  bool same = onlyChanges && b.pic == pic && b.text == text && b.info == info;
  b = {x, y, w, h, kind, pic, text, info, font, action, number};
  if (!same) drawButton(b, false);
  buttonCount++;
}

// Plain button with a single centered label
void addButton(int x, int y, int w, int h, int pic, String text, int font, Action action, int number = 0) {
  addButton(x, y, w, h, KIND_BUTTON, pic, text, "", font, action, number);
}

// ---------- Progress rings ----------

// Coordinates of the 36 ring segments (x, y, w, h) inside the 126x126 ring sprite
const uint8_t TICKS[36][4] = {
  {64, 4, 6, 8}, {73, 5, 7, 9}, {82, 8, 8, 9}, {90, 13, 8, 9}, {97, 19, 9, 9}, {103, 27, 9, 8},
  {107, 35, 10, 8}, {111, 45, 9, 7}, {113, 55, 9, 6}, {113, 64, 9, 6}, {111, 73, 9, 7}, {107, 82, 10, 8},
  {103, 90, 9, 8}, {97, 97, 9, 9}, {90, 103, 8, 9}, {82, 108, 8, 9}, {73, 111, 7, 9}, {64, 113, 6, 8},
  {55, 113, 6, 8}, {45, 111, 7, 9}, {35, 108, 8, 9}, {27, 103, 8, 9}, {19, 97, 9, 9}, {13, 90, 9, 8},
  {8, 82, 10, 8}, {5, 73, 9, 7}, {3, 64, 9, 6}, {3, 55, 9, 6}, {5, 45, 9, 7}, {8, 35, 10, 8},
  {13, 27, 9, 8}, {19, 19, 9, 9}, {27, 13, 8, 9}, {35, 8, 8, 9}, {45, 5, 7, 9}, {55, 4, 6, 8}};

struct Ring {
  int x;      // left edge of the ring on screen
  int count;  // currently lit segments
  int pic;    // active ring color sprite ID
};
Ring waterRing = {55, 0, 0};
Ring timerRing = {219, 0, 0};

void drawTick(const Ring& ring, int i, int pic) {
  const uint8_t* t = TICKS[i];
  int x = ring.x + t[0], y = 57 + t[1];
  if (pic == PIC_MAIN) drawPart(x, y, t[2], t[3], x, y, PIC_MAIN);  // turn segment off
  else drawPart(x, y, t[2], t[3], t[0], t[1], pic);
}

// Redraw only the ring segments that changed
void setRing(Ring& ring, int count, int pic) {
  count = constrain(count, 0, 36);
  int from = (pic == ring.pic) ? ring.count : 0;  // color changed: repaint all segments
  for (int i = from; i < count; i++) drawTick(ring, i, pic);
  for (int i = count; i < ring.count; i++) drawTick(ring, i, PIC_MAIN);
  ring.count = count;
  ring.pic = pic;
}

// ---------- Main page ----------

String shownWater, shownTarget, shownTime, shownLabel, shownClock;
int shownState = -1;
int shownIcons = 0;

String timeText(int seconds) {
  char text[32];
  if (seconds >= 3600) snprintf(text, sizeof(text), "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
  else snprintf(text, sizeof(text), "%02d:%02d", seconds / 60, seconds % 60);
  return text;
}

// Redraw text only when its value changed
void updateText(String& shown, String text, int x, int y, int h, int font, int color) {
  if (shown == text) return;
  shown = text;
  drawText(x, y, 86, h, font, color, PIC_MAIN, false, 1, text);
}

void updateIcon(int number, bool on) {  // 0 = heat, 1 = air, 2 = wash running
  int bit = 1 << number;
  if (((shownIcons & bit) != 0) == on) return;
  int y = 66 + 39 * number;
  if (on) drawPart(185, y, 30, 30, 30 * number, 0, PIC_ICONS);
  else drawPart(185, y, 30, 30, 185, y, PIC_MAIN);
  shownIcons ^= bit;
}

String clockText() {
  if (!clockFound || clockWrong) return "--:--";
  DateTime t = getClock();
  return twoDigits(t.hour()) + ":" + twoDigits(t.minute());
}

void updateMainPage() {
  String top = clockText();
  if (shownClock != top) {
    shownClock = top;
    drawText(166, 17, 68, 28, BIG, WHITE, PIC_MAIN, false, 1, top);
  }

  bool known = sensorOk();
  float part = known ? max(0.0f, sensorValue / targetTemp) : 0;
  int color = part < 0.5 ? RING_BLUE : part < 0.8 ? RING_YELLOW : RING_ORANGE;
  updateText(shownWater, known ? String((float)sensorValue, 1) + "°" : String("--"), 75, 106, 28, BIG, WHITE);
  updateText(shownTarget, "цель " + String(targetTemp) + " °C", 75, 134, 18, SMALL, GREY);
  setRing(waterRing, (int)(part * 36 + 0.5), color);

  const char* labels[] = {"ОЖИДАНИЕ", "НАГРЕВ", "МОЙКА", "ПАУЗА", "ГОТОВО"};
  updateText(shownTime, timeText(secondsLeft()), 239, 106, 28, BIG, WHITE);
  String label = labels[state];
  if (washActive() && !known) label = "ДАТЧИК!";              // not heating: sensor unavailable
  else if (state == HEATING && !heatWanted) label = "ТЭН ВЫКЛ";  // heating turned off via panel button
  updateText(shownLabel, label, 239, 134, 18, SMALL, state == DONE ? GREEN : GREY);
  int passed = washActive() || state == DONE ? (int64_t)(washSeconds - secondsLeft()) * 36 / washSeconds : 0;
  setRing(timerRing, passed, state == DONE ? RING_GREEN : RING_BLUE);

  updateIcon(0, heatRelay);  // icons reflect actual relay outputs
  updateIcon(1, airRelay);
  updateIcon(2, state == WASHING);

  if (shownState == state) return;
  shownState = state;
  buttonCount = 3;  // first three: gear icon and two ring touch zones
  drawPart(28, 186, 344, 42, 28, 186, PIC_MAIN);
  if (state == IDLE) addButton(28, 188, 344, 38, BTN_GREEN, "СТАРТ", SMALL, START);
  if (state == DONE) addButton(28, 188, 344, 38, BTN_GREEN, "ПОВТОРИТЬ", SMALL, START);
  if (state == HEATING) addButton(28, 188, 206, 38, BTN_GREEN, "НАЧАТЬ СЕЙЧАС", SMALL, START_NOW);
  if (state == WASHING) addButton(28, 188, 206, 38, BTN, "ПАУЗА", SMALL, PAUSE);
  if (state == PAUSED) addButton(28, 188, 206, 38, BTN_GREEN, "ПРОДОЛЖИТЬ", SMALL, RESUME);
  if (state != IDLE && state != DONE) addButton(242, 188, 130, 38, BTN_RED, "СТОП", SMALL, STOP);
}

// ---------- Diagnostic page (PAGE_CHECK) ----------

String shownCheck[4];
int longestPause = 0;            // max loop() duration over the last 5 seconds, ms
unsigned long pauseSince = 0;

void updateCheckLine(int line, String text) {
  if (shownCheck[line] == text) return;
  shownCheck[line] = text;
  drawText(160, 54 + 30 * line, 212, 28, SMALL, WHITE, PIC_PAGE, false, 2, text);
}

String buttonText(const PanelButton& b) {
  return String(b.pressed ? "нажата" : "отпущена") + ", раз: " + String(b.count);
}

void updateCheckPage() {
  updateCheckLine(0, sensorOk() ? String((float)sensorValue, 1) + " °C" : String("не найден"));

  char text[48];
  snprintf(text, sizeof(text), "%s", clockProblem);
  if (clockFound) {
    DateTime t = getClock();
    snprintf(text, sizeof(text), "%02d.%02d.%02d  %02d:%02d:%02d%s", t.day(), t.month(),
             t.year() % 100, t.hour(), t.minute(), t.second(), clockWrong ? " ?" : "");
  }
  updateCheckLine(1, text);
  updateCheckLine(2, buttonText(heatButton));
  updateCheckLine(3, buttonText(airButton));

  if (millis() - pauseSince >= 5000) {
    pauseSince = millis();
    drawText(166, 32, 90, 18, SMALL, GREY, PIC_PAGE, false, 1, String(pressCount) + "/" + String(releaseCount) + " " + String(longestPause) + "мс");
    longestPause = 0;
  }
}

// Draw a red dot and coordinates where the screen detected a touch
void showTouch(int x, int y) {
  if (page != PAGE_CHECK) return;
  drawText(166, 14, 90, 18, SMALL, WHITE, PIC_PAGE, false, 1, String(x) + ", " + String(y));
  draw("cirs " + String(x) + "," + String(y) + ",3,63488");
}

int shownRelays = -1;

void addRelayButtons() {
  shownRelays = heatRelay + heatWanted * 2 + airRelay * 4;
  buttonCount = 1;  // index 0 is BACK
  // WAIT: heating enabled, but water is already hot or sensor is unavailable
  addButton(28, 180, 168, 46, heatRelay ? BTN_GREEN : BTN,
            heatRelay ? "ТЭН: ВКЛ" : heatWanted ? "ТЭН: ЖДЕТ" : "ТЭН: ВЫКЛ", SMALL, SWITCH_HEAT);
  addButton(204, 180, 168, 46, airRelay ? BTN_GREEN : BTN, airRelay ? "ВОЗДУХ: ВКЛ" : "ВОЗДУХ: ВЫКЛ",
            SMALL, SWITCH_AIR);
}

// ---------- Numeric pages (temp, time, air, autostart, date) ----------

int dateValues[5];                    // day, month, year, hour, minute
unsigned long dateChangedAt = 0;
bool dateChanged = false;

// Descriptor of the parameter currently adjusted by - and + buttons
struct Number {
  int* value;
  int min, max, step;
  bool circle;  // wrap around at limits (e.g. 23 -> 0 hours)
};

Number currentNumber() {
  if (page == PAGE_TEMP && field == 0) return {&targetTemp, TARGET_TEMP_MIN, TARGET_TEMP_MAX, 1, false};
  if (page == PAGE_TEMP) return {&hysteresis, HYSTERESIS_MIN, HYSTERESIS_MAX, 1, false};
  if (page == PAGE_AIR && field == 0) return {&airMinutes, AIR_MINUTES_MIN, AIR_MINUTES_MAX, 1, false};
  if (page == PAGE_AIR) return {&pauseMinutes, PAUSE_MINUTES_MIN, PAUSE_MINUTES_MAX, 1, false};
  if (page == PAGE_AUTO && field == 0) return {&autoHour, 0, 23, 1, true};
  if (page == PAGE_AUTO) return {&autoMinute, 0, 59, 1, true};
  if (page == PAGE_DATE) {
    const int from[] = {1, 1, 2026, 0, 0}, to[] = {31, 12, 2099, 23, 59};
    return {&dateValues[field], from[field], to[field], 1, true};
  }
  return {&washMinutes, WASH_MINUTES_MIN, WASH_MINUTES_MAX, 10, false};
}

int daysInMonth(int month, int year) {
  if (month == 2) return year % 4 == 0 ? 29 : 28;
  return month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}

void loadDate() {
  DateTime t = getClock();
  int now[] = {t.day(), t.month(), max(2026, (int)t.year()), t.hour(), t.minute()};
  for (int i = 0; i < 5; i++) dateValues[i] = now[i];
}

String airText() {
  return pauseMinutes == 0 ? String("постоянно") : String(airMinutes) + " / " + String(pauseMinutes) + " мин";
}

String autoText() {
  return autoOn ? twoDigits(autoHour) + ":" + twoDigits(autoMinute) : String("ВЫКЛ");
}

int picked(bool yes) {
  return yes ? BTN_ACTIVE : BTN;
}

// Centered status/hint message
String shownMessage;

void drawMessage(int y, String text) {
  if (shownMessage == text) return;
  shownMessage = text;
  drawText(28, y, 344, 26, SMALL, GREY, PIC_PAGE, false, 1, text);
}

void addField(int x, int w, int number, String label, String value) {
  addButton(x, 56, w, 58, KIND_FIELD, picked(field == number), value, label, BIG, PICK, number);
}

// Row of four preset quick-select buttons
void addQuick(int y, int h, const int* numbers, int current, bool asTime) {
  for (int i = 0; i < 4; i++) {
    String text = asTime ? durationText(numbers[i]) : numbers[i] == 0 ? String("НЕТ") : String(numbers[i]);
    addButton(28 + 88 * i, y, 80, h, picked(numbers[i] == current), text, asTime ? SMALL : BIG, QUICK, numbers[i]);
  }
}

void addMinusPlus() {
  addButton(28, 172, 168, 54, BTN, "-", BIG, ADD_ONE, -1);
  addButton(204, 172, 168, 54, BTN, "+", BIG, ADD_ONE, 1);
}

String shownDuration;

// Draw a numeric settings page; when onlyChanges is true, redraw changed buttons only
void drawNumbersPage() {
  buttonCount = 1;  // index 0 is BACK
  if (page == PAGE_TEMP) {
    const int temps[] = {40, 60, 70, 80}, hysts[] = {1, 2, 3, 5};
    addField(28, 168, 0, "ТЕМПЕРАТУРА", String(targetTemp) + " °C");
    addField(204, 168, 1, "ГИСТЕРЕЗИС", String(hysteresis) + " °C");
    addQuick(122, 42, field == 0 ? temps : hysts, *currentNumber().value, false);
    addMinusPlus();
  }
  if (page == PAGE_AIR) {
    const int airs[] = {2, 5, 10, 20}, pauses[] = {0, 2, 5, 10};
    addField(28, 168, 0, "ВОЗДУХ", String(airMinutes) + " мин");
    addField(204, 168, 1, "ПАУЗА", pauseMinutes == 0 ? String("НЕТ") : String(pauseMinutes) + " мин");
    addQuick(122, 42, field == 0 ? airs : pauses, *currentNumber().value, false);
    addMinusPlus();
  }
  if (page == PAGE_TIME) {
    const int times[] = {30, 60, 120, 240};
    addButton(28, 56, 84, 58, BTN, "-", BIG, ADD_ONE, -1);
    addButton(288, 56, 84, 58, BTN, "+", BIG, ADD_ONE, 1);
    String text = durationText(washMinutes);
    if (shownDuration != text) {
      shownDuration = text;
      drawText(116, 68, 168, 34, BIG, WHITE, PIC_PAGE, false, 1, text);
    }
    drawMessage(134, "Нажмите - или + либо выберите");
    addQuick(174, 50, times, washMinutes, true);
  }
  if (page == PAGE_AUTO) {
    addField(28, 109, 0, "ЧАС", twoDigits(autoHour));
    addField(145, 110, 1, "МИН", twoDigits(autoMinute));
    addButton(263, 56, 109, 58, KIND_FIELD, autoOn ? BTN_GREEN : BTN, autoOn ? "ВКЛ" : "ВЫКЛ", "РЕЖИМ", BIG, PICK, 2);
    drawMessage(130, !autoOn ? String("Автостарт выключен")
                     : !clockFound || clockWrong ? String("Сначала выставьте часы")
                     : "Мойка будет начинаться каждый день в " + autoText());
    addMinusPlus();
  }
  if (page == PAGE_DATE) {
    const char* names[] = {"ДЕНЬ", "МЕС", "ГОД", "ЧАС", "МИН"};
    for (int i = 0; i < 5; i++) addField(28 + 70 * i + (i > 2 ? 1 : 0), 63, i, names[i], twoDigits(dateValues[i] % 100));
    drawMessage(130, clockFound ? "Выберите поле, затем - или +" : "Часы не найдены");
    addMinusPlus();
  }
}

void redrawNumbers() {
  onlyChanges = true;
  drawNumbersPage();
  onlyChanges = false;
}

// Persist the updated number (or schedule RTC write) and redraw
void numberChanged() {
  if (page == PAGE_DATE) {
    dateValues[0] = min(dateValues[0], daysInMonth(dateValues[1], dateValues[2]));  // clamp day to month length
    setClock(DateTime(dateValues[2], dateValues[1], dateValues[0], dateValues[3], dateValues[4], 0));
    dateChanged = true;
    dateChangedAt = millis();
  } else {
    changeSettings();
  }
  redrawNumbers();
}

void changeNumber(int direction) {
  Number n = currentNumber();
  if (page == PAGE_DATE && field == 0) n.max = daysInMonth(dateValues[1], dateValues[2]);
  int value = *n.value + n.step * direction;
  if (n.circle && value > n.max) value = n.min;
  if (n.circle && value < n.min) value = n.max;
  *n.value = constrain(value, n.min, n.max);
  numberChanged();
}

void pickField(int number) {
  if (page == PAGE_AUTO && number == 2) {  // toggle switch rather than a numeric field
    autoOn = !autoOn;
    numberChanged();
    return;
  }
  field = number;
  redrawNumbers();
}

// Keep displayed date synced with RTC; skip for 3 s after edits while write completes
void updateDatePage() {
  if (dateChanged && millis() - dateChangedAt < 3000) return;
  dateChanged = false;
  if (!clockFound) {
    redrawNumbers();
    return;
  }
  int old = dateValues[4];
  loadDate();
  if (dateValues[4] != old || shownMessage == "Часы не найдены") redrawNumbers();
}

// ---------- Wi-Fi and QR pages ----------

int qrX, qrY, qrDot;

// Render QR matrix as black horizontal spans on a white square
void drawQr(esp_qrcode_handle_t code) {
  int size = esp_qrcode_get_size(code);
  qrDot = 124 / size;
  qrX = 28 + (136 - qrDot * size) / 2;
  qrY = 56 + (136 - qrDot * size) / 2;
  draw("fill 28,56,136,136,65535");
  for (int y = 0; y < size; y++) {
    for (int x = 0; x < size; x++) {
      int from = x;
      while (x < size && esp_qrcode_get_module(code, x, y)) x++;
      if (x == from) continue;
      draw("fill " + String(qrX + from * qrDot) + "," + String(qrY + y * qrDot) + "," +
           String((x - from) * qrDot) + "," + String(qrDot) + ",0");
    }
  }
}

void drawQrPage() {
  esp_qrcode_config_t config = {};
  config.display_func = drawQr;
  config.max_qrcode_version = 6;
  config.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  String text = String("WIFI:T:WPA;S:") + PORTAL_NAME + ";P:" + portalPassword + ";;";
  esp_qrcode_generate(&config, text.c_str());

  const char* lines[] = {"1. Наведите камеру", "телефона на код", "2. Выберите сеть", "и введите пароль"};
  for (int i = 0; i < 4; i++) drawText(180, 54 + 20 * i, 200, 20, SMALL, WHITE, PIC_PAGE, false, 0, lines[i]);
  drawText(180, 142, 200, 20, SMALL, GREY, PIC_PAGE, false, 0, String("Вручную: сеть ") + PORTAL_NAME);
  drawText(180, 162, 66, 28, SMALL, GREY, PIC_PAGE, false, 0, "Пароль");
  drawText(246, 162, 130, 28, BIG, WHITE, PIC_PAGE, false, 0, portalPassword);
}

String shownNetwork;

void updateWifiPage() {
  bool connected = WiFi.status() == WL_CONNECTED;
  String name = savedNetwork();
  if (name == "") name = "не выбрана";
  if (shownNetwork != name) {
    shownNetwork = name;
    drawText(130, 65, 228, 30, SMALL, WHITE, buttonColor(BTN_INFO), true, 2, name);
  }
  bool searching = millis() - wifiStartedAt < 20000;
  drawMessage(124, washActive() ? "Сменить сеть можно после мойки" : connected ? "Подключено" : searching ? "Подключаюсь..." : "Нет подключения");
}

// ---------- Page routing and periodic updates ----------

void drawStatus() {
  if (displayOpened && page == PAGE_UPDATE) {
    drawText(28, 122, 344, 30, SMALL, GREY, PIC_PAGE, false, 1, statusText);
  }
}

const char* titleOf(Page p) {
  switch (p) {
    case PAGE_SETTINGS: return "НАСТРОЙКИ";
    case PAGE_WASH: return "МОЙКА";
    case PAGE_TEMP: return "ТЕМПЕРАТУРА";
    case PAGE_TIME: return "ВРЕМЯ МОЙКИ";
    case PAGE_AIR: return "БАРБОТАЖ";
    case PAGE_AUTO: return "АВТОСТАРТ";
    case PAGE_DATE: return "ДАТА И ВРЕМЯ";
    case PAGE_WIFI:
    case PAGE_QR: return "WI-FI";
    case PAGE_UPDATE: return "ОБНОВЛЕНИЕ ПО";
    case PAGE_CHECK: return "ПРОВЕРКА";
    default: return "";
  }
}

// List row button (each row sits 42 px below the previous one)
void addRow(int line, String text, String info, Page target) {
  addButton(28, 56 + 42 * line, 344, 38, KIND_ROW, BTN, text, info, SMALL, OPEN, target);
}

void drawPage() {
  if (!displayOpened) return;
  buttonCount = 0;
  draw("pic 0,0," + String(page == PAGE_MAIN ? PIC_MAIN : PIC_PAGE));

  if (page == PAGE_MAIN) {
    shownWater = shownTarget = shownTime = shownLabel = shownClock = "";
    shownState = -1;
    shownIcons = 0;
    waterRing.count = waterRing.pic = timerRing.count = timerRing.pic = 0;
    buttons[buttonCount++] = {290, 0, 110, 54, KIND_GEAR, 0, "", "", 0, OPEN, PAGE_SETTINGS};
    buttons[buttonCount++] = {55, 57, 126, 126, KIND_CIRCLE, 0, "", "", 0, OPEN, PAGE_TEMP};
    buttons[buttonCount++] = {219, 57, 126, 126, KIND_CIRCLE, 0, "", "", 0, OPEN, PAGE_TIME};
    updateMainPage();
    return;
  }

  buttons[buttonCount++] = {260, 0, 140, 54, KIND_BACK, 0, "", "", 0, GO_BACK, 0};
  drawText(28, 16, 230, 28, BIG, WHITE, PIC_PAGE, false, 0, titleOf(page));
  shownMessage = shownDuration = shownNetwork = "";

  switch (page) {
    case PAGE_SETTINGS:
      addRow(0, "МОЙКА", "", PAGE_WASH);
      addRow(1, "ДАТА И ВРЕМЯ", "", PAGE_DATE);
      addRow(2, "WI-FI", "", PAGE_WIFI);
      addButton(28, 182, 168, 38, KIND_ROW, BTN, "ОБНОВЛЕНИЕ", "", SMALL, OPEN, PAGE_UPDATE);
      addButton(204, 182, 168, 38, KIND_ROW, BTN, "ПРОВЕРКА", "", SMALL, OPEN, PAGE_CHECK);
      break;
    case PAGE_WASH:
      addRow(0, "ТЕМПЕРАТУРА", String(targetTemp) + " °C", PAGE_TEMP);
      addRow(1, "ВРЕМЯ МОЙКИ", durationText(washMinutes), PAGE_TIME);
      addRow(2, "БАРБОТАЖ", airText(), PAGE_AIR);
      addRow(3, "АВТОСТАРТ", autoText(), PAGE_AUTO);
      break;
    case PAGE_WIFI:
      drawBox(28, 60, 344, 40, BTN_INFO);
      drawText(42, 65, 80, 30, SMALL, WHITE, buttonColor(BTN_INFO), true, 0, "СЕТЬ");
      updateWifiPage();
      addButton(28, 176, 344, 48, BTN, "ПОДКЛЮЧИТЬ ДРУГУЮ", SMALL, OPEN, PAGE_QR);
      break;
    case PAGE_QR:
      drawQrPage();
      break;
    case PAGE_UPDATE:
      drawBox(28, 60, 344, 40, BTN_INFO);
      drawText(42, 65, 190, 30, SMALL, WHITE, buttonColor(BTN_INFO), true, 0, "ТЕКУЩАЯ ВЕРСИЯ");
      drawText(240, 65, 118, 30, BIG, WHITE, buttonColor(BTN_INFO), true, 2, versionText);
      drawStatus();
      addButton(28, 176, 344, 48, BTN, "ОБНОВИТЬ", BIG, RUN_UPDATE);
      break;
    case PAGE_CHECK: {
      const char* names[] = {"ДАТЧИК ВОДЫ", "ЧАСЫ", "КНОПКА ТЭНА", "КНОПКА ВОЗДУХА"};
      for (int i = 0; i < 4; i++) {
        drawText(28, 54 + 30 * i, 132, 28, SMALL, GREY, PIC_PAGE, false, 0, names[i]);
        shownCheck[i] = "";
      }
      updateCheckPage();
      addRelayButtons();
      break;
    }
    default:
      drawNumbersPage();
  }
}

void openPage(Page newPage) {
  if (page == PAGE_QR && newPage != PAGE_QR) stopPortal();
  if (newPage == PAGE_QR) startPortal();
  if (newPage == PAGE_WIFI && page != PAGE_QR) startWifi();
  if (newPage == PAGE_MAIN) stopWifi();
  if (newPage == PAGE_UPDATE) statusText = "";
  // These pages can be opened from both the main screen and the WASH menu
  if (newPage >= PAGE_TEMP && newPage <= PAGE_AUTO) previousPage = page;
  if (newPage == PAGE_CHECK) pressCount = releaseCount = 0;
  if (newPage == PAGE_DATE) {
    loadDate();
    dateChanged = false;
  }
  field = 0;
  page = newPage;
  drawPage();
}

Page backPage() {
  switch (page) {
    case PAGE_SETTINGS: return PAGE_MAIN;
    case PAGE_TEMP:
    case PAGE_TIME:
    case PAGE_AIR:
    case PAGE_AUTO: return previousPage;
    case PAGE_QR: return PAGE_WIFI;
    default: return PAGE_SETTINGS;
  }
}

// Periodic refresh of dynamic elements on the current page (4 times per second)
unsigned long lastPageUpdate = 0;

void updatePage() {
  if (!displayOpened || millis() - lastPageUpdate < 250) return;
  lastPageUpdate = millis();
  if (page == PAGE_MAIN) updateMainPage();
  if (page == PAGE_CHECK && shownRelays != heatRelay + heatWanted * 2 + airRelay * 4) addRelayButtons();
  if (page == PAGE_DATE) updateDatePage();
  if (page == PAGE_WIFI) updateWifiPage();
  if (page == PAGE_QR) {
    drawMessage(198, portalStatus());
    if (wifiStep == PORTAL_DONE && millis() - wifiStepAt > 2000) openPage(PAGE_WIFI);
  }
}

void setStatus(String text) {
  Serial.println("Status: " + text);
  statusText = text;
  drawStatus();
}

// ---------- Touch handling ----------

// Chebyshev distance from touch point to button rect (0 = inside button)
int distanceTo(const Button& b, int x, int y) {
  int dx = max(0, max(b.x - x, x - (b.x + b.w - 1)));
  int dy = max(0, max(b.y - y, y - (b.y + b.h - 1)));
  return max(dx, dy);
}

// Find the nearest button within a 20 px tolerance
int findButton(int x, int y) {
  int best = -1, bestDistance = 21;
  for (int i = 0; i < buttonCount; i++) {
    int distance = distanceTo(buttons[i], x, y);
    if (distance < bestDistance) {
      best = i;
      bestDistance = distance;
    }
  }
  return best;
}

// Returns true when the UPDATE button is pressed while wash is idle
bool runAction(Action action, int number) {
  switch (action) {
    case GO_BACK: openPage(backPage()); break;
    case OPEN:
      // Captive portal may briefly stall loop(), so block it during an active wash
      if (number == PAGE_QR && washActive()) break;
      openPage((Page)number);
      break;
    case PICK: pickField(number); break;
    case ADD_ONE: changeNumber(number); break;
    case QUICK:
      *currentNumber().value = number;
      numberChanged();
      break;
    case SWITCH_HEAT: allowHeat(!heatWanted); break;
    case SWITCH_AIR: airOn = !airOn; break;
    case START: startWash(); break;
    case START_NOW: beginWashing(); break;
    case PAUSE: pauseWash(); break;
    case RESUME: resumeWash(); break;
    case STOP: stopWash(IDLE); break;
    case RUN_UPDATE:
      if (!washActive()) return true;
      setStatus("Сначала остановите мойку");
      break;
    default: break;
  }
  if (page == PAGE_MAIN) updateMainPage();
  return false;
}

// Fire actions on press rather than release (release events can occasionally be dropped)
bool handleTouches() {
  bool update = false;
  for (int i = 0; i < touchCount; i++) {
    Touch t = touches[i];
    // Debounce touches only after a handled press so stray signals cannot mute real taps
    if (!t.pressed || (long)(millis() - touchBlockedUntil) < 0) continue;

    int found = findButton(t.x, t.y);
    Serial.println("Touch: " + String(t.x) + ", " + String(t.y) + ", button " + String(found));
    showTouch(t.x, t.y);
    if (found < 0) continue;

    Button b = buttons[found];
    Page before = page;
    drawButton(b, true);   // highlight press
    delay(60);             // keep highlight visible briefly
    drawButton(b, false);
    if (runAction(b.action, b.number)) update = true;
    // Use a longer cooldown after page changes to avoid double-tapping the next page
    touchBlockedUntil = millis() + (page != before ? 350 : 150);
  }
  touchCount = 0;
  return update;
}

// ---------- Physical panel buttons ----------

// Toggle heating or air from physical buttons on any page;
// washStep() drives the relays safely
void handlePanelButtons() {
  if (readButton(heatButton)) allowHeat(!heatWanted);
  if (readButton(airButton)) toggleAir();
}
