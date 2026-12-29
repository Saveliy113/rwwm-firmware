// Wi-FI Connection
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <esp_wifi.h>

// Captive portal states
enum WifiStep { PORTAL_OFF, PORTAL_WAIT, PORTAL_SAVED, PORTAL_CONNECTING, PORTAL_DONE };

const char* PORTAL_NAME = "RENEW";        // hotspot SSID shown on the phone
String portalPassword = "";               // random password generated per session, shown on screen

WifiStep wifiStep = PORTAL_OFF;           // current portal step
unsigned long wifiStepAt = 0;             // timestamp when wifiStep changed, ms
String wifiError = "";                    // last connection error message for the screen
String newName = "", newPassword = "";    // credentials submitted from the phone form

DNSServer dns;                            // redirects all domains to ESP32 AP (captive portal)
WebServer server(80);                     // HTTP server for the setup page on port 80

// Function to change portal step and restart the step timer
void setWifiStep(WifiStep step) {
  wifiStep = step;
  wifiStepAt = millis();
}

// Wi-Fi is kept off outside updates/setup so the board doesn't scan continuously
unsigned long wifiStartedAt = 0;

// Function to start connecting in the background
// to the saved Wi-Fi network
void startWifi() {
  // Allow to connect to Wi-Fi
  //  only if not already connected
  if (WiFi.status() == WL_CONNECTED) return;

  // Connecting to Wi-Fi with saved credentials
  WiFi.mode(WIFI_STA);
  WiFi.begin();

  // Set Wi-Fi connection time
  wifiStartedAt = millis();
}

// Function to turn Wi-Fi radio completely off
void stopWifi() {
  if (WiFi.getMode() != WIFI_MODE_NULL) WiFi.disconnect(true);
}

// Function to read the SSID of the saved Wi-Fi network from ESP32 config
String savedNetwork() {
  wifi_config_t config = {};
  if (esp_wifi_get_config(WIFI_IF_STA, &config) != ESP_OK) return "";

  // SSID is up to 32 raw bytes (not guaranteed null-terminated), so reserve 33 for '\0'
  char name[33] = "";
  memcpy(name, config.sta.ssid, 32);
  return name;
}

// ---------- Wi-Fi connection page ----------

// Function to escape HTML special characters
String safeHtml(String text) {
  text.replace("&", "&amp;");
  text.replace("<", "&lt;");
  text.replace(">", "&gt;");
  text.replace("\"", "&quot;");
  return text;
}

