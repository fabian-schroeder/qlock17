// Gestenerkennung aus den Rohdaten des APDS-9960. Ohne Arduino testbar.
#pragma once
#include <math.h>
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

// x > 0 = rechts, y > 0 = unten, um die Einbaulage gedreht. Etwas schräges Wischen zählt
// noch als links oder rechts, weil nur diese beiden Richtungen gebraucht werden.
inline Gesture direction(float x, float y, int rotation) {
  for (int i = 0; i < rotation / 90; i++) { const float t = x; x = -y; y = t; }
  if (fabsf(x) >= GESTURE_SWIPE_MIN && fabsf(x) >= 0.6f * fabsf(y))
    return x > 0 ? Gesture::Right : Gesture::Left;
  if (fabsf(y) >= GESTURE_SWIPE_MIN) return y > 0 ? Gesture::Down : Gesture::Up;
  return Gesture::None;
}

// Wertet die Helligkeit der vier Fotodioden über die ganze Bewegung aus. Beim Wischen erreicht
// die Hand eine Diode früher als die gegenüberliegende. Verglichen wird deshalb der zeitliche
// Schwerpunkt der Signale, das ist unempfindlicher als nur Anfang und Ende zu betrachten.
// Jede Handbewegung löst höchstens eine Aktion aus, egal wie lange die Hand davor bleibt.
class GestureDetector {
 public:
  // Ergebnis der letzten Bewegung, für die Ausgabe im seriellen Monitor
  float x = 0, y = 0;        // Versatz in Prozent der Dauer
  int peak = 0, base = 0;    // höchster Pegel und Ruhepegel (Reflexion an der Frontscheibe)
  int count = 0;
  uint32_t duration = 0;
  const char* note = "";     // Grund, wenn nichts ausgelöst wurde
  bool finished = false;     // true, wenn gerade eine Bewegung zu Ende ging

  void reset() { active_ = false; still_ = 0; }
  bool active() const { return active_; }

  // Ein Messwert der vier Fotodioden. Near kommt sofort, Wischen am Ende der Bewegung.
  Gesture feed(uint8_t u, uint8_t d, uint8_t l, uint8_t r, uint32_t now) {
    const uint8_t v[4] = {u, d, l, r};
    const int level = (int(u) + d + l + r) / 4;
    learnBase(level, now);
    const int above = level - base;

    if (!active_) {
      if (above < START) return Gesture::None;
      // Reißt das Signal nach dem Annähern nur kurz ab, ist es noch dieselbe Bewegung
      if (now - last_ >= 500) done_ = false;
      active_ = true; near_ = false;
      start_ = last_ = now; peak = count = 0;
      for (auto& c : ch_) c = Channel();
    }
    if (above >= END) last_ = now;
    if (level > peak) peak = level;
    for (int i = 0; i < 4; i++) ch_[i].add(v[i], count);
    count++;

    if (above < GESTURE_NEAR_LEVEL) { near_ = false; return Gesture::None; }
    const int px = (int(l) - r) * 100 / (int(l) + r + 1), py = (int(u) - d) * 100 / (int(u) + d + 1);
    if (!near_ || abs(px - nearX_) >= 30 || abs(py - nearY_) >= 30) {
      near_ = true; nearSince_ = now; nearX_ = px; nearY_ = py;
    } else if (!done_ && now - nearSince_ >= GESTURE_HOLD_MS) {
      done_ = true;
      duration = now - start_;
      note = "";
      return Gesture::Near;
    }
    return Gesture::None;
  }

  // Regelmäßig aufrufen: wertet das Wischen aus, sobald die Hand weg ist.
  Gesture finish(uint32_t now) {
    finished = false;
    if (!active_ || now - last_ < 60) return Gesture::None;
    active_ = false;
    if (done_) return Gesture::None;     // war Annähern, ist schon gemeldet
    finished = true;
    duration = last_ - start_;
    x = lag(ch_[2], ch_[3]);
    y = lag(ch_[0], ch_[1]);
    if (count < 4) { note = "zu wenige Messwerte"; return Gesture::None; }
    if (duration > 1200) { note = "zu langsam zum Wischen"; return Gesture::None; }
    const Gesture g = direction(x, y, GESTURE_ROTATION);
    note = "";
    if (g == Gesture::None) { note = "keine Richtung erkennbar"; return g; }
    // Nach dem Wischen kommt die Hand oft denselben Weg zurück
    if (opposite(g, lastSwipe_) && start_ - lastSwipeMs_ < 700) {
      lastSwipe_ = Gesture::None;
      note = "Rueckweg der Hand";
      return Gesture::None;
    }
    lastSwipe_ = g;
    lastSwipeMs_ = now;
    return g;
  }

 private:
  static constexpr int START = 12, END = 8;   // Pegel über dem Ruhepegel

  struct Channel {
    uint32_t sum = 0, weighted = 0, index = 0;
    int n = 0, lo = 255, hi = 0;
    void add(int v, int i) {
      sum += v; weighted += uint32_t(v) * i; index += i; n++;
      if (v < lo) lo = v;
      if (v > hi) hi = v;
    }
    // zeitlicher Schwerpunkt, ohne den gleichbleibenden Anteil
    float center() const {
      return (float(weighted) - float(lo) * index) / (float(sum) - float(lo) * n);
    }
  };

  // Um wie viel Prozent der Dauer kommt a später als b?
  float lag(const Channel& a, const Channel& b) const {
    if (a.hi - a.lo < 10 || b.hi - b.lo < 10) return 0;   // zu schwach
    return 100 * (a.center() - b.center()) / count;
  }

  static bool opposite(Gesture a, Gesture b) {
    return (a == Gesture::Left && b == Gesture::Right) || (a == Gesture::Right && b == Gesture::Left);
  }

  // Bleibt ein niedriger Pegel 1,5 Sekunden praktisch gleich, ist das der Ruhepegel und keine
  // Hand. Ein hoher Pegel könnte eine ruhig gehaltene Hand sein, der braucht 10 Sekunden.
  void learnBase(int level, uint32_t now) {
    // Nach einer Pause im Datenstrom lag der Pegel unter der Endschwelle des Sensors (GEXTH = 20)
    if (now - seen_ > 200 && base > 20) base = 20;
    if (level < base) base = level;
    if (!still_ || now - seen_ > 200 || level < stillLo_ || level > stillHi_) {
      if (!still_ || now - seen_ > 200) { stillLo_ = stillHi_ = level; still_ = now | 1; }
      if (level < stillLo_) stillLo_ = level;
      if (level > stillHi_) stillHi_ = level;
      if (stillHi_ - stillLo_ > 10) { stillLo_ = stillHi_ = level; still_ = now | 1; }
    }
    seen_ = now;
    if (now - still_ >= (stillHi_ > 60 ? 10000u : 1500u) && now - still_ < 0x80000000UL) {
      base = stillHi_;
      still_ = 0;
      active_ = false;
    }
  }

  Channel ch_[4];
  bool active_ = false, done_ = false, near_ = false;
  uint32_t start_ = 0, last_ = 0, nearSince_ = 0, still_ = 0, seen_ = 0, lastSwipeMs_ = 0;
  int nearX_ = 0, nearY_ = 0, stillLo_ = 0, stillHi_ = 0;
  Gesture lastSwipe_ = Gesture::None;
};
