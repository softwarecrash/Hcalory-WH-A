# WH-A: Feldstand und implementierte Funktionen

Stand 11.12.2026. Bytepositionen ab 0 gezählt. Grundlage: Programmaufnahmen, Blau-Schalttest und start p3.sal.

## Antworttelegramm EA ... EB (20 Bytes)

| Byte | Bedeutung / Stand |
|---|---|
| 0 | EA, Antwortbeginn |
| 1 | C0 Status; B0 Einstellungen; A1 Start; A0 Stopp; B3 Funktion weiterhin offen |
| 2 | Beobachtet 00; Bedeutung offen |
| 3 | Kombiniertes Status-/Fehlerfeld: F0 Ruhe, F2 Startphase, 01..09 Fehlercodes gemäß Handbuch. Weitere Betriebs-/Nachlaufzustände offen |
| 4 | Programm: 00 P1, 01 P2, 02 P3 |
| 5–6 | Versorgungsspannung: Byte 6 + Byte 5 / 100 V; durch fünf Netzteilplateaus einschließlich Rückkehr geprüft, siehe Auswertung_Spannung.md |
| 7 | Veränderlicher Wert, Bedeutung/Skalierung offen; möglicher Messwert |
| 8 | P1-Zeiteinstellung, Minuten nach Handbuch/Bedienkontext; kein bestätigter Restzeitzähler |
| 9 | Gemeinsames Maximum P2/P3, °C |
| 10 | Gemeinsames Minimum P2/P3, °C |
| 11 | Beobachtet 00; Bedeutung offen |
| 12 | Veränderlicher Wert, bisher gleich Byte 7; Bedeutung/Skalierung offen |
| 13 | Bisher 00; mögliches High-Byte des Abgassensorwerts, noch offen |
| 14 | Dem gezielt erwärmten Abgassensor zugeordnet: 7 → 25 → 7; absolute Einheit/Skalierung noch offen. NICHT mit Fehlerbyte 3 verwechseln |
| 15 | Bedeutung offen, bisher 05 |
| 16 | Gespeichertes P1-Maximum, °C |
| 17 | Beobachtet 00; Bedeutung offen |
| 18 | XOR über Bytes 1..17 |
| 19 | EB, Antwortende |

Die aktuelle Wassertemperatur, Restlaufzeit und weitere Betriebsphasen sind noch nicht verlässlich zugeordnet. Die Versorgungsspannung ist inzwischen experimentell zugeordnet. Konstanten werden nicht als nachgewiesene Reservebytes behandelt.

## B0-Einstellbefehl FA ... FB

Byte 3 wählt das Programm. Byte 4 ist für P1 die Zeit, für P2/P3 das Maximum. Byte 5 ist für P1 das Maximum, für P2/P3 das Minimum. Byte 6 ist ungeklärt (in Aufnahmen 00 oder 05); übrige beobachtete Nutzbytes sind null. Für künftige Schreibfunktionen muss die Nebenwirkung unbekannter Felder berücksichtigt werden. Ein empfangenes Antworttelegramm ist nicht ohne Weiteres ein sendbarer Befehlsrahmen.

## Fähigkeiten der Firmware

- Selbständige C0-Abfrage ist bereits implementiert, ohne vorher eine Antwortvorlage lernen zu müssen. AUTO fragt nur ohne kürzlich beobachtetes Originaldisplay; PASSIVE sendet nie; POLL setzt einen alleinigen ESP-Controller voraus.
- Status und bekannte Programmeinstellungen werden nach jeder gültigen Antwort aktualisiert; bei Verbindungsverlust werden öffentliche Heizungswerte nach 5 Sekunden ungültig.
- A1 Start und A0 Stopp sind implementiert und an den vorhandenen Webknopf angeschlossen, einschließlich Startbestätigung und Rückmeldung. Es gibt keine automatische Wiederholung von Start/Stopp.
- B0-Schreibfunktionen fuer Programm, P1-Zeit/Maximum und gemeinsame P2/P3-Grenzen sind inzwischen implementiert. HTTP, MQTT und Display verwenden denselben Dispatcher mit Wertepruefung und bestaetigtem Readback; unbekannte Aktuatorfelder bleiben schreibgeschuetzt.
- Es wird bei Neustart oder nach erster empfangener Antwort nichts automatisch gestartet und keine Einstellungen automatisch zurückgeschrieben.

## Alternative Wortgrenze Byte 14/15

Auch Byte 14/15 könnten ein gemeinsames Wort bilden. Im zweiten Wärmetest lief das Paar von 07 05 bis 23 05 und zurück (Hex):

- Big Endian: 1797 bis 8965; mit einer hypothetischen Skalierung /100 entspräche das 17,97 bis 89,65 °C.
- Little Endian: 1287 bis 1315; Skalierung unbekannt, auch ein ADC-Rohwert ist denkbar.

Die erste Zahlenfolge ist mit ungefähr 20 °C Raumtemperatur vereinbar, aber kein Beleg: Die Sensortemperatur wurde nicht unabhängig gemessen, und Byte 15 blieb in allen 198 Frames 05. Bei der Big-Endian-/100-Hypothese betragen Schritte von Byte 14 jeweils 2,56 °C. Keine dieser Interpretationen wird bisher als Celsius-Messwert in der Firmware verwendet. Byte 13/14 ist ebenfalls weiterhin nur eine Hypothese. Die Zuordnung von Byte 14 zum erwärmten Sensor bleibt davon unabhängig belegt.

