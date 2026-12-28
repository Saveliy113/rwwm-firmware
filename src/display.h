// Nextion display connection
#pragma once
#include <Arduino.h>

// Touch event
struct Touch {
  int x, y;
  bool pressed;
};

// Stores incoming touch events (press/release) from the display
// Processed in the main loop to update button states and navigation
Touch touches[8];
int touchCount = 0;           // number of queued touches waiting for handleTouches()
bool mainPageOpened = false;  // display sent MAIN (booted/reloaded, safe to draw)
bool updatePressed = false;   // triggers runUpdate() (e.g., to resume after reboot)
int pageNumber = -1;          // reply to "sendme" (-1 while waiting)

uint8_t inputBytes[80];       // raw bytes of the current incoming message
int inputLength = 0;          // how many bytes are currently in inputBytes
int pressCount = 0;           // total touch press events (for diagnostic page)
int releaseCount = 0;         // total touch release events (for diagnostic page)
int bytesSinceSync = 0;       // bytes sent since the last sendme sync check

// Send command to nextion screen.
// ** each command ends with 3 FF bytes
void sendCommand(String command) {
  Serial2.print(command);
  Serial2.print("\xFF\xFF\xFF");
}

// Function to parse one incoming byte from the display.
// Matches from the end of inputBytes so a stray noise byte does not break a message
void readByte(uint8_t c) {
  // Reset buffer if full
  if (inputLength >= (int)sizeof(inputBytes)) inputLength = 0;
  inputBytes[inputLength++] = c;

  // Text message ending with '\n': MAIN
  if (c == '\n') {
    String text = "";
    for (int i = 0; i < inputLength; i++) {
      if (inputBytes[i] >= 32 && inputBytes[i] < 127) text += (char)inputBytes[i];
    }

    if (!text.endsWith("MAIN")) return;  // likely a 0x0A byte inside binary coordinates

    Serial.println("From display: " + text);
    mainPageOpened = true;
    inputLength = 0;
    return;
  }

  // Binary messages end with three 0xFF bytes
  if (inputLength < 3) return;
  const uint8_t* end = inputBytes + inputLength;  // points right after the last byte
  if (end[-1] != 0xFF || end[-2] != 0xFF || end[-3] != 0xFF) return;

  if (inputLength >= 9 && end[-9] == 0x67) {
    // 67 xHi xLo yHi yLo 01|00 FF FF FF: touch press (01) or release (00)
    bool pressed = end[-4] == 1;
    if (pressed) pressCount++;
    else releaseCount++;
    if (touchCount < 8) {
      int x = end[-8] * 256 + end[-7];
      int y = end[-6] * 256 + end[-5];
      touches[touchCount++] = {x, y, pressed};
    }
  } else if (inputLength >= 5 && end[-5] == 0x66) {
    // 66 nn FF FF FF: current page number (reply to sendme)
    pageNumber = end[-4];
  } else if (inputLength == 4 && end[-4] != 0x01 && end[-4] <= 0x24) {
    // Single-byte Nextion error code
    Serial.println("Display error: " + String(end[-4], HEX));
  }

  inputLength = 0;
}

// Continuous polling of the serial line 
// to collect any incoming bytes from the display
void readDisplayInput() {
  while (Serial2.available()) readByte(Serial2.read());
}

// Function to request the current page number
int askPage() {
  // Reset the page number and send the "sendme" command
  pageNumber = -1;
  sendCommand("sendme");

  // Wait for the display to reply with the current page number
  unsigned long start = millis();
  while (pageNumber < 0 && millis() - start < 300) {
    readDisplayInput();
    delay(1);
  }

  // Reset the counter of sent bytes
  bytesSinceSync = 0;
  return pageNumber;
}

// Function to send a draw command without overflowing Nextion's 1024-byte buffer.
// Syncs with askPage() before exceeding 500 bytes since the last check
void draw(String command) {
  if (bytesSinceSync + (int)command.length() + 3 > 500) askPage();
  sendCommand(command);
  bytesSinceSync += command.length() + 3;
}
