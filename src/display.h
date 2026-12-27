// Связь с экраном Nextion: отправка команд и приём нажатий
#pragma once
#include <Arduino.h>

// Одно касание: где и что произошло (нажали или отпустили)
struct Touch {
  int x, y;
  bool pressed;
};

Touch touches[8];           // очередь касаний, которые ещё не обработали
int touchCount = 0;
bool mainPageOpened = false;  // экран прислал MAIN: можно рисовать
bool updatePressed = false;   // UPDATE от старой версии экрана
int pageNumber = -1;          // ответ экрана на вопрос "какая страница открыта"

uint8_t inputBytes[80];     // байты текущего сообщения от экрана
int inputLength = 0;
int pressCount = 0;         // сколько раз экран сообщил "нажали" и "отпустили"
int releaseCount = 0;
int bytesSinceSync = 0;     // сколько отправили с последней проверки

// Отправить команду. Каждая команда Nextion кончается тремя байтами FF
void sendCommand(String command) {
  Serial2.print(command);
  Serial2.print("\xFF\xFF\xFF");
}

// Разбираем один байт от экрана. Смотрим на КОНЕЦ того, что пришло: если перед
// сообщением попал лишний байт (помеха), само сообщение не пропадёт
void readByte(uint8_t c) {
  if (inputLength >= (int)sizeof(inputBytes)) inputLength = 0;
  inputBytes[inputLength++] = c;

  // Слово и перевод строки: MAIN или UPDATE
  if (c == '\n') {
    String text = "";
    for (int i = 0; i < inputLength; i++) {
      if (inputBytes[i] >= 32 && inputBytes[i] < 127) text += (char)inputBytes[i];
    }
    bool isMain = text.endsWith("MAIN"), isUpdate = text.endsWith("UPDATE");
    if (!isMain && !isUpdate) return;  // это не слово, а число 10 внутри координат
    Serial.println("From display: " + text);
    if (isMain) mainPageOpened = true;
    if (isUpdate) updatePressed = true;
    inputLength = 0;
    return;
  }

  // Все остальные сообщения кончаются на FF FF FF
  if (inputLength < 3) return;
  const uint8_t* end = inputBytes + inputLength;  // сразу за последним байтом
  if (end[-1] != 0xFF || end[-2] != 0xFF || end[-3] != 0xFF) return;

  if (inputLength >= 9 && end[-9] == 0x67) {
    // 67 xx xx yy yy 01 FF FF FF: касание
    bool pressed = end[-4] == 1;
    if (pressed) pressCount++;
    else releaseCount++;
    if (touchCount < 8) touches[touchCount++] = {end[-8] * 256 + end[-7], end[-6] * 256 + end[-5], pressed};
  } else if (inputLength >= 5 && end[-5] == 0x66) {
    pageNumber = end[-4];  // 66 nn FF FF FF: номер открытой страницы
  } else if (inputLength == 4 && end[-4] != 0x01 && end[-4] <= 0x24) {
    Serial.println("Display error: " + String(end[-4], HEX));
  }
  inputLength = 0;
}

void readDisplayInput() {
  while (Serial2.available()) readByte(Serial2.read());
}

// Спрашиваем номер страницы и ждём ответ. Экран отвечает по порядку,
// поэтому ответ значит, что все прошлые команды он уже выполнил
int askPage() {
  pageNumber = -1;
  sendCommand("sendme");
  unsigned long start = millis();
  while (pageNumber < 0 && millis() - start < 300) {
    readDisplayInput();
    delay(1);
  }
  bytesSinceSync = 0;
  return pageNumber;
}

// Команда рисования. Память экрана под команды всего 1024 байта,
// поэтому каждые 500 байт ждём, пока он их выполнит
void draw(String command) {
  if (bytesSinceSync + (int)command.length() + 3 > 500) askPage();
  sendCommand(command);
  bytesSinceSync += command.length() + 3;
}
