// Wash logic: state machine, thermostat, timer, air cycling, and autostart.
#pragma once
#include "hardware.h"
#include "settings.h"

// Wash process states
enum State { IDLE, HEATING, WASHING, PAUSED, DONE };
State state = IDLE;

bool heatWanted = false;        // heating allowed (panel button or wash cycle)
bool heating = false;           // active thermostat phase (true = heat, false = wait to cool)
bool airOn = false;             // air relay requested on
bool airManualOn = false;       // physical button forced air ON during WASHING
int washSeconds = 30 * 60;      // total duration of current wash, sec
long washLeft = 0;              // remaining wash time, ms
bool airPhase = true;           // air cycle program: air (true) or pause (false)
long airPhasePassed = 0;        // elapsed time in current air/pause phase, ms
unsigned long lastWashStep = 0; // timestamp of previous washStep(), ms

// Function to check whether a wash cycle is active
bool washActive() {
  return state == HEATING || state == WASHING || state == PAUSED;
}

// Function to get remaining wash time in seconds
int secondsLeft() {
  if (state == DONE) return 0;
  return washActive() ? (washLeft + 999) / 1000 : washMinutes * 60;
}

// ---------- Commands ----------
// Each command checks the state
// **The button on the screen changes with a delay of up to 250 ms,
// **and you can manage to press the old one when the wash has already moved on

// Function to allow or disable heating immediately
void allowHeat(bool on) {
  heatWanted = on;
  heating = on;
}

// Function to start the wash cycle
void startWash() {
  // Return if the wash cycle is already active
  if (washActive()) return;

  // Calculate wash time
  washSeconds = washMinutes * 60;
  washLeft = washSeconds * 1000L;

  // Disable air and start water heating
  airOn = false;
  airManualOn = false;
  allowHeat(true);
  state = HEATING;
}

// Function to start washing after water heating
void beginWashing() {
  // Don't allow to start washing if the state is not HEATING
  if (state != HEATING) return;

  // Reset air timer, start air
  // and change state to WASHING
  airPhase = true;
  airPhasePassed = 0;
  airOn = true;
  airManualOn = false;
  state = WASHING;
}

// Function to pause washing
void pauseWash() {
  // Don't allow to pause if state is not WASHING
  if (state != WASHING) return;

  // Disable air (timer on pause, heating keeps)
  // and change state 
  airOn = false;
  airManualOn = false;
  state = PAUSED;
}

// Function to continue wash
void resumeWash() {
  // Don't allow to continue if state is not PAUSED
  if (state != PAUSED) return;

  // Restore air state 
  // and change state to WASHING
  airOn = airPhase;
  state = WASHING;
}

// Function to stop wash
// and set next state (IDLE or DONE)
void stopWash(State next) {
  allowHeat(false);
  airOn = false;
  airManualOn = false;
  state = next;
}

// Function to toggle air from the panel button;
// turning air ON during WASHING keeps it on until pause/stop/done/toggle off
void toggleAir() {
  airOn = !airOn;
  airManualOn = airOn && state == WASHING;
}

// ---------- Logic ----------

// Function for control heating
// ** decides to turn on the heating element
void controlHeat() {
  // Don't heat if the temperature is unknown
  if (!heatWanted || !sensorOk()) {
    setHeatRelay(false);
    return;
  }

  // Set heating based on temperature
  if (sensorValue >= targetTemp) heating = false;
  else if (sensorValue <= targetTemp - hysteresis) heating = true;
  
  setHeatRelay(heating);
}

// Function to alternate air and pause phases during washing
void controlAir(long passed) {
  // Manual ON override stays active -> physical button
  if (airManualOn) return;
  // Air always on
  if (pauseMinutes == 0 && airPhase) return;

  // Accumulate elapsed time and wait until the current phase finishes
  airPhasePassed += passed;
  long length = (airPhase ? airMinutes : pauseMinutes) * 60000L;
  if (airPhasePassed < length) return;

  // Reset phase timer, switch air <-> pause, and update relay state
  airPhasePassed = 0;
  airPhase = !airPhase;
  airOn = airPhase;
}

long lastAutoStart = -1;  // last minute index when autostart triggered (prevents double start)

// Function to start wash automatically once per day at autoHour:autoMinute
void checkAutoStart() {
  // Skip if disabled, wash already active, or clock is unavailable / invalid
  if (!autoOn || washActive() || !clockFound || clockWrong) return;

  // Read current clock and check target hour/minute
  DateTime t = getClock();
  if (t.hour() != autoHour || t.minute() != autoMinute) return;

  // Ensure autostart runs only once during this minute (tracked in RAM)
  long minute = (t.month() * 31L + t.day()) * 1440 + t.hour() * 60 + t.minute();
  if (minute == lastAutoStart) return;
  lastAutoStart = minute;

  // Log trigger time and start the wash cycle
  char msg[40];
  snprintf(msg, sizeof(msg), "Auto start: %02d.%02d %02d:%02d", t.day(), t.month(), t.hour(), t.minute());
  Serial.println(msg);
  startWash();
}

// Function called on every loop() iteration to advance wash state and drive relays
void washStep() {
  // Measure elapsed time since the previous step, ms
  long passed = millis() - lastWashStep;
  lastWashStep = millis();

  // Auto-start washing once target temperature is reached
  if (state == HEATING && sensorOk() && sensorValue >= targetTemp) beginWashing();

  // Count down wash timer and run air cycling while washing
  if (state == WASHING) {
    washLeft -= passed;
    if (washLeft <= 0) stopWash(DONE);
    else controlAir(passed);
  }

  // Apply thermostat and air relay outputs
  controlHeat();
  setAirRelay(airOn);
}
