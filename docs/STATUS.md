# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (b5 „Clock-Ausfall“ am Mac fertig)

## 1. Stand jetzt
- **Auf dem NT läuft b4** („NT DUB MACHINE 0.2 b4“, 18.716 Byte, installiert 25.11.2026 um 14:45 Uhr, von Manfred am Display abgelesen).
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **b5 („ohne Clock weiterlaufen“, Display „EXT LOST“) ist am Mac fertig**: gebaut, getestet, unabhängig geprüft (18.892 Byte). Noch nicht auf dem NT.

## 2. Wartet auf Manfred
1. **b5 ist zur Installation freigegeben, aber der NT antwortet nt_helper gerade nicht.** Bitte USB-Kabel am NT neu einstecken und in nt_helper neu verbinden (nt_helper nicht beenden), dann Bescheid geben. Nach der Installation: NT aus/an, „0.2 b5“ ablesen, Clock source „External CV“, Pam's stoppen (nach 2 Sekunden „EXT LOST“, Echo läuft weiter) und wieder starten („EXT LOCK“, kein Knacken).
2. Entscheiden: Soll der Kurztest mit 16 und 32 Sekunden Loop-Speicher noch laufen? Dafür müsste am NT kurz ein leeres Preset geladen sein (nichts speichern). Nicht dringend.
3. Freiwillig: härtesten Fall im eigenen Preset ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern).

## 3. Letzte Testergebnisse
- Mac-Tests (b5): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b5: kein schwerer Fehler.
- Review: „Halten“ unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext).
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- NT-Kurztest (Test-Slot, 8 Sekunden, Standardwerte): bestanden, 38 Regler, Slot 15 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte.
- Offen: Kurztest mit 16 und 32 Sekunden; warum der Slot mal 16 %, mal 19 % zeigt.

## 4. Nächster Schritt laut Bauplan
- Zuerst b5 („Clock-Ausfall“) am NT installieren und von Manfred hören lassen.
- Danach Schritt 3 im Bauplan (`docs/PLAN_v0.2.md`): **Plate Reverb** mit Wash-Rückführung.
