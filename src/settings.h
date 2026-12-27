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

void loadSettings() {
  settingsMemory.begin("settings");
  targetTemp = settingsMemory.getInt("target", targetTemp);
  hysteresis = settingsMemory.getInt("hysteresis", hysteresis);
  washMinutes = settingsMemory.getInt("wash", washMinutes);
  airMinutes = settingsMemory.getInt("air", airMinutes);
  pauseMinutes = settingsMemory.getInt("pause", pauseMinutes);
  autoHour = settingsMemory.getInt("autoHour", autoHour);
  autoMinute = settingsMemory.getInt("autoMinute", autoMinute);
  autoOn = settingsMemory.getInt("autoOn", autoOn);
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
