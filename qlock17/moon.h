// Mondkalender: Phase aus der Uhrzeit berechnen und zeichnen. Ohne Arduino testbar.
#pragma once
#include <math.h>
#include <stdint.h>
#include "layout.h"

constexpr float MOON_MONTH = 29.530588861f;             // Tage von Neumond zu Neumond
constexpr double MOON_MONTH_S = 29.530588861 * 86400;   // dasselbe in Sekunden
constexpr int64_t MOON_EPOCH = 1796798847;              // mittlerer Neumond: 9.12.2026, 06:47 UTC

// Tage seit Neumond. Gerechnet wird mit dem Durchschnittsmond, der echte kann um bis zu
// 14 Stunden abweichen.
inline float moonAge(int64_t utc) {
  double s = fmod(double(utc - MOON_EPOCH), MOON_MONTH_S);
  if (s < 0) s += MOON_MONTH_S;
  return float(s / 86400);
}

// Zeichnet die Mondscheibe. Zunehmend leuchtet die rechte Seite, abnehmend die linke.
// dark: Farbwert der dunklen Seite (0 bis 255)
inline void drawMoon(Frame& f, float age, uint8_t dark) {
  constexpr float R = N / 2.0f;
  constexpr int MID = N / 2;
  const float phase = 2 * float(M_PI) * age / MOON_MONTH;
  const float edge = cosf(phase);
  const bool waxing = phase < float(M_PI);
  const bool newMoon = age < 0.4f || age > MOON_MONTH - 0.4f;
  f.clear();
  for (int r = 0; r < N; r++)
    for (int c = 0; c < N; c++) {
      const float x = c - MID, y = r - MID;
      if (x * x + y * y > R * R) continue;
      const float w = sqrtf(R * R - y * y) + 0.5f;      // halbe Breite der Scheibe in dieser Zeile
      float k = (waxing ? x : -x) - w * edge + 0.5f;    // gebogene Schattenkante, weich auslaufend
      k = newMoon || k < 0 ? 0 : k > 1 ? 1 : k;
      const uint8_t v = uint8_t(dark + (255 - dark) * k);
      f.set(r, c, {v, v, v});
    }
}

// Farbwert der dunklen Seite: MOON_DARK, aber so hell, dass die LEDs bei dieser
// Helligkeit nicht durch Abrunden ausgehen.
inline uint8_t moonDark(float scale) {
  const float v = MOON_DARK * 255, least = scale > 0 ? 1.02f / scale : 255;
  return uint8_t(v > least ? v : least > 254 ? 254 : ceilf(least));
}
