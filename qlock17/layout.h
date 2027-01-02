// Buchstabenmatrix, Wörter, Ziffern und LED-Zuordnung. Ohne Arduino testbar.
#pragma once
#include <stdint.h>
#include <string.h>
#include "config.h"

constexpr int N = 17;
constexpr int LED_COUNT = N * N;

// Zeile und Spalte zählen ab 0, von oben links (von vorne gesehen).
//  0 FGNTHYNAÖPQOZISUP     9 ODREIPVIERFÄZEHNÄ
//  1 EVESFISTUAHJTACBE    10 NEBELÜLMFUÄTEILSX
//  2 HCSJNLDREIVIERTEL    11 ACHTSECHSDUNSTXQN
//  3 IZEHNÖFÜNFZWANZIG    12 MEISTZHEITEREGENA
//  4 QURJHSYBIÜGSWVOCW    13 SCHNEEFALLUHRFATV
//  5 NACHÖDVORPVTHALBL    14 KSONNIGKSGEWITTER
//  6 UTZWÖLFEINSZRKSAD    15 SWBÖSCBEWÖLKTETUG
//  7 ANFBRHJSIEBENWVWI    16 MGRAUPELÄMÖGLICHL
//  8 ZZWEIELFÜNFNEUNYP
struct Word { uint8_t row, col, len; };

namespace W {
constexpr Word ES{1, 2, 2}, IST{1, 5, 3};
constexpr Word VIERTEL{2, 10, 7}, ZEHN_MIN{3, 1, 4}, FUENF_MIN{3, 6, 4}, ZWANZIG{3, 10, 7};
constexpr Word NACH{5, 0, 4}, VOR{5, 6, 3}, HALB{5, 12, 4}, UHR{13, 10, 3};
constexpr Word EIN{6, 7, 3};
constexpr Word HOURS[12] = {
  {6, 2, 5},    // zwölf
  {6, 7, 4},    // eins
  {8, 1, 4},    // zwei
  {9, 1, 4},    // drei
  {9, 6, 4},    // vier
  {8, 7, 4},    // fünf
  {11, 4, 5},   // sechs
  {7, 7, 6},    // sieben
  {11, 0, 4},   // acht
  {8, 11, 4},   // neun
  {9, 12, 4},   // zehn
  {8, 5, 3},    // elf
};
constexpr Word NEBEL{10, 0, 5}, TEILS{10, 11, 5}, DUNST{11, 9, 5}, MEIST{12, 0, 5}, HEITER{12, 6, 6};
constexpr Word REGEN{12, 11, 5}, SCHNEEFALL{13, 0, 10}, SONNIG{14, 1, 6}, GEWITTER{14, 9, 8};
constexpr Word BEWOELKT{15, 6, 7}, GRAUPEL{16, 1, 7}, MOEGLICH{16, 9, 7};
}

struct WordList {
  Word w[8];
  uint8_t n = 0;
  void add(const Word& x) { if (n < 8) w[n++] = x; }
};

// Uhrzeit in Worten, auf die nächsten fünf Minuten gerundet: "Viertel nach zwei" steht
// von 14:13 bis 14:17, "drei Uhr" von 14:58 bis 15:02.
inline WordList timeWords(int hour, int minute) {
  minute += 2;
  if (minute >= 60) { minute -= 60; hour++; }
  WordList l;
  l.add(W::ES);
  l.add(W::IST);
  const int slot = minute / 5;
  const Word& next = W::HOURS[(hour + 1) % 12];
  const Word& cur = W::HOURS[hour % 12];
  switch (slot) {
    case 0: l.add(hour % 12 == 1 ? W::EIN : cur); l.add(W::UHR); break;
    case 1: l.add(W::FUENF_MIN); l.add(W::NACH); l.add(cur); break;
    case 2: l.add(W::ZEHN_MIN);  l.add(W::NACH); l.add(cur); break;
    case 3: l.add(W::VIERTEL);   l.add(W::NACH); l.add(cur); break;
    case 4: l.add(W::ZWANZIG);   l.add(W::NACH); l.add(cur); break;
    case 5: l.add(W::FUENF_MIN); l.add(W::VOR);  l.add(W::HALB); l.add(next); break;
    case 6: l.add(W::HALB); l.add(next); break;
    case 7: l.add(W::FUENF_MIN); l.add(W::NACH); l.add(W::HALB); l.add(next); break;
    case 8: l.add(W::ZWANZIG);   l.add(W::VOR);  l.add(next); break;
    case 9: l.add(W::VIERTEL);   l.add(W::VOR);  l.add(next); break;
    case 10: l.add(W::ZEHN_MIN); l.add(W::VOR);  l.add(next); break;
    default: l.add(W::FUENF_MIN); l.add(W::VOR); l.add(next); break;
  }
  return l;
}

struct Rgb { uint8_t r, g, b; };
constexpr Rgb WHITE{255, 255, 255}, RED{255, 0, 0}, GREEN{0, 255, 0}, BLUE{0, 0, 255};
constexpr Rgb YELLOW{255, 160, 0}, BLACK{0, 0, 0};

struct Frame {
  Rgb px[N][N];
  void clear() { memset(px, 0, sizeof px); }
  void set(int row, int col, Rgb c) {
    if (row >= 0 && row < N && col >= 0 && col < N) px[row][col] = c;
  }
  void word(const Word& w, Rgb c) { for (int i = 0; i < w.len; i++) set(w.row, w.col + i, c); }
  void words(const WordList& l, Rgb c) { for (int i = 0; i < l.n; i++) word(l.w[i], c); }
};

