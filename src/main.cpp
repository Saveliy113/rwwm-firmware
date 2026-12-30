// Firmware entry point: setup(), main loop(), watchdog, display discovery,
// and OTA updates for both ESP32 and Nextion display from GitHub
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <HTTPUpdate.h>
#include <Preferences.h>
#include <esp_task_wdt.h>
#include "pins.h"
#include "display.h"
#include "ui.h"

const String MY_VERSION = "0.4.1";
const String REPO = "https://raw.githubusercontent.com/Saveliy113/rwwm-firmware/main/";

// Built-in ESP32 root certificate bundle to verify GitHub HTTPS responses
extern const uint8_t certs[] asm("_binary_x509_crt_bundle_start");

Preferences memory;     // persistent NVS storage for OTA state ("renew" namespace)

// ---------- GitHub ----------

// Function to download a small text file from GitHub; returns empty string on error
String readFile(String name) {
  WiFiClientSecure client;
  client.setCACertBundle(certs);
  HTTPClient http;
  http.begin(client, REPO + name);

  String text = "";
  int code = http.GET();
  if (code == 200) {
    text = http.getString();
    text.trim();
  } else {
    Serial.println(name + " error: " + String(code));
  }
  http.end();
  return text;
}

void updateFirmware(String version) {
  WiFiClientSecure client;
  client.setCACertBundle(certs);

  // Callback invoked periodically by httpUpdate during download
  static int shown;
  shown = -1;
  httpUpdate.onProgress([](int done, int total) {
    int percent = (int64_t)done * 100 / total;
    if (percent >= shown + 5 || shown < 0) {
      shown = percent;
      setStatus("Обновление " + String(percent) + "%. Не выключайте");
    }
  });

  httpUpdate.update(client, REPO + "firmware-" + version + ".bin");

  // Reached only if firmware update failed (success reboots automatically)
  Serial.println("Update failed: " + httpUpdate.getLastErrorString());
  setStatus("Ошибка обновления");
}

// ---------- Display communication and upload ----------

// Function to listen to the display for `time` ms; prints non-ASCII bytes as [XX]
String readDisplay(unsigned long time) {
  String answer = "";
  unsigned long start = millis();
  while (millis() - start < time) {
    while (Serial2.available()) {
      int c = Serial2.read();
      if (c >= 32 && c < 127) {
        answer += (char)c;
      } else {
        char hex[5];
        snprintf(hex, sizeof(hex), "[%02X]", c);
        answer += hex;
      }
    }
    delay(1);
  }
  return answer;
}

// Searching for a display
bool findDisplay() {
  // Nextion display data-transfer speeds
  long speeds[] = {9600, 115200, 2400, 4800, 19200, 31250, 38400,
                   57600, 230400, 250000, 256000, 512000, 921600};

  // Checking on which speed display replies
  for (long speed : speeds) {
    // Reopen UART2 at the candidate speed (8N1, RX=16, TX=17) and forward bytes immediately (no FIFO batching)
    Serial2.flush();
    Serial2.end();
    Serial2.begin(speed, SERIAL_8N1, PIN_DISPLAY_RX, PIN_DISPLAY_TX);
    Serial2.setRxFIFOFull(1);
    delay(100);

    // Clear buffer, exit Nextion special/reparse mode if stuck, and send handshake
    sendCommand("");
    sendCommand("DRAKJHSUYDGBNCJHGJKSHBDN");
    sendCommand("connect");
    String answer = readDisplay(500);

    // No "comok" reply: retry with broadcast greeting (FF FF + connect)
    if (answer.indexOf("comok") < 0) {
      Serial2.print("\xFF\xFF");
      sendCommand("connect");
      answer += readDisplay(500);
    }
    Serial.println("Speed " + String(speed) + ": " + answer);

    // Display replied "comok": send a dummy command (first after connect can be lost) and drain response
    if (answer.indexOf("comok") >= 0) {
      Serial.println("Display found: " + String(speed));
      sendCommand("");
      sendCommand("bs=42");
      Serial.println("After connect: " + readDisplay(200));
      return true;
    }
  }

  // Returning false if display did not reply
  Serial.println("Display not found");
  return false;
}