## Live-Anzeige Sensortest

Versorgungsspannung: Byte 6 + Byte 5 / 100 Volt. Experimentelle Abgastemperatur: ((Byte 14 << 8) | Byte 15) / 100 Grad Celsius, nullbasierte Bytepositionen. Die Abgasskalierung ist noch nicht bestaetigt. Beide Werte werden bei fehlendem oder mindestens fuenf Sekunden altem Telegramm nicht angezeigt. Die unbekannte aktuelle Wassertemperatur bleibt davon getrennt.

## Byte 7 und 12: Fahrenheit-Hypothese im Dashboard

Beide Bytes werden getrennt als experimentelle Beobachtungswerte mit (raw - 32) * 5 / 9 angezeigt, zusammen mit dem dezimalen Rohwert. 73 bis 75 entspricht 22,78 bis 23,89 Grad Celsius. Sensoridentitaet, Einheit und die Frage, ob derselbe Messwert dupliziert wird, sind offen. Keine Verwendung zur Regelung oder als bestaetigte aktuelle Wassertemperatur.

Abgas: Byte 14 allein als Fahrenheit ergibt bei 7 bis 35 nur -13,89 bis 1,67 Grad Celsius. Byte 14/15 als Big-Endian-Fahrenheit ergibt 980,56 bis 4962,78 Grad Celsius, Little Endian 697,22 bis 712,78 Grad Celsius. Keine dieser direkten Fahrenheit-Deutungen passt zu kalt und erwaermt. Eine weitere Skalierung waere eine neue unbestaetigte Hypothese.

## Aktuelle Abgasanzeige: empirische Kennlinie

Die fruehere experimentelle Byte-14/15-/100-Anzeige wurde ersetzt. exhaust_temperature_c wird jetzt aus Byte 14 nach Kennlinie_Abgas.md berechnet: linear zwischen den Loetkolben-Referenzpunkten, ausserhalb mit den Randsteigungen extrapoliert. Rohwert 7 ergibt 25 C, 19 ergibt 300 C, 35 ergibt 700 C. Anzeige ohne Nachkommastellen, weiterhin experimentell. Byte 14 steht zusaetzlich als exhaust_raw in der API.


## Noch offene Aktuatorwerte: Vorbereitung fuer spaetere Betriebsaufnahmen

Geblaese, Dosierpumpe und Umwaelzpumpe sind noch keinem Byte oder Bit zugeordnet. Die Firmware stellt deshalb schreibgeschuetzte Platzhalter bereit:

| Statusobjekt | Vorbereitete Werte | Aktueller Stand |
|---|---|---|
| actuators.blower | running, rpm, percent | mapping=unassigned, alle Werte null |
| actuators.dosing_pump | running, hz, percent | mapping=unassigned, alle Werte null |
| actuators.circulation_pump | running | mapping=unassigned, Wert null |

Die fuenf offenen Bytes 2, 11, 13, 15, 17 und das Status-/Fehlerbyte 3 sind parallel als raw_byte_N und mit Binaerdarstellung verfuegbar. raw_telemetry.bytes enthaelt alle 20 Bytes, observed_fields die Dezimalwerte und Bitmuster. raw_telemetry.words liefert 13/14 und 14/15 jeweils Big und Little Endian als einheitenlose Rohwoerter; das legt keine Interpretation fest. Byte- und Bitpositionen sind nullbasiert; die Zeichenfolge der Bits steht von Bit 7 links bis Bit 0 rechts.

Auf dem lokalen Display stehen diese Daten unter Settings > Live data > Outputs, im Webinterface unter Blower and pumps / Unassigned telegram fields. MQTT publiziert sie im normalen Status und HA bekommt sechs Diagnose-Sensoren fuer die beobachteten Bytes. Damit koennen Zustandswechsel auch ohne Blick auf die Originalbedieneinheit aufgezeichnet und verglichen werden. Unbekannte Aktuatorwerte bleiben Unassigned/null statt Aus oder 0 Prozent. Bei veralteten Heizungsdaten werden die aktuellen Rohwerte null; der letzte Rahmen mit Alter bleibt in heater_link erhalten. Es gibt keine neuen Aktuator-Schreibbefehle.

## Temperatureingaben laut Handbuch (13.12.2026)

P1-Maximum sowie P2/P3-Minimum und -Maximum sind auf 30-85 C begrenzt (Handbuch 11.6). HTTP/MQTT, HA-Discovery, Webeditor und Display verwenden diesen Bereich. Messwerte und bereits ausgelesene Einstellungen werden nicht beschnitten oder automatisch zurueckgeschrieben. P1-Zeit bleibt 10-90 Minuten in 10er-Schritten.

## Fuel priming (13.12.2026)

D0/D1 are now recognised status replies. Repeated FA D1 selects the original display P mode with reply state F4; repeating FA D0 returns to F0. Fuel priming ON/OFF is implemented in Device Settings and LCD Settings using the shared command dispatcher and a bounded volatile session. Details, exact frames and limits: Auswertung_Fuel_Priming.md. B3 remains unresolved and is not the priming toggle.
