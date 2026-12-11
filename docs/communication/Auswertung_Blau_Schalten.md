# WH-A: Gelb beim Schalten über Blau

Stand: 10.12.2026. Quelle: `blau schalten.sal`.

## Versuchsbeobachtung

Laut Nutzer löst ein Anschluss der blauen Leitung über 4,7 kΩ an Masse eine Startanforderung aus; erneutes Betätigen löst eine Stoppanforderung aus. Dies ist ein Hinweis auf eine aktive Low-Schaltfunktion, kein Nachweis eines UART-Protokolls. Ob Flanke, Impulsdauer oder Pegelhaltezeit ausgewertet werden, ist noch offen. Es wurden für diese Auswertung keine weiteren Befehle gesendet.

## Decodierung

Aufzeichnungsdauer 11,163 s. Gelb: 9600 Baud, 8N1, nicht invertiert. Aus Analogkanal 0 rekonstruiert. 25 vollständige 20-Byte-Frames mit gültiger XOR-Prüfsumme, ohne UART-Stopbitfehler. Am Anfang stehen zusätzlich sieben Bytes eines abgeschnittenen Telegramms: `00 00 00 00 00 C0 FB`; sie wurden nicht als vollständiger Frame bewertet.

Die Zeitangaben beziehen sich auf den Beginn der analogen Kanalaufzeichnung, nicht auf protokollierte Tasten- oder Kontaktzeitpunkte.

## Auffällige Änderung: Antwortbyte 3

| Erste Beobachtung | Letzte Beobachtung | Antwortbyte 3 |
|---|---|---|
| 0,218810 s | 1,182237 s | F0 |
| 2,179685 s | 4,652946 s | F2 |
| 5,650387 s | 8,642779 s | 07 |
| 9,640099 s | 10,638401 s | F0 |

Die Folge ist `F0 → F2 → 07 → F0`. Zwischen den regelmäßigen `EA C0`-Antworten ändern sich nur Byte 3 und die davon abhängige XOR-Prüfsumme; die übrigen Nutzdaten bleiben gleich. P3 bleibt aktiv (Byte 4 = 02), P1-Zeitwert bleibt 40 (Byte 8 = 28), die gemeinsamen P2/P3-Grenzen bleiben Max 70 °C / Min 50 °C (Bytes 9/10 = 46/32), P1-Maximum bleibt 80 °C (Byte 16 = 50).

F0 ist aus den bisherigen Idle-Aufnahmen als Ruhe/Aus eingeordnet. F2 wurde während des Startversuchs beobachtet; die genaue Startphase ist noch offen. Der Nutzer bestätigte die gleichzeitige Displayanzeige E07 und eine nicht angeschlossene Kraftstoff-Dosierpumpe. Damit ist Antwortbyte 3 = 07 als E07 bestätigt. Byte 3 wird als kombiniertes Betriebszustands-/Fehlerfeld ausgewertet.

## Fehlerzuordnung nach WH-A-Handbuch

Für die Implementierung werden die Fehlernummern direkt auf die gleichnamigen Handbuchcodes abgebildet. Weitere absichtliche Fehlerprovokationen sind dafür nicht vorgesehen. E07 ist zusätzlich durch Mitschnitt, Displayanzeige und fehlende Dosierpumpe belegt; die anderen Zuordnungen werden aus der Fehlernummernsystematik und dem Handbuch übernommen.

| Byte 3 | Display | Bedeutung |
|---|---|---|
| 01 | E01 | Zündfehler nach zwei erfolglosen Zündversuchen |
| 02 | E02 | Überhitzungssensor: Unterbrechung oder Kurzschluss |
| 03 | E03 | Versorgungsspannung außerhalb der Grenzen |
| 04 | E04 | Überhitzung oder Trockenlauf während des Betriebs |
| 05 | E05 | Zündsensor: Unterbrechung oder Kurzschluss |
| 06 | E06 | Wassertemperatursensor: Unterbrechung oder Kurzschluss |
| 07 | E07 | Kraftstoff-Dosierpumpe: Unterbrechung oder Kurzschluss |
| 08 | E08 | Motor: Unterbrechung oder Kurzschluss |
| 09 | E09 | Thermische Sicherung / Temperaturbegrenzer: Unterbrechung oder Kurzschluss (Handbuch: „thermal break“) |

Quelle: [WH-A-Handbuch, Fehlerliste](https://manuals.plus/hcalory/wh-a-parking-heaters-manual), ergänzend [Handbuch Seite 23](https://www.manualslib.com/manual/4545684/Hcalory-Wh-A.html?page=23). Diese Liste ist modellspezifisch; Fehlerlisten anderer Hcalory- oder Luftheizungsmodelle nicht übernehmen. Unbekannte Werte weiterhin als Rohwert ausgeben. Die Statuswerte F0/F2 sind keine Fehlernummern.

## B3 bleibt ungeklärt

Bei 0,950746 s steht auf Gelb:

```text
FA B3 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 B3 FB
```

Antwort bei 1,182237 s:

```text
EA B3 00 F0 02 26 0C 48 28 46 32 00 48 00 07 05 50 00 65 EB
```

B3 wurde bereits im P2-Mitschnitt ohne erkennbare Änderung der Einstellwerte beobachtet. Sein Auftreten vor dem ersten F2 macht ihn interessant, beweist aber keine Startfunktion. Ohne getrennten Zeitpunkt der Betätigung von Blau kann nicht entschieden werden, ob B3 Ursache, Begleitreaktion oder unabhängig ist. Nicht als bestätigten Start-/Stoppbefehl verwenden.

Die regelmäßigen Displayabfragen bleiben im gesamten Mitschnitt identisch (`FA C0 ... C0 FB`). Es ist kein weiterer eindeutiger Start-/Stoppbefehl auf Gelb erkennbar.

## Blauer Messkanal

Analogkanal 1 zeigt keine Übergänge über die verwendete Rohdatenschwelle und liegt während der gesamten Aufnahme im niedrigen Pegelbereich. Deshalb liefert dieser Kanal keine verwertbaren Schaltzeitpunkte für die gemeldeten Blau-Betätigungen. Messpunkt/Kanalzuordnung für die nächste Aufnahme überprüfen.

## Konsequenz für ESP-Steuerung

Gelb kann als Statusrückkanal dienen. Antwortbyte 3 muss zunächst vollständig als Rohwert verfügbar bleiben; Fehlerwerte 01–09 werden gemäß obiger Handbuchtabelle ausgegeben; F2 bleibt eine beobachtete Startphase ohne genauere Unterteilung. Blau ist nach der Nutzerbeobachtung ein Kandidat für einen umschaltenden Steuereingang. Bis Flanken-/Pegelverhalten und Zustandsrückmeldung bestätigt sind, keine automatische Impulswiederholung oder automatische Wiederholversuche.

[Alle vollständigen Frames](Blau_Schalten_Frames.csv)
