# WH-A: Anwärmen des zugänglichen Abgassensors

Versuch am 11.12.2026, Netzteil unverändert 12,2 V, Heizung meldet F0 (Ruhe). Nachträgliche Klarstellung des Nutzers: Der Sensor wurde mit einem Feuerzeug erwärmt, nicht mit den Fingern. Nach der Warmphase wurde die Wärmequelle entfernt. Zeitangaben in der CSV sind UTC.

Ergebnis: Byte 14 (ab 0 gezählt) reagiert eindeutig. Ausgangswert 07 hex = 7 dezimal, beim Anwärmen schrittweise bis 19 hex = 25 dezimal, danach beim Abkühlen wieder fallend (anschließend wieder bis zum stabilen Ausgangswert 7 dezimal). Byte 13 bleibt 00. Byte 7 und Byte 12 bleiben 48 hex = 72 dezimal; die Versorgung bleibt Byte 5/6 = 09/0C (12,09 V).

Byte 14 ist damit dem gezielt erwärmten Sensor zuzuordnen. Ob Byte 13 das High-Byte eines 16-Bit-Werts ist, kann bei diesen kleinen Werten nicht entschieden werden. Die absolute Temperaturskalierung/Einheit ist ohne unabhängige Referenztemperatur nicht kalibriert; Rohwert 7 darf nicht allein als nachgewiesene Umgebungstemperatur 7 °C interpretiert werden. Byte 7/12 sind in diesem Versuch unverändert und bleiben anderen Messgrößen zuzuordnen.

Die Rückkehr auf 7 ist über die letzten 20 Frames stabil bestätigt. Die Messung wurde beendet und COM8 freigegeben. Es wurde kein Startbefehl gesendet und keine Firmware geändert.
