// Ausschalten wie ein alter Röhrenmonitor. Ohne Arduino testbar.
#pragma once
#include <math.h>
#include "layout.h"

// Zeichnet ein Bild der Animation. last = letztes Bild vor dem Ausschalten, p = 0 (Start) bis 1
// (dunkel). Rückgabe: Faktor für die Helligkeit.
inline float crtOff(Frame& out, const Frame& last, float p) {
  constexpr float SQUEEZED = 0.31f, FLASHED = 0.41f, DOT = 0.66f;   // Enden der ersten drei Phasen
  constexpr float FLASH = 1.5f;                                     // Blitz etwas heller als das Bild
  constexpr int MID = N / 2;
  out.clear();
  if (p >= 1) return 0;

  if (p < SQUEEZED) {            // 1. Bild staucht sich zur mittleren Zeile und wird weiß
    float q = p / SQUEEZED;
    q *= q;                      // langsam anfangen, dann beschleunigen
    for (int r = 0; r < N; r++) {
      const int to = MID + int(lroundf((r - MID) * (1 - q)));
      for (int c = 0; c < N; c++) {
        const Rgb& s = last.px[r][c];
        if (!(s.r | s.g | s.b)) continue;
        out.set(to, c, {uint8_t(s.r + (255 - s.r) * q), uint8_t(s.g + (255 - s.g) * q),
                        uint8_t(s.b + (255 - s.b) * q)});
      }
    }
    return 1;
  }

  int half = MID;                // 2. volle Linie blitzt auf
  float level = FLASH;
  if (p >= DOT) {                // 4. Punkt glimmt nach
    const float q = (p - DOT) / (1 - DOT);
    half = 0;
    level = FLASH * (1 - q) * (1 - q);
  } else if (p >= FLASHED) {     // 3. Linie zieht sich zum Punkt zusammen
    half = int(lroundf(MID * (1 - (p - FLASHED) / (DOT - FLASHED))));
  }
  for (int c = MID - half; c <= MID + half; c++) out.set(MID, c, WHITE);
  return level;
}