// Function to wait up to 10 s for the 0x05 ACK byte ("ready for next chunk")
bool displayReady() {
  String other = "";  // unexpected bytes received instead of 0x05
  unsigned long start = millis();
  while (millis() - start < 10000) {
    if (Serial2.available()) {
      int c = Serial2.read();
      if (c == 0x05) return true;
      if (other.length() < 200) other += String(c, HEX) + " ";
    } else {
      delay(1);
    }
  }
  Serial.println("Display does not answer, got: " + other);
  return false;
}

// Function to switch the display into .tft upload mode at 115200 baud
bool startUpload(int size) {
  for (int attempt = 1; attempt <= 3; attempt++) {
    if (!findDisplay()) continue;

    sendCommand("sleep=0");  // sleeping display ignores upload commands
    sendCommand("dim=100");
    Serial.println("Before upload: " + readDisplay(500));

    sendCommand("whmi-wri " + String(size) + ",115200,0");
    Serial2.flush();
    Serial2.updateBaudRate(115200);
    if (displayReady()) return true;
  }
  return false;
}

bool updateDisplay(String version) {
  static uint8_t block[4096];
  int size = 0;   // total file size, bytes
  int sent = 0;   // bytes already accepted by the display
  int shown = 0;

  for (int attempt = 1; attempt <= 30; attempt++) {
    WiFiClientSecure client;
    client.setCACertBundle(certs);
    HTTPClient http;
    http.begin(client, REPO + "display-" + version + ".tft");
    if (sent > 0) http.addHeader("Range", "bytes=" + String(sent) + "-");

    int code = http.GET();
    if (code != (sent > 0 ? 206 : 200)) {
      Serial.println("Display file error: " + String(code));
      http.end();
      delay(2000);
      continue;
    }

    if (size == 0) {
      size = http.getSize();
      if (!startUpload(size)) return false;
      // Mark display as broken so an interrupted upload resumes on next boot
      memory.putString("display", "broken");
    }

    Stream* stream = http.getStreamPtr();
    stream->setTimeout(10000);

    while (sent < size) {
      int part = min(4096, size - sent);
      if ((int)stream->readBytes(block, part) != part) break;

      Serial2.write(block, part);
      if (!displayReady()) return false;

      sent += part;
      int percent = sent * 100 / size;
      if (percent != shown) {
        shown = percent;
        Serial.println("Display " + String(percent) + "%");
      }
    }
    http.end();

    if (sent == size) return true;
    Serial.println("Connection lost, continue...");
  }
  return false;
}

// ---------- OTA updates ----------

bool connectWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;

  setStatus("Подключаюсь к Wi-Fi...");
  WiFi.disconnect();
  startWifi();
  for (int i = 0; i < 50 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  return WiFi.status() == WL_CONNECTED;
}

// Function to compare semver strings (returns true only if a > b to avoid GitHub cache downgrades)
bool isNewer(String a, String b) {
  int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
  sscanf(a.c_str(), "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b.c_str(), "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++) {
    if (x[i] != y[i]) return x[i] > y[i];
  }
  return false;
}

bool afterUpdate = false;  // true right after rebooting from a firmware update

// Function to run the full update flow and return a status message for the screen
String checkUpdates() {
  bool restarted = afterUpdate;
  afterUpdate = false;
  if (!connectWifi()) return "Нет Wi-Fi";

  setStatus("Проверяю...");
  String version = readFile("version.txt");
  String display = readFile("display.txt");
  String myDisplay = memory.getString("display", "none");
  Serial.println("ESP32: " + MY_VERSION + ", on GitHub: " + version);
  Serial.println("Display: " + myDisplay + ", on GitHub: " + display);
  if (version == "" || display == "") return "Сервер недоступен";

  // 1. Update ESP32 firmware first; after reboot it resumes to update the display
  if (isNewer(version, MY_VERSION)) {
    // Guard against reboot loops if the downloaded binary does not bump MY_VERSION
    if (restarted && version == memory.getString("tried", "")) return "Новая версия не установилась";
    memory.putString("tried", version);
    memory.putBool("continue", true);
    updateFirmware(version);
    memory.putBool("continue", false);  // reached only on update error
    return "Ошибка обновления";
  }

  // 2. Update Nextion display firmware next
  if (isNewer(display, myDisplay)) {
    setStatus("Обновляю экран...");
    if (!updateDisplay(display)) return "Ошибка обновления";
    memory.putString("display", display);
    Serial.println("Display updated!");
    return "Экран обновлён";
  }

  return "Обновлений нет";
}

