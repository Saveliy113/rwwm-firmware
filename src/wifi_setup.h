// Подключение к Wi-Fi с телефона. Плата сама становится точкой доступа RENEW,
// телефон подключается к ней и открывает страничку, где выбирают сеть
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_wifi.h>

const char* PORTAL_NAME = "RENEW";
String portalPassword = "";   // каждый раз новый, виден только на экране

enum WifiStep { PORTAL_OFF, PORTAL_WAIT, PORTAL_SAVED, PORTAL_CONNECTING, PORTAL_DONE };
WifiStep wifiStep = PORTAL_OFF;
unsigned long wifiStepAt = 0;
String wifiError = "";
String newName = "", newPassword = "";

WebServer server(80);
DNSServer dns;

void setWifiStep(WifiStep step) {
  wifiStep = step;
  wifiStepAt = millis();
}

// Интернет нужен только для обновления, поэтому обычно Wi-Fi выключен.
// Иначе без точки доступа плата искала бы её без конца
unsigned long wifiStartedAt = 0;

void startWifi() {
  if (WiFi.status() == WL_CONNECTED) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin();  // подключается в фоне к сети, которую помнит
  wifiStartedAt = millis();
}

void stopWifi() {
  if (WiFi.getMode() != WIFI_MODE_NULL) WiFi.disconnect(true);  // true: выключить совсем
}

// Имя сети, которую плата помнит
String savedNetwork() {
  wifi_config_t config = {};
  if (esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK) return "";
  char name[33] = "";
  memcpy(name, config.sta.ssid, 32);
  return name;
}

// ---------- Страничка для телефона ----------

// Чужое имя сети может содержать < или ", и страничка сломается
String safeHtml(String text) {
  text.replace("&", "&amp;");
  text.replace("<", "&lt;");
  text.replace(">", "&gt;");
  text.replace("\"", "&quot;");
  return text;
}

String portalPage(String message, bool form) {
  String html =
      "<!DOCTYPE html><html lang=ru><head><meta charset=utf-8>"
      "<meta name=viewport content='width=device-width,initial-scale=1'><title>RENEW</title><style>"
      "body{font:18px sans-serif;background:#0e141d;color:#fff;margin:0;padding:24px;max-width:420px}"
      "label{display:block;margin:18px 0 6px;color:#9ab0c8}"
      "select,input,button{box-sizing:border-box;width:100%;padding:14px;font-size:18px;border-radius:8px;"
      "border:1px solid #2c7fc6;background:#132738;color:#fff}"
      "button{margin-top:24px;background:#1b7f4b;border-color:#2fce7f}</style></head><body><h2>RENEW</h2>";
  html += "<p>" + message + "</p>";
  if (form) {
    html += "<form method=post action=/save><label>Сеть Wi-Fi</label><select name=name>";
    int count = WiFi.scanComplete();
    for (int i = 0; i < count; i++) {
      String name = safeHtml(WiFi.SSID(i));
      if (name.length() > 0) html += "<option value=\"" + name + "\">" + name + "</option>";
    }
    html += "</select><label>Или впишите имя сети сами</label><input name=other maxlength=32 autocapitalize=off>"
            "<label>Пароль сети</label><input name=password maxlength=63 autocapitalize=off autocomplete=off>"
            "<button>Подключить</button></form>";
  }
  return html + "</body></html>";
}

void sendPage(String message, bool form) {
  server.send(200, "text/html; charset=utf-8", portalPage(message, form));
}

void handleSave() {
  String name = server.arg("other");
  if (name.length() == 0) name = server.arg("name");
  String password = server.arg("password");
  if (name.length() == 0 || name.length() > 32) {
    sendPage("Выберите сеть или впишите её имя.", true);
    return;
  }
  if (password.length() > 0 && (password.length() < 8 || password.length() > 63)) {
    sendPage("В пароле Wi-Fi должно быть от 8 до 63 символов.", true);
    return;
  }
  newName = name;
  newPassword = password;
  sendPage("Подключаюсь. Результат смотрите на экране мойки.", false);
  setWifiStep(PORTAL_SAVED);
}

// ---------- Точка доступа ----------

void startPortal() {
  wifiError = "";
  portalPassword = String((int)(10000000 + esp_random() % 90000000));
  WiFi.disconnect();                // не искать старую сеть, пока настраиваем новую
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(PORTAL_NAME, portalPassword.c_str());
  WiFi.scanNetworks(true);          // ищем сети в фоне
  dns.start(53, "*", WiFi.softAPIP());  // любой адрес ведёт к нам, и телефон сам покажет страничку

  static bool ready = false;        // адреса странички описываем один раз
  if (!ready) {
    server.on("/", []() { sendPage("Выберите сеть, к которой подключить мойку.", true); });
    server.on("/save", HTTP_POST, handleSave);
    server.onNotFound([]() {
      server.sendHeader("Location", "http://192.168.4.1/");
      server.send(302, "text/plain", "");
    });
    ready = true;
  }
  server.begin();
  setWifiStep(PORTAL_WAIT);
}

void stopPortal() {
  if (wifiStep == PORTAL_OFF) return;
  bool connecting = wifiStep == PORTAL_CONNECTING || wifiStep == PORTAL_DONE;
  dns.stop();
  server.stop();
  WiFi.scanDelete();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  if (!connecting) startWifi();     // возвращаемся к сети, которую помним
  setWifiStep(PORTAL_OFF);
}

// Вызывается в каждом круге loop(), ничего не ждёт
void handlePortal() {
  if (wifiStep == PORTAL_OFF) return;
  dns.processNextRequest();
  server.handleClient();
  unsigned long passed = millis() - wifiStepAt;

  if (wifiStep == PORTAL_SAVED && passed > 1000) {  // даём ответу дойти до телефона
    WiFi.begin(newName.c_str(), newPassword.c_str());  // заодно запоминает сеть
    setWifiStep(PORTAL_CONNECTING);
  } else if (wifiStep == PORTAL_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      setWifiStep(PORTAL_DONE);
    } else if (passed > 30000) {
      WiFi.disconnect();
      wifiError = "Не вышло. Проверьте сеть и пароль";
      setWifiStep(PORTAL_WAIT);
    }
  }
}

String portalStatus() {
  if (wifiStep == PORTAL_SAVED || wifiStep == PORTAL_CONNECTING) return "Подключаюсь...";
  if (wifiStep == PORTAL_DONE) return "Подключено";
  if (wifiError != "") return wifiError;
  if (WiFi.softAPgetStationNum() > 0) return "Телефон подключен, выберите сеть";
  return "Жду телефон...";
}
