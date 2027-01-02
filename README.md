# qlock17

Wortuhr mit Wetteranzeige und Mondkalender für den Adafruit (Feather) HUZZAH ESP8266, 17 x 17 WS2812B an Pin 2, DS3231 und APDS-9960 an SDA/SCL, Lichtsensor am ADC.

## Einrichten in der Arduino IDE
1. Unter „Einstellungen > Zusätzliche Boardverwalter-URLs“ eintragen: `https://arduino.esp8266.com/stable/package_esp8266com_index.json`
2. Im Boardverwalter **esp8266** (Version 3.1.2) installieren und als Board **Adafruit Feather HUZZAH ESP8266** wählen.
3. Im Bibliotheksverwalter installieren: **NeoPixelBus by Makuna** (2.8.4) und **ArduinoJson** (Version 7).
4. `qlock17/secret.example.h` als `secret.h` in denselben Ordner kopieren und die WLAN-Daten eintragen. `secret.h` steht in `.gitignore`.

## Per USB anschließen
1. Netzteil ausschalten.
2. Das 5-V-Kabel vom Pin „USB“ des HUZZAH abziehen. GND bleibt verbunden.
3. Netzteil einschalten, es versorgt jetzt nur die LEDs. Danach das Notebook anstecken.
4. Zum Schluss in umgekehrter Reihenfolge: Notebook ab, Netzteil aus, 5-V-Kabel wieder an.

Nie beides gleichzeitig: Der Pin „USB“ ist direkt mit der USB-Buchse verbunden.

## Erster Start: Testmodus
Seriellen Monitor mit 115200 Baud öffnen und `t` senden (`n` beendet den Test).

1. **Startecke:** Von vorne schauen. Die Ecke mit der roten LED ist `FIRST_LED_CORNER`. Laufen Rot, Grün und Blau nebeneinander, ist `FIRST_RUN` `WAAGERECHT`, übereinander `SENKRECHT`. Die gelbe LED muss direkt neben dem Ende der weißen Reihe liegen, sonst ist `SERPENTINE` `false`.
2. **Gesten:** Von rechts nach links wischen. Der Monitor nennt den passenden Wert für `GESTURE_ROTATION`.
   Nach jeder Bewegung erscheint eine Zeile mit Ergebnis oder Grund, Dauer, Pegel und Ruhepegel. Ein hoher Ruhepegel heißt, dass die Frontscheibe das Licht des Sensors zurückwirft.
3. **Sensoren:** Steht dort `FEHLT`, prüft der Testmodus alle 10 Sekunden die Leitungen und listet gefundene Adressen auf. Erwartet werden `0x68` (DS3231) und `0x39` (Gestensensor).
4. **Licht:** Sensor abdecken und anleuchten, die Werte bei `LIGHT_RAW_DARK` und `LIGHT_RAW_BRIGHT` eintragen.

Werte in `config.h` ändern und noch einmal hochladen.

## Verhalten
- Drei Screens liegen nebeneinander: Uhrzeit, Wetter, Mond. Nach links wischen geht einen weiter, nach rechts einen zurück.
- Der Mond zeigt die aktuelle Phase. Sie wird aus dem Datum berechnet, ohne Internet, und kann bis zu 14 Stunden abweichen. Helligkeit: `MOON_MAX` und `MOON_DARK`.
- Die Uhrzeit wird auf die nächsten fünf Minuten gerundet: „Viertel nach zwei“ steht von 14:13 bis 14:17.
- Um 7 Uhr geht die Anzeige an, um 22 Uhr aus. Dazwischen schalten Gesten um, bis zum nächsten Schaltpunkt.
- Wechseln Uhrzeit, Wetterwörter oder Temperatur, blenden nur die LEDs um, die sich ändern (`CHANGE_MS`).
- Beim Ausschalten zieht sich das Bild wie bei einem alten Röhrenmonitor zusammen, blitzt auf und erlischt (`OFF_MS`).
- Annähern, also die Hand eine halbe Sekunde nah vor den Sensor halten, schaltet die Anzeige um: an wird aus, aus wird an.
- Eine Handbewegung löst nur eine Aktion aus, auch wenn die Hand länger davor bleibt.
- Das Wetter kommt alle 10 Minuten. Zwei Striche bedeuten: seit einer Stunde keine Daten.
- MÖGLICH schaut drei Stunden voraus (`HINT_HOURS`), ab 50 % Wahrscheinlichkeit. Gewitter hat Vorrang vor Regen und Schnee.
- DUNST steht bei 1 bis 5 km Sicht statt des Himmelsworts, darunter NEBEL. Liefert das Standardmodell keine Sichtweite, fragt die Uhr das Modell `ecmwf_ifs` ab. Fehlt sie auch dort, bleibt das Himmelswort.
- Ein wandernder Punkt bedeutet: noch keine gültige Zeit.
- Die LEDs sind rechnerisch auf 2 A begrenzt (`LED_LIMIT_MA`). Das ist keine Messung.

## Prüfungen am Rechner
`g++ -std=gnu++17 -I<ArduinoJson>/src test/test.cpp -o t && ./t`

`g++ -std=gnu++17 test/gesture_sim.cpp -o g && ./g` simuliert Handbewegungen für die Gestenerkennung.

Wetterdaten: [Open-Meteo.com](https://open-meteo.com/) (CC BY 4.0)
