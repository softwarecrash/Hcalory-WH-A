# WH-A: Auswertung der Programm- und Einstelltelegramme

Stand: 10.12.2026

## Ergebnis

Die Einstellungen werden vom Display über die gelbe Leitung an die Heizung übertragen und anschließend in deren Antworten zurückgemeldet. Die Mitschnitte passen zu getrennten Feldern für das ausgewählte Programm und die P1-Einstellungen: Beim Wechsel auf P2/P3 bleiben der P1-Zeitwert und die P1-Maximaltemperatur in den Statusantworten erhalten. Das spricht dafür, dass die Heizung diese Werte unabhängig vom aktiven Programm vorhält. Eine dauerhafte Speicherung über Stromverlust hinweg wurde nicht geprüft. Der Nutzer hat anschließend durch Bedienung bestätigt: P2 und P3 verwenden gemeinsame Temperaturgrenzen.

## Dateien und Validierung

| Quelldatei | Dauer | Vollständige Frames | UART-Fehler | XOR-Fehler |
|---|---:|---:|---:|---:|
| `P1 70 80 20 30.sal` | 25,235 s | 52 | 0 | 0 |
| `P2 60 50 60 80 70 80.sal` | 29,446 s | 60 | 0 | 0 |
| `P3 60 50 60 - 80 70 80.sal` | 26,170 s | 52 | 0 | 0 |

CH0 = Gelb, CH1 = Blau. Abtastung: digital 10 MS/s, analog 1,25 MS/s. Decodiert wurde das gelbe Analogsignal anhand einer Schwelle im Rohdatenraum zwischen den beiden Pegelzuständen, da die digitalen Spuren kurze zusätzliche Umschaltungen enthielten. Die internen SAL-Chunklängen wurden beim Einlesen geprüft. Die Decodierung wurde nicht zusätzlich durch einen Export aus Logic bestätigt.

Gelb wurde vom Nutzer mit 12 V gemessen, Blau mit 5 V. Gelb überschreitet den gespeicherten Analogmessbereich; die obere Begrenzung ist kein tatsächlicher 5-V-Buspegel. Blau zeigt in allen drei Aufnahmen keine Flanken. Aussagen über dessen Protokoll sind deshalb nicht möglich.

## Übertragungsformat

- 9600 Baud, etwa 104,17 µs pro Bit, 8N1, nicht invertiert.
- 20 Bytes pro Telegramm.
- `FA ... FB`: aufgrund von Bedienkorrelation und Antwortfolge als Displaybefehle eingeordnet.
- `EA ... EB`: als Heizungsantworten eingeordnet. Die Senderichtung wurde nicht separat an TXD/RXD beider Geräte gemessen.
- Byte 1: beobachtete Kennungen `C0` (regelmäßige Statusabfrage), `B0` (Einstellungen), zusätzlich `B3` (Funktion offen).
- Byte 18: XOR der Bytes 1 bis einschließlich 17.
- Byte 19: Endkennung `FB` bzw. `EB`.
- Alle Bytepositionen in diesem Dokument sind ab 0 gezählt. Hexwerte sind ohne Präfix geschrieben.

Die beobachtete Rahmenstruktur ist proprietäres UART und enthält keine regulären LIN-Header vor den Telegrammen. Eine elektrische Übertragung über LIN-Transceiver ist damit vereinbar.

## Zuordnung der Einstellfelder

| Bedeutung | Befehl `FA B0` | Antwort `EA B0` und Status `EA C0` |
|---|---:|---:|
| Aktives Programm | Byte 3 | Byte 4 |
| P1-Zeitwert | Byte 4 bei Programm 00 | Byte 8 |
| P1-Maximaltemperatur | Byte 5 bei Programm 00 | Byte 16 |
| P2/P3-Maximaltemperatur | Byte 4 bei Programm 01/02 | Byte 9 |
| P2/P3-Minimaltemperatur | Byte 5 bei Programm 01/02 | Byte 10 |

Programmwerte: P1 = `00`, P2 = `01`, P3 = `02`. Temperaturen entsprechen den beobachteten ganzzahligen Celsiuswerten. Die Einheit des P1-Zeitfeldes ist aus dem Mitschnitt allein nicht beweisbar; die Zuordnung zur angezeigten Zeiteinstellung folgt dem Versuchsaufbau. Andere Bytes werden hier bewusst nicht semantisch zugeordnet. Insbesondere das beobachtete `05` in Befehlsbyte 6 ist ungeklärt.

