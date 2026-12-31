// Auswertung der Antwort von Open-Meteo. Ohne Arduino testbar.
#pragma once
#include <ArduinoJson.h>
#include <math.h>
#include <time.h>
#include "layout.h"

struct Weather {
  int temperature = 0;
  int code = 0;
  bool day = true;
  float visibility = -1; // Sichtweite in Metern, -1 = unbekannt
  bool hint = false;     // in den nächsten Stunden ist Niederschlag möglich
  int hintCode = 61;
};

inline bool isPrecipitation(int code) { return code >= 51; }
inline bool isSnow(int code) { return (code >= 71 && code <= 75) || code == 85 || code == 86; }

template <typename Input>
bool parseWeather(Input&& in, time_t now, Weather& out) {
  JsonDocument doc;
  if (deserializeJson(doc, in)) return false;
  JsonObject cur = doc["current"];
  if (!cur["temperature_2m"].is<float>() || !cur["weather_code"].is<int>()) return false;
  Weather w;
  w.temperature = int(lroundf(cur["temperature_2m"].as<float>()));
  w.code = cur["weather_code"];
  w.day = (cur["is_day"] | 1) != 0;
  w.visibility = cur["visibility"] | -1.0f;

  // Die Wahrscheinlichkeit am Zeitpunkt t gilt für die Stunde davor. Eine Stunde zählt,
  // wenn sie noch läuft oder mindestens zur Hälfte in den Zeitraum HINT_HOURS fällt.
  // Gewitter hat Vorrang, sonst gewinnt die Stunde mit der höchsten Wahrscheinlichkeit.
  JsonArray t = doc["hourly"]["time"], p = doc["hourly"]["precipitation_probability"],
            c = doc["hourly"]["weather_code"];
  int best = -1;
  for (size_t i = 0; i < t.size(); i++) {
    const long end = t[i] | 0L;
    if (end <= long(now) || end - 3600 > long(now) + HINT_HOURS * 3600L - 1800) continue;
    const int prob = p[i] | 0;
    const int code = c[i] | 0;
    const int rank = prob + (code >= 95 ? 1000 : 0);
    if (prob < RAIN_HINT_PERCENT || rank <= best) continue;
    best = rank;
    w.hint = true;
    w.hintCode = code;
    if (!isPrecipitation(w.hintCode)) w.hintCode = w.temperature <= 0 ? 71 : 61;
  }
  if (isPrecipitation(w.code)) w.hint = false;   // es regnet oder schneit schon
  out = w;
  return true;
}

// Antwort der Zusatzabfrage, die nur die Sichtweite enthält. -1 = unbekannt
template <typename Input>
float parseVisibility(Input&& in) {
  JsonDocument doc;
  if (deserializeJson(doc, in)) return -1;
  return doc["hourly"]["visibility"][0] | -1.0f;
}

inline void addPrecipitation(WordList& l, int code) {
  if (code >= 95) l.add(W::GEWITTER);
  else if (code == 77) l.add(W::GRAUPEL);
  else if (isSnow(code)) l.add(W::SCHNEEFALL);
  else l.add(W::REGEN);
}

inline WordList weatherWords(const Weather& w, bool hintPage) {
  WordList l;
  if (hintPage && w.hint) {
    addPrecipitation(l, w.hintCode);
    l.add(W::MOEGLICH);
  } else if (isPrecipitation(w.code)) {
    addPrecipitation(l, w.code);
  } else if (w.code >= 45 || (w.visibility >= 0 && w.visibility < FOG_MAX_M)) {
    l.add(W::NEBEL);
  } else if (w.visibility >= 0 && w.visibility <= HAZE_MAX_M) {
    l.add(W::DUNST);
  } else if (w.code == 3) {
    l.add(W::BEWOELKT);
  } else if (w.code == 2) {
    l.add(W::TEILS); l.add(W::BEWOELKT);
  } else {                                  // klar: nachts HEITER statt SONNIG
    if (w.code == 1) l.add(W::MEIST);
    l.add(w.day ? W::SONNIG : W::HEITER);
  }
  return l;
}
