// Wash settings stored in NVS (Preferences)
#pragma once
#include <Arduino.h>
#include <Preferences.h>

Preferences settingsMemory;

// Default settings (overridden by loadSettings() from NVS)
int targetTemp = 60;    // target water temperature, °C
int hysteresis = 2;     // allowed drop before reheating, °C
int washMinutes = 30;   // wash cycle duration, min
int airMinutes = 5;     // air-on phase duration, min
int pauseMinutes = 0;   // air-off pause duration, min (0 = air always on)
int autoHour = 7, autoMinute = 30;  // daily autostart time
int autoOn = 0;         // autostart enabled (0 = off, 1 = on)

// Setting limits
const int TARGET_TEMP_MIN = 30, TARGET_TEMP_MAX = 80;
const int HYSTERESIS_MIN = 1, HYSTERESIS_MAX = 10;
const int WASH_MINUTES_MIN = 10, WASH_MINUTES_MAX = 480;
const int AIR_MINUTES_MIN = 1, AIR_MINUTES_MAX = 60;
const int PAUSE_MINUTES_MIN = 0, PAUSE_MINUTES_MAX = 60;

// Settings changed flag
bool settingsChanged = false;
unsigned long settingsChangedAt = 0;

// Read an int setting from NVS;
// fall back to default if missing or out of range
int readSetting(const char* name, int normal, int min, int max) {
  int value = settingsMemory.getInt(name, normal);
  return value < min || value > max ? normal : value;
}

// Function to load settings from NVS
void loadSettings() {
  settingsMemory.begin("settings");
  targetTemp = readSetting("target", targetTemp, TARGET_TEMP_MIN, TARGET_TEMP_MAX);
  hysteresis = readSetting("hysteresis", hysteresis, HYSTERESIS_MIN, HYSTERESIS_MAX);
  washMinutes = readSetting("wash", washMinutes, WASH_MINUTES_MIN, WASH_MINUTES_MAX);
  airMinutes = readSetting("air", airMinutes, AIR_MINUTES_MIN, AIR_MINUTES_MAX);
  pauseMinutes = readSetting("pause", pauseMinutes, PAUSE_MINUTES_MIN, PAUSE_MINUTES_MAX);
  autoHour = readSetting("autoHour", autoHour, 0, 23);
  autoMinute = readSetting("autoMinute", autoMinute, 0, 59);
  autoOn = readSetting("autoOn", autoOn, 0, 1);
}

// Function to mark that settings were changed
void changeSettings() {
  settingsChanged = true;
  settingsChangedAt = millis();
}

// Function to save settings
// with debounce (1 s after the last change)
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