## P1

Anfangsstatus: Zeitwert `1E` = 30; P1-Maximaltemperatur `50` = 80 °C.

| Zeit ab Analogbeginn | Befehlsbytes 3–5 | Interpretation | Antwortbeginn |
|---|---|---|---:|
| 12,611598 s | `00 14 46` | P1, Zeitwert 20, Maximum 70 °C | 12,966281 s |
| 24,705942 s | `00 28 50` | P1, Zeitwert 40, Maximum 80 °C | 25,120724 s |

Beispiel des ersten Einstellbefehls:

```text
FA B0 00 00 14 46 05 00 00 00 00 00 00 00 00 00 00 00 E7 FB
```

Achtung: Der letzte Zeitwert ist 40, obwohl der Dateiname 30 nennt. Eine Bestätigung anhand des Displays steht aus.

## P2

| Befehlsbeginn | Programm | Minimum | Maximum | Antwortbeginn |
|---|---:|---:|---:|---:|
| 6,146854 s | 01 | 60 °C | 80 °C | 6,501604 s |
| 18,241391 s | 01 | 50 °C | 70 °C | 18,596164 s |
| 27,974098 s | 01 | 60 °C | 80 °C | 28,328405 s |

Beispiel für 50/70 °C:

```text
FA B0 00 01 46 32 05 00 00 00 00 00 00 00 00 00 00 00 C0 FB
```

Bei 24,286863 s erscheint außerdem:

```text
FA B3 00 00 00 00 05 00 00 00 00 00 00 00 00 00 00 00 B6 FB
```

Antwortbeginn: 24,517637 s, Kennung `EA B3`. Die erkannten Einstellwerte ändern sich dabei nicht. Funktion offen; keine Zuordnung zu einer konkreten Taste ohne Bedienprotokoll.

## P3

| Befehlsbeginn | Programm | Minimum | Maximum | Antwortbeginn |
|---|---:|---:|---:|---:|
| 5,313849 s | 02 | 60 °C | 80 °C | 5,708295 s |
| 14,636042 s | 02 | 50 °C | 70 °C | 15,030391 s |
| 24,281466 s | 02 | 60 °C | 80 °C | 24,676274 s |

Beispiel für 50/70 °C:

```text
FA B0 00 02 46 32 05 00 00 00 00 00 00 00 00 00 00 00 C3 FB
```

## Übernahme und Speicherung

In jeder Aufnahme werden nur die oben aufgeführten gemeinsamen Einstellungspakete übertragen. Die laut Dateinamen vorgenommenen Zwischenschritte erscheinen nicht einzeln auf dem Bus. Das ist mit einer lokalen Bearbeitung im Display und anschließender gemeinsamer Übertragung bei Bestätigung oder Menüabschluss vereinbar; der genaue Auslöser wurde nicht zeitlich protokolliert.

Die neuen Werte stehen sowohl in der unmittelbaren Antwort als auch in den folgenden regelmäßigen Statusantworten. Beim Wechsel P1 → P2 → P3 bleiben im Status Byte 8 = `28` (P1-Zeitwert 40) und Byte 16 = `50` (P1-Maximum 80 °C) erhalten. Das aktive Programm wird separat in Byte 4 gemeldet.

Noch zu prüfen:

- Persistenz nach vollständigem Stromverlust.
- Bereits durch Nutzerprüfung geklärt: P2 und P3 teilen sich einen Parametersatz für die Temperaturgrenzen.
- Genaue Zeiteinheit und letzter P1-Displaywert.
- Funktion von B3 und Bedeutung der übrigen Nutzdaten.
- Tatsächliches Regelverhalten während des Heizbetriebs.

## Decodierte Daten

- [P1-Frametrace](P1_Frames.csv)
- [P2-Frametrace](P2_Frames.csv)
- [P3-Frametrace](P3_Frames.csv)

Die CSV-Dateien enthalten je Telegramm Startzeit in Sekunden relativ zum Beginn der analogen Kanalaufzeichnung, alle 20 Bytes als Hex und das Ergebnis der XOR-Prüfung.
