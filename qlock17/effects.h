// Überblenden und Ausschalten wie ein alter Röhrenmonitor. Ohne Arduino testbar.
#pragma once
#include <math.h>
#include "layout.h"

// Überblendet jede LED einzeln vom alten zum neuen Bild. Wörter, die in beiden Bildern
// leuchten, bleiben dadurch ruhig stehen.
class CrossFade {
 public:
  bool active() const { return active_; }

  // f: gewünschtes Bild, wird durch das überblendete ersetzt. snap = sofort umschalten.
  void apply(Frame& f, uint32_t now, bool snap) {
    if (snap) {
      to_ = f;
      active_ = false;
      return;
    }
    if (memcmp(&f, &to_, sizeof f) != 0) {
      if (active_) mix(from_, from_, to_, progress(now));   // mitten im Überblenden neu ansetzen
      else from_ = to_;
      to_ = f;
      start_ = now;
      active_ = true;
    }
    if (!active_) return;
    const float p = progress(now);
    if (p >= 1) active_ = false;
    else mix(f, from_, to_, p);
  }

 private:
  float progress(uint32_t now) const {
    const float p = float(now - start_) / CHANGE_MS;
    return p > 1 ? 1 : p;
  }
  static void mix(Frame& out, const Frame& a, const Frame& b, float p) {
    const int k = int(p * 256);      // ganzzahlig, weil der ESP8266 Kommazahlen langsam rechnet
    for (int r = 0; r < N; r++)
      for (int c = 0; c < N; c++) {
        const Rgb x = a.px[r][c], y = b.px[r][c];
        out.px[r][c] = {uint8_t(x.r + (y.r - x.r) * k / 256), uint8_t(x.g + (y.g - x.g) * k / 256),
                        uint8_t(x.b + (y.b - x.b) * k / 256)};
      }
  }
  Frame from_{}, to_{};
  uint32_t start_ = 0;
  bool active_ = false;
};

// Zeichnet ein Bild der Ausschalt-Animation. last = letztes Bild vor dem Ausschalten, p = 0 (Start) bis 1
// (dunkel). imageScale = Helligkeit des letzten Bilds, flashScale = Helligkeit des Blitzes.
// Rückgabe: Helligkeit für dieses Bild.
inline float crtOff(Frame& out, const Frame& last, float p, float imageScale, float flashScale) {
  constexpr float SQUEEZED = 0.31f, FLASHED = 0.41f, DOT = 0.66f;   // Enden der ersten drei Phasen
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
    return imageScale;
  }

  int half = MID;                // 2. volle Linie blitzt auf
  float level = flashScale;
  if (p >= DOT) {                // 4. Punkt glimmt nach
    const float q = (p - DOT) / (1 - DOT);
    half = 0;
    level = flashScale * (1 - q) * (1 - q);
  } else if (p >= FLASHED) {     // 3. Linie zieht sich zum Punkt zusammen
    half = int(lroundf(MID * (1 - (p - FLASHED) / (DOT - FLASHED))));
  }
  for (int c = MID - half; c <= MID + half; c++) out.set(MID, c, WHITE);
  return level;
}
