// Логика мойки: нагрев, таймер, воздух, автостарт. Экран сюда не вмешивается,
// он только показывает эти переменные и вызывает startWash(), stopWash() и другие
#pragma once
#include "hardware.h"
#include "settings.h"

enum State { IDLE, HEATING, WASHING, PAUSED, DONE };
State state = IDLE;

bool heatWanted = false;   // нагрев разрешён: кнопкой на панели или мойкой
bool heating = false;      // греем прямо сейчас (или ждём, пока вода остынет)
bool airOn = false;        // воздух включён

int washSeconds = 30 * 60;   // сколько длится эта мойка
long washLeft = 0;           // сколько осталось, миллисекунды
bool airPhase = true;        // по программе сейчас воздух (true) или пауза (false)
long airPhasePassed = 0;     // сколько уже идёт этот отрезок, миллисекунды
unsigned long lastWashStep = 0;

bool washActive() {
  return state == HEATING || state == WASHING || state == PAUSED;
}

int secondsLeft() {
  if (state == DONE) return 0;
  return washActive() ? (washLeft + 999) / 1000 : washMinutes * 60;
}

// ---------- Команды ----------
// Каждая проверяет состояние: кнопка на экране меняется с задержкой до 250 мс,
// и можно успеть нажать старую, когда мойка уже перешла дальше

void allowHeat(bool on) {
  heatWanted = on;
  heating = on;  // начинаем греть сразу, не дожидаясь, пока вода остынет на гистерезис
}

void startWash() {
  if (washActive()) return;
  washSeconds = washMinutes * 60;
  washLeft = washSeconds * 1000L;
  airOn = false;
  allowHeat(true);
  state = HEATING;
}

// Вода нагрелась или нажали "НАЧАТЬ СЕЙЧАС"
void beginWashing() {
  if (state != HEATING) return;
  airPhase = true;
  airPhasePassed = 0;
  airOn = true;
  state = WASHING;
}

void pauseWash() {
  if (state != WASHING) return;
  airOn = false;  // таймер и воздух стоят, температура держится
  state = PAUSED;
}

void resumeWash() {
  if (state != PAUSED) return;
  airOn = airPhase;
  state = WASHING;
}

void stopWash(State next) {
  allowHeat(false);
  airOn = false;
  state = next;
}

// ---------- Работа ----------

// Термостат. Единственное место, которое решает, включать ли ТЭН
void controlHeat() {
  if (!heatWanted || !sensorOk()) {  // не знаем температуру: не греем
    setHeatRelay(false);
    return;
  }
  if (sensorValue >= targetTemp) heating = false;
  else if (sensorValue <= targetTemp - hysteresis) heating = true;
  // между этими границами оставляем как было, чтобы реле не щёлкало
  setHeatRelay(heating);
}

// Чередование "воздух - пауза". Кнопка на панели может поменять airOn,
// но со следующим отрезком программа вернёт своё
void controlAir(long passed) {
  if (pauseMinutes == 0 && airPhase) return;  // воздух постоянно
  airPhasePassed += passed;
  long length = (airPhase ? airMinutes : pauseMinutes) * 60000L;
  if (airPhasePassed < length) return;
  airPhasePassed = 0;
  airPhase = !airPhase;
  airOn = airPhase;
}

long lastAutoStart = -1;  // в какую минуту уже запускали, чтобы не запустить дважды

void checkAutoStart() {
  if (!autoOn || washActive() || !clockFound || clockWrong) return;
  DateTime t = getClock();
  if (t.hour() != autoHour || t.minute() != autoMinute) return;
  long minute = (t.month() * 31L + t.day()) * 1440 + t.hour() * 60 + t.minute();
  if (minute == lastAutoStart) return;
  lastAutoStart = minute;
  Serial.println("Auto start");
  startWash();
}

// Вызывается в каждом круге loop()
void washStep() {
  long passed = millis() - lastWashStep;
  lastWashStep = millis();

  if (state == HEATING && sensorOk() && sensorValue >= targetTemp) beginWashing();

  if (state == WASHING) {
    washLeft -= passed;
    if (washLeft <= 0) stopWash(DONE);
    else controlAir(passed);
  }

  controlHeat();
  setAirRelay(airOn);
}