// Function to reload page 1 if open so the display sends MAIN and triggers a full redraw
void reopenMainPage() {
  if (askPage() == 1) sendCommand("page 1");
}

// Function to run OTA safely: disable WDT, stop wash/relays, check/apply updates, restore display
void runUpdate() {
  disableLoopWDT();  // updates can take minutes and would otherwise trip the watchdog
  // Panel buttons are blocked during OTA, so turn everything off first
  stopWash(IDLE);
  washStep();
  if (displayOpened && page != PAGE_UPDATE) openPage(PAGE_UPDATE);
  String result = checkUpdates();
  setStatus(result);

  // Display upload may change UART sync, so re-detect the display afterwards
  if (result == "Ошибка обновления" || result == "Экран обновлён") {
    displayOpened = false;
    for (int i = 0; i < 3; i++) {
      delay(5000);
      if (findDisplay()) break;
    }
    reopenMainPage();
  }
  readDisplayInput();
  touchCount = 0;         // discard touches buffered during OTA
  updatePressed = false;
  enableLoopWDT();
}

// ---------- Startup and main loop ----------

bool continueUpdate = false;  // resume OTA update after startup

void setup() {
  Serial.begin(115200);
  Serial.println("My version: " + MY_VERSION);
  versionText = MY_VERSION;
  startHardware();
  loadSettings();
  memory.begin("renew");

  delay(1000);   // give the display time to power up
  if (!findDisplay()) findDisplay();
  reopenMainPage();

  // Resume if we just updated ESP32 firmware or a display upload was interrupted
  afterUpdate = memory.getBool("continue", false);
  continueUpdate = afterUpdate || memory.getString("display", "none") == "broken";
  memory.putBool("continue", false);
  if (continueUpdate) {
    page = PAGE_UPDATE;
  }

  // Watchdog: reboot ESP32 (turning both relays off) if loop() stalls for 15 s
  esp_task_wdt_init(15, true);
  enableLoopWDT();
  Serial.println("Ready");
}

// Main loop (keep non-blocking; equivalent to Node.js event loop)
void loop() {
  // Track worst-case loop() duration for the diagnostic page
  static unsigned long lastLoop = millis();
  longestPause = max(longestPause, (int)(millis() - lastLoop));
  lastLoop = millis();

  // Handle incoming display bytes and full redraw when display sends MAIN
  readDisplayInput();

  if (mainPageOpened) {
    mainPageOpened = false;
    displayOpened = true;
    touchCount = 0;
    sendCommand("sendxy=1");  // enable touch coordinate reporting
    drawPage();
  }

  // Wait up to 15 s for the display so update status messages are visible
  if (continueUpdate && (displayOpened || millis() > 15000)) {
    continueUpdate = false;
    updatePressed = true;
  }

  // Never start a pending update while a wash cycle is active
  if (washActive()) updatePressed = false;

  // Process screen touches and trigger OTA update if requested
  bool update = handleTouches();
  if (update || updatePressed) runUpdate();

  // Handle physical buttons, diagnostic page, and Wi-Fi captive portal
  handlePanelButtons();
  if (displayOpened && page == PAGE_CHECK) updateCheckPage();
  handlePortal();

  // Skip autostart while editing auto/date settings or waiting to resume an update
  if (page != PAGE_AUTO && page != PAGE_DATE && !continueUpdate) checkAutoStart();
  if (page == PAGE_QR && washActive()) openPage(PAGE_MAIN);  // autostart closes Wi-Fi setup

  // Run wash state machine/relays, refresh UI, and save debounced settings
  washStep();
  updatePage();
  saveSettings();
  delay(1);
}
