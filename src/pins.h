// Hardware pin mapping and relay active levels
#pragma once
#include <Arduino.h>

// Water temperature sensor (DS18B20) and RTC clock (DS3231, I2C)
const int PIN_SENSOR = 19;
const int PIN_SDA = 21, PIN_SCL = 22;

// Panel buttons (active LOW, INPUT_PULLUP)
const int PIN_HEAT_BUTTON = 32, PIN_AIR_BUTTON = 33;

// Relays and active level (swap LOW/HIGH if a relay switches inversely)
const int PIN_HEAT_RELAY = 25, PIN_AIR_RELAY = 26;
const int RELAY_ON = LOW, RELAY_OFF = HIGH;

// Nextion display (UART2)
const int PIN_DISPLAY_RX = 16, PIN_DISPLAY_TX = 17;
