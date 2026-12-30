// Nextion UI assets: image IDs, font IDs, RGB565 colors, and ring tick coordinates
#pragma once
#include <Arduino.h>

// Nextion image IDs
const int PIC_MAIN = 8, PIC_PAGE = 9;
const int RING_BLUE = 10, RING_YELLOW = 11, RING_ORANGE = 12, RING_GREEN = 13;
const int BTN = 14, BTN_ACTIVE = 15, BTN_GREEN = 16, BTN_RED = 17, BTN_INFO = 18;
const int PIC_ICONS = 19;

// Nextion font IDs and RGB565 colors
const int SMALL = 0, BIG = 1;
const int WHITE = 65535, GREY = 40377, GREEN = 13967;

// Coordinates of the 36 ring segments (x, y, w, h) inside the 126x126 ring sprite
const uint8_t TICKS[36][4] = {
  {64, 4, 6, 8}, {73, 5, 7, 9}, {82, 8, 8, 9}, {90, 13, 8, 9}, {97, 19, 9, 9}, {103, 27, 9, 8},
  {107, 35, 10, 8}, {111, 45, 9, 7}, {113, 55, 9, 6}, {113, 64, 9, 6}, {111, 73, 9, 7}, {107, 82, 10, 8},
  {103, 90, 9, 8}, {97, 97, 9, 9}, {90, 103, 8, 9}, {82, 108, 8, 9}, {73, 111, 7, 9}, {64, 113, 6, 8},
  {55, 113, 6, 8}, {45, 111, 7, 9}, {35, 108, 8, 9}, {27, 103, 8, 9}, {19, 97, 9, 9}, {13, 90, 9, 8},
  {8, 82, 10, 8}, {5, 73, 9, 7}, {3, 64, 9, 6}, {3, 55, 9, 6}, {5, 45, 9, 7}, {8, 35, 10, 8},
  {13, 27, 9, 8}, {19, 19, 9, 9}, {27, 13, 8, 9}, {35, 8, 8, 9}, {45, 5, 7, 9}, {55, 4, 6, 8}};
