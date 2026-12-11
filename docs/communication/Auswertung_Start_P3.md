# WH-A: Start und Stopp über Gelb

Quelle: `start p3.sal`, ausgewertet am 11.12.2026. Bedienkontext laut Nutzer: Start von der Originalbedieneinheit in P3. Es wurden bei der Auswertung keine Befehle gesendet.

## Ergebnis

Im Mitschnitt steht ein Startbefehl A1 und später ein Stopp-/Ausschaltbefehl A0. Beide werden von der Heizung mit derselben Befehlskennung beantwortet. Programm und Temperatureinstellungen werden dabei nicht verändert.

| Zeit ab Digitalbeginn | Telegramm | Wirkung / Rückmeldung |
|---|---|---|
| 2,646173 s | FA A1 ... A1 FB | Startanforderung |
| 2,877320 s | EA A1 ... EB | Zustand F2 (Startphase), P3 bleibt aktiv |
| 6,867109 s | EA C0 ... EB | Zustand 07 = E07, Dosierpumpe nicht angeschlossen |
| 10,014031 s | FA A0 ... A0 FB | Stopp/Ausschalten |
| 10,244762 s | EA A0 ... EB | Zustand F0 (Ruhe/Aus) |

Startframe (20 Bytes):

```text
FA A1 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 A1 FB
```

Stoppframe (20 Bytes):

```text
FA A0 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 A0 FB
```

Antwort auf Start:

```text
EA A1 00 F2 02 26 0C 47 28 46 32 00 47 00 07 05 50 00 75 EB
```

Antwort auf Stopp:

```text
EA A0 00 F0 02 26 0C 47 28 46 32 00 47 00 07 05 50 00 76 EB
```

A1/A0 stehen in Byte 1 (ab 0 gezählt). Byte 18 ist weiterhin XOR der Bytes 1 bis 17. Nutzbytes der beobachteten Befehle sind null. Keine Verwechslung mit den Start-/Stoppcodes anderer BlueWire-Protokolle.

## Aussagegrenzen

A1 ist durch den Bedienkontext und die direkte Antwort mit F2 als Startanforderung belegt. A0 setzt im vorliegenden Fehlerzustand wieder auf F0; ein Abbruch mitten im regulären Start oder das Abschalten eines tatsächlich brennenden Geräts samt Nachlauf wurde hier nicht aufgezeichnet. Ein weiterer Stopp-Mitschnitt ist für die erste Befehlsimplementierung nicht nötig; korrektes Nachlaufverhalten wird später im angeschlossenen Heizbetrieb geprüft. Nicht F0 automatisch als Nachlaufende in allen Betriebsbedingungen voraussetzen.

## Messqualität

Die Datei enthält ausschließlich Digital CH0, 25 MS/s, Dauer 11,825316 Sekunden. Keine Analogdaten. Die Rohspur enthält zahlreiche sehr kurze Umschaltungen. Eine Rekonstruktion aus stabilen Pegelabschnitten mit Mindestlängen 2, 5, 10 und 20 µs ergab jeweils identische 480 UART-Bytes bei 9600 Baud, 8N1, ohne Stopbitfehler: 24 vollständige Frames mit gültiger XOR-Prüfsumme. Die Grenzen der SAL-Datenchunks wurden geprüft. Der gespeicherte Analyzer ist auf Kanal 1 / 25000 Baud eingestellt und passt nicht zu den vorhandenen Daten; diese Einstellung wurde nicht für die Auswertung verwendet.

## Weitere Felder

Byte 7 und Byte 12 der Antworten bleiben jeweils 47 hex (71 dezimal). Das identifiziert noch keine aktuelle Wassertemperatur: Es gibt in dieser Aufnahme keine korrelierte Displaytemperatur oder gezielte Temperaturänderung. Die tatsächliche Temperatur bleibt deshalb weiterhin unzugeordnet.

[Decodierte Frames](Start_P3_Frames.csv)
