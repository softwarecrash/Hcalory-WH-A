# Vorlaeufige Abgas-Kennlinie

Grundlage: Byte 14 aus den stabilen Loetkolbenversuchen. Referenz ist jeweils die Kolben-Solltemperatur, nicht die unbekannte Temperatur des Sensorelements. Keine verifizierte Sensor- oder Widerstandskennlinie. Bytepositionen sind nullbasiert; Rohwerte dezimal. Byte 13 blieb 00, Byte 15 blieb 05. Fahrenheit ist fuer diese Kennlinie nicht angenommen.

| Rohwert 14 | Kolben-Solltemperatur C |
|---:|---:|
| 10 | 100 |
| 12 | 150 |
| 15 | 200 |
| 17 | 250 |
| 19 | 300 |

Zwischen den Punkten linear interpoliert. Auf ausdruecklichen Nutzerwunsch ausserhalb linear extrapoliert, mit der Steigung des jeweils naechsten Randsegments, ohne Begrenzung:

- x <= 12: T = 25*x - 150
- 12 < x < 15: T = 150 + (x-12)*50/3
- x >= 15: T = 25*x - 175

Die Punkte 15, 17 und 19 liegen auf derselben Geraden. Beispielwerte: x=7 ergibt 25 C, x=20 ergibt 325 C, x=25 ergibt 450 C, x=30 ergibt 575 C, x=35 ergibt 700 C. Raumtemperatur wurde nur mit ungefaehr 20 C angegeben und nicht als weiterer Stuetzpunkt verwendet. Negative Schaetzwerte unter x=6 bleiben bei unbegrenzter Extrapolation moeglich; sie sind mathematische Fortsetzung, keine bestaetigten Temperaturen.

Die Zahlen sind fuer Beobachtung und Hypothesenvergleich gedacht. Die Firmware verwendet diese Kennlinie fuer exhaust_temperature_c und stellt den Wert im Dashboard als experimentelle Abgastemperatur ohne Nachkommastellen dar. exhaust_raw liefert Byte 14 unveraendert. Keine Verwendung zur Regelung.

Quellen: Abgastemperatur_Test_20261211_012258.csv und zugehoerige Notizen. CSV-Tabelle umfasst alle Bytewerte 0..255 mit Kennzeichnung interpoliert/extrapoliert. JSON enthaelt Stuetzpunkte und Formeln. PNG/SVG zeigen den praktisch untersuchten Umfeldbereich 0..40.
