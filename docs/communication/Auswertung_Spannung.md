# WH-A: Spannungsfeld

Messung 11.12.2026 über USB COM8, 115200 Baud; gültige EA-Antwortframes der Heizung. Netzteilwerte vom Nutzer eingestellt und bestätigt; kein unabhängiger Multimeterabgleich. Bytepositionen ab 0. Je Plateau wurden zehn zuletzt eingegangene Frames ausgewertet.

| Netzteil-Sollwert | Byte 5 dezimal | Byte 6 dezimal | Byte 6 + Byte 5 / 100 |
|---|---|---|---|
| 12.00 V | 90 | 11 | 11.90 V (10/10 Frames) |
| 12.50 V | 38 | 12 | 12.38 V (10/10 Frames) |
| 13.00 V | 90 | 12 | 12.90 V (10/10 Frames) |
| 12.00 V (Rückkehr) | 90 | 11 | 11.90 V (10/10 Frames) |
| 12.20 V | 9 | 12 | 12.09 V (10/10 Frames) |

Die Werte und die wiederholte Rückkehr auf 12,0 V stützen die Decodierung: Byte 6 enthält ganze Volt, Byte 5 die Nachkommastellen in Hundertstelvolt (dezimal, nicht BCD und nicht ein binäres Little-Endian-Wort). Die Anzeige der Heizung liegt im geprüften Bereich ungefähr 0,1 V unter dem Netzteil-Sollwert. Diese Abweichung wird nicht automatisch kompensiert: Messpunkt, Leitungsspannungsabfall und Kalibrierung sind nicht getrennt untersucht. Die Firmware wurde während der Messung weder geflasht noch zum Starten angesteuert.
