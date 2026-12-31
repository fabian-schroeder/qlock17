// Gestenerkennung aus den Rohdaten des APDS-9960. Ohne Arduino testbar.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include "config.h"

enum class Gesture { None, Left, Right, Up, Down, Near };

inline const char* gestureName(Gesture g) {
  switch (g) {
    case Gesture::Left: return "nach links";
    case Gesture::Right: return "nach rechts";
    case Gesture::Up: return "nach oben";
    case Gesture::Down: return "nach unten";
    case Gesture::Near: return "annaehern";
    default: return "keine";
  }
}

// x > 0 = rechts, y > 0 = unten, um die Einbaulage gedreht
inline Gesture direction(int x, int y, int rotation) {
  for (int i = 0; i < rotation / 90; i++) { const int t = x; x = -y; y = t; }
  if (abs(x) >= abs(y)) return x > 0 ? Gesture::Right : Gesture::Left;
  return y > 0 ? Gesture::Down : Gesture::Up;
}

// Jede Handbewegung löst höchstens eine Aktion aus, egal wie lange die Hand davor bleibt.
class GestureDetector {
 public:
  int rawX = 0, rawY = 0, peak = 0;   // für den Testmodus

  void reset() { active_ = false; }
  bool active() const { return active_; }

  // Ein Messwert der vier Fotodioden. Liefert Near, sobald die Hand lang genug nah ist.
  Gesture feed(uint8_t u, uint8_t d, uint8_t l, uint8_t r, uint32_t now) {
    if (!active_) {
      // Reißt das Signal nach dem Annähern nur kurz ab, ist es noch dieselbe Bewegung
      if (now - last_ >= 500) done_ = false;
      active_ = true; haveFirst_ = near_ = false;
      start_ = now; peak = rawX = rawY = 0;
    }
    last_ = now;
    if (u <= 10 || d <= 10 || l <= 10 || r <= 10) return Gesture::None;
    const int x = (int(l) - r) * 100 / (int(l) + r);
    const int y = (int(u) - d) * 100 / (int(u) + d);
    const int level = (int(u) + d + l + r) / 4;
    if (level > peak) peak = level;
    if (!haveFirst_) { x0_ = x; y0_ = y; haveFirst_ = true; }
    rawX = x - x0_;
    rawY = y - y0_;

    if (level < GESTURE_NEAR_LEVEL) { near_ = false; return Gesture::None; }
    if (!near_ || abs(x - nearX_) >= 25 || abs(y - nearY_) >= 25) {
      near_ = true; nearSince_ = now; nearX_ = x; nearY_ = y;
    } else if (!done_ && now - nearSince_ >= GESTURE_HOLD_MS) {
      done_ = true;
      return Gesture::Near;
    }
    return Gesture::None;
  }

  // Regelmäßig aufrufen: wertet das Wischen aus, sobald die Hand weg ist.
  Gesture finish(uint32_t now) {
    if (!active_ || now - last_ < 80) return Gesture::None;
    active_ = false;
    if (done_) return Gesture::None;
    const uint32_t duration = last_ - start_;
    if (duration < 1000 && (abs(rawX) >= 50 || abs(rawY) >= 50))
      return direction(rawX, rawY, GESTURE_ROTATION);
    return Gesture::None;
  }

 private:
  bool active_ = false, done_ = false, haveFirst_ = false, near_ = false;
  uint32_t start_ = 0, last_ = 0, nearSince_ = 0;
  int x0_ = 0, y0_ = 0, nearX_ = 0, nearY_ = 0;
};
