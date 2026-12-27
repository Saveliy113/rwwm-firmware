// Настройки мойки. Хранятся в постоянной памяти, выключение их не стирает
#pragma once
#include <Arduino.h>
#include <Preferences.h>

int targetTemp = 60;    // до скольких греть, °C
int hysteresis = 2;     // на сколько воде можно остыть, °C
int washMinutes = 30;   // время мойки
int airMinutes = 5;     // сколько минут идёт воздух
int pauseMinutes = 0;   // пауза между подачами, 0: воздух постоянно
int autoHour = 7, autoMinute = 30;
int autoOn = 0;

Preferences settingsMemory;
bool settingsChanged = false;
unsigned long settingsChangedAt = 0;

// Если в памяти оказалось невозможное число, берём обычное
int readSetting(const char* name, int normal, int min, int max) {
  int value = settingsMemory.getInt(name, normal);
  return value < min || value > max ? normal : value;
}

void loadSettings() {
  settingsMemory.begin("settings");
  targetTemp = readSetting("target", targetTemp, 30, 80);
  hysteresis = readSetting("hysteresis", hysteresis, 1, 10);
  washMinutes = readSetting("wash", washMinutes, 10, 480);
  airMinutes = readSetting("air", airMinutes, 1, 60);
  pauseMinutes = readSetting("pause", pauseMinutes, 0, 60);
  autoHour = readSetting("autoHour", autoHour, 0, 23);
  autoMinute = readSetting("autoMinute", autoMinute, 0, 59);
  autoOn = readSetting("autoOn", autoOn, 0, 1);
}

void changeSettings() {
  settingsChanged = true;
  settingsChangedAt = millis();
}

// Память изнашивается от записи, поэтому пишем один раз,
// когда кнопки не нажимали уже секунду (в JS это называется debounce)
void saveSettings() {
  if (!settingsChanged || millis() - settingsChangedAt < 1000) return;
  settingsChanged = false;
  settingsMemory.putInt("target", targetTemp);
  settingsMemory.putInt("hysteresis", hysteresis);
  settingsMemory.putInt("wash", washMinutes);
  settingsMemory.putInt("air", airMinutes);
  settingsMemory.putInt("pause", pauseMinutes);
  settingsMemory.putInt("autoHour", autoHour);
  settingsMemory.putInt("autoMinute", autoMinute);
  settingsMemory.putInt("autoOn", autoOn);
  Serial.println("Settings saved");
}

// 90 -> "1 ч 30 мин"
String durationText(int minutes) {
  int h = minutes / 60, m = minutes % 60;
  if (h == 0) return String(m) + " мин";
  if (m > 0) return String(h) + " ч " + String(m) + " мин";
  return String(h) + (h == 1 ? " час" : h < 5 ? " часа" : " часов");
}

String twoDigits(int n) {
  return (n < 10 ? "0" : "") + String(n);
}
