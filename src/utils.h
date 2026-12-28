// Small formatting helpers
#pragma once
#include <Arduino.h>

// Format minutes as text, e.g. 30 -> "30 мин", 90 -> "1 ч 30 мин", 120 -> "2 часа"
// Integer division (minutes / 60) drops the remainder; plural rules cover 1..8 hours
String durationText(int minutes) {
  int h = minutes / 60, m = minutes % 60;
  if (h == 0) return String(m) + " мин";
  if (m > 0) return String(h) + " ч " + String(m) + " мин";
  return String(h) + (h == 1 ? " час" : h < 5 ? " часа" : " часов");
}

// Pad single-digit number with a leading zero (7 -> "07")
String twoDigits(int n) {
  return (n < 10 ? "0" : "") + String(n);
}
