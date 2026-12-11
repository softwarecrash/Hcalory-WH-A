# WH-A: Zweiter Abgassensor-Wärmetest

Datum: 11.12.2026. Ausgangsbedingung laut Nutzer etwa 20 °C Raumtemperatur. Der Sensor wurde extern erwärmt; die tatsächliche Sensortemperatur wurde nicht unabhängig gemessen. Keine Start-/Stoppbefehle gesendet, Firmware unverändert.

198 gültige Antwortframes über COM8 mitgelesen. Beginn 2026-12-10T23:37:08.610465+00:00, Ende 2026-12-10T23:40:37.715738+00:00 (UTC).

## Beobachtung

- Ausgang Byte 13/14: 00/07, Rohwert 7.
- Maximum: 00/23, Rohwert 35 bei 2026-12-10T23:38:01.881214+00:00.
- Nach Entfernen der Wärmequelle kontinuierlich fallend, zuletzt wieder 7, in den letzten 15 Frames stabil.
- Byte 13 bleibt über sämtliche Frames 00. Byte 7 und 12: {('72', '72'): 80, ('72', '73'): 44, ('73', '73'): 74}.
- Status durchgehend {'F0': 198}; Versorgung {'12.09': 198} V.

## Schlussfolgerung

Byte 14 reagiert wiederholbar auf die Erwärmung dieses Sensors und kehrt auf den Ausgangswert zurück. Die zweite Kurve lautet 7 → 35 → 7. Byte 13 als höherwertiges Byte eines 16-Bit-Felds bleibt eine Hypothese: Ein Übertrag wurde nicht beobachtet. Ebenso bleibt eine skalierte Einbyte-Darstellung möglich. Der im CSV zusätzlich berechnete Wert raw13_14_be ist nur eine dokumentierte Rechenhypothese, keine bestätigte Decodierung.

Da bei etwa 20 °C Raumtemperatur ein Rohwert 7 beobachtet wurde und die tatsächliche Sensortemperatur während der Erwärmung unbekannt ist, werden die Werte nicht direkt als Celsius ausgegeben. Ein Referenzmesswert, Sensordatenblatt oder späterer regulärer Heizbetrieb ist nötig, um Skalierung und Wortbreite zu klären. Weiteres unkontrolliertes Erhitzen ist dafür nicht erforderlich.

Die Aufzeichnung ist beendet; COM8 wurde freigegeben.

[Komplette Rohframes](Abgassensor_Zweiter_Test.csv)