// Function to generate Wi-Fi connection page
String portalPage(String message, bool form, String tone = "") {
  String cls = tone.length() > 0 ? "msg " + tone : "msg";
  String html = R"raw(<!DOCTYPE html><html lang=ru><head><meta charset=utf-8>
<meta name=viewport content='width=device-width,initial-scale=1'><title>RENEW</title><style>
:root{color-scheme:dark}*{box-sizing:border-box}
body{margin:0;min-height:100vh;padding:20px 16px;display:flex;align-items:center;justify-content:center;
font:16px/1.45 -apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;color:#eef4fb;
background:radial-gradient(circle at 50% 0%,#1a2c46 0%,#0b111a 60%)}
.card{width:100%;max-width:400px;background:#121c2b;border:1px solid #22354f;
border-radius:18px;padding:24px 20px;box-shadow:0 18px 40px rgba(0,0,0,.45)}
.head{display:flex;align-items:center;gap:12px;margin-bottom:16px}
.badge{width:44px;height:44px;border-radius:12px;display:flex;align-items:center;justify-content:center;
color:#46e09a;background:rgba(47,206,127,.12);border:1px solid rgba(47,206,127,.35)}
h1{margin:0;font-size:21px;letter-spacing:.08em;font-weight:700}
.sub{margin:2px 0 0;font-size:13px;color:#8fa6c2}
.msg{margin:0 0 18px;padding:12px 14px;border-radius:12px;font-size:14px;
background:#172538;border:1px solid #27405f;color:#d6e4f5}
.msg.err{background:#2d1920;border-color:#8a3548;color:#ffd5dd}
.msg.ok{background:#122921;border-color:#267954;color:#c7f7de}
label{display:block;margin:14px 0 6px;font-size:13px;font-weight:600;color:#9eb5cf}
select,input{width:100%;padding:13px 14px;font:inherit;font-size:16px;color:#fff;
background:#0c1522;border:1px solid #2b4464;border-radius:12px;outline:none;transition:border-color .15s,box-shadow .15s}
select:focus-visible,input:focus-visible{border-color:#3a9ae8;box-shadow:0 0 0 3px rgba(58,154,232,.22)}
.or{display:flex;align-items:center;gap:10px;margin:14px 0 2px;font-size:12px;color:#738aa6;text-transform:uppercase;letter-spacing:.06em}
.or::before,.or::after{content:'';flex:1;height:1px;background:#22354f}
.pw{position:relative}.pw input{padding-right:84px}
.eye{position:absolute;right:6px;top:6px;bottom:6px;padding:0 10px;border:0;border-radius:8px;
background:#1a2b42;color:#9eb5cf;font:inherit;font-size:13px;font-weight:600;cursor:pointer}
.eye:active{background:#243a57}
.btn{width:100%;margin-top:22px;padding:14px;border:0;border-radius:12px;cursor:pointer;
font:inherit;font-size:16px;font-weight:700;color:#062013;
background:linear-gradient(135deg,#35d88b,#1fa865);box-shadow:0 6px 18px rgba(47,206,127,.28);transition:transform .08s,filter .15s}
.btn:hover{filter:brightness(1.06)}.btn:active{transform:translateY(1px)}
.hint{margin:14px 0 0;text-align:center;font-size:12px;color:#6f86a3}
</style></head><body><main class=card>
<div class=head><div class=badge><svg viewBox='0 0 24 24' width='24' height='24' fill='none' stroke='currentColor' stroke-width='2' stroke-linecap='round' stroke-linejoin='round' aria-hidden='true'><path d='M5 12.55a11 11 0 0 1 14.08 0'/><path d='M8.53 16.11a6 6 0 0 1 6.95 0'/><line x1='12' y1='20' x2='12.01' y2='20'/></svg></div>
<div><h1>RENEW</h1><p class=sub>Настройка Wi-Fi</p></div></div>)raw";
  html += "<p class='" + cls + "'>" + message + "</p>";
  if (form) {
    html += "<form method=post action=/save><label for=n>Сеть Wi-Fi</label><select id=n name=name>";
    int count = WiFi.scanComplete();
    for (int i = 0; i < count; i++) {
      String name = safeHtml(WiFi.SSID(i));
      if (name.length() > 0) html += "<option value=\"" + name + "\">" + name + "</option>";
    }
    html += R"raw(</select><div class=or>или</div>
<label for=o>Ввести имя сети вручную</label>
<input id=o name=other maxlength=32 autocapitalize=off placeholder='Например, скрытая сеть'>
<label for=p>Пароль</label>
<div class=pw><input id=p type=password name=password maxlength=63 autocapitalize=off autocomplete=off placeholder='Минимум 8 символов'>
<button type=button class=eye onclick="var i=document.getElementById('p');var s=i.type==='password';i.type=s?'text':'password';this.textContent=s?'Скрыть':'Показать'">Показать</button></div>
<button class=btn type=submit>Подключить</button>
<p class=hint>После подключения эту страницу можно закрыть</p></form>)raw";
  }
  return html + "</main></body></html>";
}

// Function to send HTML page to client
void sendPage(String message, bool form, String tone = "") {
  server.send(200, "text/html; charset=utf-8", portalPage(message, form, tone));
}

void handleSave() {
  // If the user didn't select a network,
  // try to get it from the "other" field
  String name = server.arg("other");
  if (name.length() == 0) name = server.arg("name");

  // Getting user entered password
  String password = server.arg("password");

  // Validating credentials
  if (name.length() == 0 || name.length() > 32) {
    sendPage("Выберите сеть из списка или введите её имя.", true, "err");
    return;
  }
  if (password.length() > 0 && (password.length() < 8 || password.length() > 63)) {
    sendPage("Пароль должен содержать от 8 до 63 символов.", true, "err");
    return;
  }

  // Setting new network credentials
  newName = name;
  newPassword = password;
  sendPage("Подключаем мойку к сети. Статус смотрите на экране.", false, "ok");
  setWifiStep(PORTAL_SAVED);
}

// ---------- Hotspot ----------

// Function to start the RENEW access point, captive DNS, and setup web server
void startPortal() {
  // Generate a fresh 8-digit password
  // and stop trying to connect to the old network
  wifiError = "";
  portalPassword = String((int)(10000000 + esp_random() % 90000000));
  WiFi.disconnect();

  // Start hotspot alongside STA mode,
  // scan nearby networks in the background,
  // and hijack DNS
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(PORTAL_NAME, portalPassword.c_str());
  WiFi.scanNetworks(true);
  dns.start(53, "*", WiFi.softAPIP());

  // Register HTTP routes once
  // (onNotFound redirects any URL to the setup page)
  static bool ready = false;
  if (!ready) {
    server.on("/", []() { sendPage("Выберите Wi-Fi сеть для подключения мойки.", true); });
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

// Function to shut down the hotspot and return to normal Wi-Fi client mode
void stopPortal() {
  if (wifiStep == PORTAL_OFF) return;
  bool connecting = wifiStep == PORTAL_CONNECTING || wifiStep == PORTAL_DONE;

  // Stop DNS/HTTP servers, free scan results, and disable the access point
  dns.stop();
  server.stop();
  WiFi.scanDelete();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);

  // If the user cancelled setup, reconnect to the previously saved network
  if (!connecting) startWifi();
  setWifiStep(PORTAL_OFF);
}

// Function called on every loop() iteration to handle portal traffic and connection steps
void handlePortal() {
  if (wifiStep == PORTAL_OFF) return;
  dns.processNextRequest();
  server.handleClient();
  unsigned long passed = millis() - wifiStepAt;

  // Wait 1 s so the HTTP reply reaches the phone, then connect (also saves credentials)
  if (wifiStep == PORTAL_SAVED && passed > 1000) {
    WiFi.begin(newName.c_str(), newPassword.c_str());
    setWifiStep(PORTAL_CONNECTING);
  } else if (wifiStep == PORTAL_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) {
      setWifiStep(PORTAL_DONE);
    } else if (passed > 30000) {
      WiFi.disconnect();
      wifiError = "Не удалось подключиться. Проверьте пароль";
      setWifiStep(PORTAL_WAIT);
    }
  }
}

// Function to return status text displayed under the QR code
String portalStatus() {
  if (wifiStep == PORTAL_SAVED || wifiStep == PORTAL_CONNECTING) return "Подключение...";
  if (wifiStep == PORTAL_DONE) return "Подключено";
  if (wifiError != "") return wifiError;
  if (WiFi.softAPgetStationNum() > 0) return "Телефон подключен, выберите сеть";
  return "Ожидание телефона...";
}