// Fette Ziffern 7x9, höchstes Bit = linke Spalte
constexpr int DIGIT_ROWS = 9, DIGIT_COLS = 7;
constexpr int ONES_COL = N - 1 - DIGIT_COLS;          // rechts bleibt eine Spalte frei
constexpr int TENS_COL = ONES_COL - 1 - DIGIT_COLS;
constexpr uint8_t DIGITS[10][DIGIT_ROWS] = {
  {127, 99, 99, 99, 99, 99, 99, 99, 127},  {60, 12, 12, 12, 12, 12, 12, 12, 63},
  {127, 3, 3, 3, 127, 96, 96, 96, 127},    {127, 3, 3, 3, 127, 3, 3, 3, 127},
  {99, 99, 99, 99, 127, 3, 3, 3, 3},       {127, 96, 96, 96, 127, 3, 3, 3, 127},
  {127, 96, 96, 96, 127, 99, 99, 99, 127}, {127, 3, 3, 3, 3, 3, 3, 3, 3},
  {127, 99, 99, 99, 127, 99, 99, 99, 127}, {127, 99, 99, 99, 127, 3, 3, 3, 127},
};

inline void drawDigit(Frame& f, int digit, int col, Rgb c) {
  for (int r = 0; r < DIGIT_ROWS; r++)
    for (int k = 0; k < DIGIT_COLS; k++)
      if (DIGITS[digit][r] & (64 >> k)) f.set(r, col + k, c);
}

// Temperatur in den Zeilen 0 bis 8, die Wetterwörter beginnen in Zeile 10:
// rot = plus, weiß = null, blau = minus
inline void drawTemperature(Frame& f, int t) {
  const Rgb c = t > 0 ? RED : t < 0 ? BLUE : WHITE;
  int v = t < 0 ? -t : t;
  if (v > 99) v = 99;
  if (v > 9) drawDigit(f, v / 10, TENS_COL, c);
  drawDigit(f, v % 10, ONES_COL, c);
}

// Zwei Striche an der Stelle der Ziffern, wenn keine aktuellen Wetterdaten da sind
inline void drawNoData(Frame& f) {
  for (int k = 1; k < DIGIT_COLS - 1; k++) {
    f.set(4, TENS_COL + k, WHITE);
    f.set(4, ONES_COL + k, WHITE);
  }
}

// Die Offset-Matrix: Bildposition -> Nummer der LED im Streifen
inline int ledIndex(int row, int col, Corner corner = FIRST_LED_CORNER, Run run = FIRST_RUN,
                    bool serpentine = SERPENTINE) {
  if (corner == UNTEN_LINKS || corner == UNTEN_RECHTS) row = N - 1 - row;
  if (corner == OBEN_RECHTS || corner == UNTEN_RECHTS) col = N - 1 - col;
  const int line = run == WAAGERECHT ? row : col;
  int pos = run == WAAGERECHT ? col : row;
  if (serpentine && (line & 1)) pos = N - 1 - pos;
  return line * N + pos;
}

// Die Screens liegen nebeneinander (51 x 17): offset 0 = Uhrzeit, 17 = Wetter, 34 = Mond.
constexpr int SCREENS = 3;
inline void compose(Frame& out, const Frame* const screens[SCREENS], int offset) {
  for (int c = 0; c < N; c++) {
    const int x = c + offset;
    for (int r = 0; r < N; r++) out.px[r][c] = screens[x / N]->px[r][x % N];
  }
}

// Geschätzter LED-Strom in mA, wenn das Bild mit "scale" gedimmt wird
inline float frameMilliamps(const Frame& f, float scale) {
  uint32_t sum = 0;
  for (auto& row : f.px)
    for (auto& p : row) sum += uint32_t(p.r * scale) + uint32_t(p.g * scale) + uint32_t(p.b * scale);
  return LED_COUNT * LED_IDLE_MA + sum * float(LED_CHANNEL_MA) / 255.0f;
}

// Senkt die Helligkeit so weit, dass das Bild unter der Stromgrenze bleibt.
// Rechnet ohne Abrunden, damit das Ergebnis nie knapp über der Grenze landet.
inline float limitScale(const Frame& f, float scale) {
  const float idle = LED_COUNT * LED_IDLE_MA;
  uint32_t sum = 0;
  for (auto& row : f.px)
    for (auto& p : row) sum += p.r + p.g + p.b;
  const float ma = sum * scale * LED_CHANNEL_MA / 255.0f;   // nur der helligkeitsabhängige Teil
  return idle + ma <= LED_LIMIT_MA ? scale : scale * (LED_LIMIT_MA - idle) / ma * 0.999f;
}

// Dasselbe, wenn jede Spalte eine eigene Helligkeit hat. Rückgabe: Faktor für alle Spalten
inline float limitFactor(const Frame& f, const float scale[N]) {
  float ma = 0;
  for (int c = 0; c < N; c++) {
    uint32_t sum = 0;
    for (int r = 0; r < N; r++) sum += f.px[r][c].r + f.px[r][c].g + f.px[r][c].b;
    ma += sum * scale[c] * LED_CHANNEL_MA / 255.0f;
  }
  const float allowed = LED_LIMIT_MA - LED_COUNT * LED_IDLE_MA;
  return ma <= allowed ? 1 : allowed / ma * 0.999f;
}
