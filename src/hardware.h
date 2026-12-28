// Hardware layer: water sensor (DS18B20), RTC clock (DS3231), panel buttons,
// relays, and the background FreeRTOS task that polls slow devices
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <RTClib.h>
#include "pins.h"

// ---------- Water sensor ----------

// Initialize sensor and last sensor polling time
OneWire wire(PIN_SENSOR);
DallasTemperature sensors(&wire);
volatile float sensorValue = 0;
volatile unsigned long sensorAt = 0;

// Check if sensor is OK
// Only consider the temperature fresh 
// if it was read recently (within 8 seconds)
bool sensorOk() {
  unsigned long at = sensorAt;
  return at != 0 && millis() - at < 8000;
}

// Read temperature sensor (non-blocking)
void readSensor() {
  // Last sensor temperature value
  float value = sensors.getTempCByIndex(0);

  // Check if the sensor answered
  // -127 means "does not respond"
  bool answered = value > -100;

  // Check is sensor is ready
  // 85 means "not ready"
  bool notReady = value == 85 && sensorValue < 80;

  // Update sensor value if the sensor is ready and answered
  if (answered && !notReady) {
    sensorValue = value;
    sensorAt = millis();
  }

  // Request the next temperature measurement
  sensors.requestTemperatures();
}

// ---------- Clock module ----------

// Real Time Clock (DS3231)
RTC_DS3231 rtc;
DateTime clockNow;
// Use a mutex to prevent reading the time while it's being written
portMUX_TYPE clockLock = portMUX_INITIALIZER_UNLOCKED; 

// Initializee clock state
bool clockFound = false;
// Battery was low, time needs to be set
bool clockWrong = false;
const char* clockProblem = "ищу...";
int clockTries = 0;

// Pending time to be written to the clock module by the background task
DateTime clockToSet;
bool clockSetRequested = false;

// Function to set new time to be written to the clock module 
void setClock(DateTime time) {
  portENTER_CRITICAL(&clockLock);
  clockToSet = time;
  clockSetRequested = true;
  portEXIT_CRITICAL(&clockLock);
}

// Function to check if the clock module is answering
// If 0 is returned - everything is OK
bool clockAnswers() {
  // 0x68 is the I2C address of the DS3231 module
  Wire.beginTransmission(0x68);
  return Wire.endTransmission() == 0;
}

// Function to find the problem with the clock module
// Resistors on the clock module hold both lines in "high".
// If there is a zero on the line, nothing gets there
void findClockProblem() {
  // Turn off I2C and weakly pull both lines LOW.
  Wire.end();
  pinMode(PIN_SDA, INPUT_PULLDOWN);
  pinMode(PIN_SCL, INPUT_PULLDOWN);
  delay(2);

  // If a wire is connected and powered,
  // the clock module's stronger pull-up resistors win
  // and read as HIGH
  bool data = digitalRead(PIN_SDA) == HIGH;
  bool tact = digitalRead(PIN_SCL) == HIGH;

  // Diagnose by which lines stayed LOW;
  // If both are HIGH, try swapping SDA/SCL
  if (!data && !tact) clockProblem = "Нет питания часов";
  else if (!data) clockProblem = "Нет связи: SDA (D21)";
  else if (!tact) clockProblem = "Нет связи: SCL (D22)";
  else {
    Wire.begin(PIN_SCL, PIN_SDA);
    clockProblem = clockAnswers() ? "Перепутаны D21 и D22" : "Часы не отвечают";
    Wire.end();
  }

  // Restore normal I2C bus
  Wire.begin(PIN_SDA, PIN_SCL);
}

// Function to read the clock module data
void readClock() {
  // If clock is not answering, try to find the problem
  // Attempt to find the problem once every 3 seconds
  if (!clockAnswers()) {
    clockFound = false;
    clockSetRequested = false;
    if (clockTries++ % 3 == 0) findClockProblem();
    return;
  }

  // Copy pending time update under lock and apply it to the RTC outside the lock
  portENTER_CRITICAL(&clockLock);
  bool set = clockSetRequested;
  DateTime newTime = clockToSet;
  clockSetRequested = false;
  portEXIT_CRITICAL(&clockLock);
  if (set) rtc.adjust(newTime);

  // Check battery flag, read current time from RTC, and publish it under lock before marking clockFound
  clockWrong = rtc.lostPower();
  DateTime now = rtc.now();
  portENTER_CRITICAL(&clockLock);
  clockNow = now;
  portEXIT_CRITICAL(&clockLock);
  clockFound = true;
}

// Read the clock module time
DateTime getClock() {
  portENTER_CRITICAL(&clockLock);
  DateTime now = clockNow;
  portEXIT_CRITICAL(&clockLock);
  return now;
}

// ---------- Buttons ----------

struct PanelButton {
  int pin;
  bool pressed;
  bool lastReading;
  unsigned long changedAt;
  int count;
};

PanelButton heatButton = {PIN_HEAT_BUTTON, false, false, 0, 0};
PanelButton airButton = {PIN_AIR_BUTTON, false, false, 0, 0};

// Returns true once on a debounced button press
// (passed by reference to update state)
bool readButton(PanelButton& b) {
  // Pressed = pulled LOW to GND;
  // restart timer whenever the raw reading changes
  bool reading = digitalRead(b.pin) == LOW;
  if (reading != b.lastReading) {
    b.lastReading = reading;
    b.changedAt = millis();
  }

  // Ignore changes until the reading stays 
  // stable for 30 ms (filters contact bounce)
  if (reading == b.pressed || millis() - b.changedAt < 30) return false;

  // Save confirmed state, count presses, 
  // and report true only on press (not release)
  b.pressed = reading;
  if (b.pressed) b.count++;
  return b.pressed;
}

// ---------- Relay ----------

bool heatRelay = false, airRelay = false;

void setHeatRelay(bool on) {
  heatRelay = on;
  digitalWrite(PIN_HEAT_RELAY, on ? RELAY_ON : RELAY_OFF);
}

void setAirRelay(bool on) {
  airRelay = on;
  digitalWrite(PIN_AIR_RELAY, on ? RELAY_ON : RELAY_OFF);
}

// ---------- Background polling ----------

// Single poll of sensor and clock (can take >1 s if a wire is disconnected)
void readSlowDevices() {
  readSensor();
  readClock();
}

// Separate FreeRTOS task (I2C/sensor reads don't block the UI)
void slowDevicesTask(void*) {
  for (;;) {
    readSlowDevices();
    delay(1000);
  }
}

// ---------- Hardware launch ----------

void startHardware() {
  // Set "disable" level before output to prevent
  setHeatRelay(false);
  setAirRelay(false);
  pinMode(PIN_HEAT_RELAY, OUTPUT);
  pinMode(PIN_AIR_RELAY, OUTPUT);

  // Panel buttons (internal pull-up to 3.3 V: pressed = LOW)
  pinMode(PIN_HEAT_BUTTON, INPUT_PULLUP);
  pinMode(PIN_AIR_BUTTON, INPUT_PULLUP);

  // I2C bus and DS3231 real-time clock
  Wire.begin(PIN_SDA, PIN_SCL);
  rtc.begin();

  // Start non-blocking DS18B20 measurements (avoid waiting 0.75 s)
  sensors.begin();
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();

  // Start background task that polls the sensor and clock every second
  xTaskCreatePinnedToCore(slowDevicesTask, "devices", 4096, NULL, 1, NULL, 1);
}
