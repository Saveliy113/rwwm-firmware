// Железо: датчик воды, часы, кнопки на панели и реле
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <RTClib.h>

const int PIN_SENSOR = 19;
const int PIN_SDA = 21, PIN_SCL = 22;
const int PIN_HEAT_BUTTON = 32, PIN_AIR_BUTTON = 33;
const int PIN_HEAT_RELAY = 25, PIN_AIR_RELAY = 26;

// Каким уровнем включается реле. Если щёлкает наоборот, поменять LOW и HIGH местами
const int RELAY_ON = LOW, RELAY_OFF = HIGH;

// ---------- Датчик воды ----------

OneWire wire(PIN_SENSOR);
DallasTemperature sensors(&wire);
volatile float sensorValue = 0;
volatile unsigned long sensorAt = 0;  // когда датчик последний раз ответил

// Верим температуре, только если она свежая. Одиночный сбой за ошибку не считаем
bool sensorOk() {
  unsigned long at = sensorAt;
  return at != 0 && millis() - at < 8000;
}

void readSensor() {
  float value = sensors.getTempCByIndex(0);  // результат прошлого запроса
  bool answered = value > -100;              // -127 значит "не отвечает"
  // Ровно 85 датчик отдаёт сразу после включения, пока ещё ничего не измерил
  bool notReady = value == 85 && sensorValue < 80;
  if (answered && !notReady) {
    sensorValue = value;
    sensorAt = millis();
  }
  sensors.requestTemperatures();             // просим следующее измерение, не ждём
}

// ---------- Часы ----------

RTC_DS3231 rtc;
bool clockFound = false;
bool clockWrong = false;  // батарейка садилась, время надо выставить
DateTime clockNow;
portMUX_TYPE clockLock = portMUX_INITIALIZER_UNLOCKED;  // не читать время, пока его записывают
const char* clockProblem = "ищу...";
int clockTries = 0;

// Новое время кладём сюда, а в часы его запишет поток, который с ними общается
DateTime clockToSet;
bool clockSetRequested = false;

void setClock(DateTime time) {
  portENTER_CRITICAL(&clockLock);
  clockToSet = time;
  clockSetRequested = true;
  portEXIT_CRITICAL(&clockLock);
}

bool clockAnswers() {
  Wire.beginTransmission(0x68);  // есть ли кто-нибудь по адресу часов
  return Wire.endTransmission() == 0;
}

// Часы молчат: выясняем почему. На модуле часов стоят резисторы, которые держат
// обе линии в "единице". Если на линии ноль, туда ничего не доходит
void findClockProblem() {
  Wire.end();
  pinMode(PIN_SDA, INPUT_PULLDOWN);
  pinMode(PIN_SCL, INPUT_PULLDOWN);
  delay(2);
  bool data = digitalRead(PIN_SDA) == HIGH;
  bool tact = digitalRead(PIN_SCL) == HIGH;

  if (!data && !tact) clockProblem = "нет питания часов";
  else if (!data) clockProblem = "нет связи по D21";
  else if (!tact) clockProblem = "нет связи по D22";
  else {
    Wire.begin(PIN_SCL, PIN_SDA);  // пробуем наоборот
    clockProblem = clockAnswers() ? "D21 и D22 наоборот" : "провода есть, молчат";
    Wire.end();
  }
  Wire.begin(PIN_SDA, PIN_SCL);
}

void readClock() {
  if (!clockAnswers()) {
    clockFound = false;
    clockSetRequested = false;
    if (clockTries++ % 3 == 0) findClockProblem();  // раз в три секунды
    return;
  }
  portENTER_CRITICAL(&clockLock);
  bool set = clockSetRequested;
  DateTime newTime = clockToSet;
  clockSetRequested = false;
  portEXIT_CRITICAL(&clockLock);
  if (set) rtc.adjust(newTime);

  clockWrong = rtc.lostPower();
  DateTime now = rtc.now();
  portENTER_CRITICAL(&clockLock);
  clockNow = now;
  portEXIT_CRITICAL(&clockLock);
  clockFound = true;  // только теперь: время уже прочитано, автостарт не увидит старое
}

DateTime getClock() {
  portENTER_CRITICAL(&clockLock);
  DateTime now = clockNow;
  portEXIT_CRITICAL(&clockLock);
  return now;
}

// ---------- Кнопки ----------

struct PanelButton {
  int pin;
  bool pressed;             // проверенное состояние
  bool lastReading;
  unsigned long changedAt;
  int count;                // сколько раз нажали
};
PanelButton heatButton = {PIN_HEAT_BUTTON, false, false, 0, 0};
PanelButton airButton = {PIN_AIR_BUTTON, false, false, 0, 0};

// Возвращает true один раз, в момент нажатия
bool readButton(PanelButton& b) {
  bool reading = digitalRead(b.pin) == LOW;  // нажата = соединена с GND
  if (reading != b.lastReading) {
    b.lastReading = reading;
    b.changedAt = millis();
  }
  // Верим, только если состояние держится 30 мс: контакты дребезжат
  if (reading == b.pressed || millis() - b.changedAt < 30) return false;
  b.pressed = reading;
  if (b.pressed) b.count++;
  return b.pressed;
}

// ---------- Реле ----------

bool heatRelay = false, airRelay = false;

void setHeatRelay(bool on) {
  heatRelay = on;
  digitalWrite(PIN_HEAT_RELAY, on ? RELAY_ON : RELAY_OFF);
}

void setAirRelay(bool on) {
  airRelay = on;
  digitalWrite(PIN_AIR_RELAY, on ? RELAY_ON : RELAY_OFF);
}

// ---------- Всё вместе ----------

void slowDevicesTask(void*);

void startHardware() {
  // Сначала уровень "выключено", потом выход: иначе реле щёлкнет при старте
  setHeatRelay(false);
  setAirRelay(false);
  pinMode(PIN_HEAT_RELAY, OUTPUT);
  pinMode(PIN_AIR_RELAY, OUTPUT);

  pinMode(PIN_HEAT_BUTTON, INPUT_PULLUP);
  pinMode(PIN_AIR_BUTTON, INPUT_PULLUP);

  Wire.begin(PIN_SDA, PIN_SCL);
  rtc.begin();

  sensors.begin();
  sensors.setWaitForConversion(false);  // не ждать 0,75 секунды
  sensors.requestTemperatures();

  // Запускаем поток, который сам опрашивает датчик и часы
  xTaskCreatePinnedToCore(slowDevicesTask, "devices", 4096, NULL, 1, NULL, 1);
}

// Один опрос датчика и часов. Если провод оборван, может занять больше секунды
void readSlowDevices() {
  readSensor();
  readClock();
}

// Отдельный поток, как worker в Node.js: пока он ждёт часы, экран работает
void slowDevicesTask(void*) {
  for (;;) {
    readSlowDevices();
    delay(1000);
  }
}
