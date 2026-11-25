# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (b5 läuft am NT, Hörtest offen)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b5** („NT DUB MACHINE 0.2 b5“, 18.892 Byte, installiert 25.11.2026, von Manfred am Display abgelesen): ohne Clock weiterlaufen, Display „EXT LOST“.

## 2. Wartet auf Manfred
1. Hörtest b5 mit „Dub Machine Test“, Clock source „External CV“: Pam's stoppen (nach 2 Sekunden „EXT LOST“, Echo läuft weiter), Pam's starten („EXT LOCK“, kein Knacken). Für CPU- und Speichermessung: USB neu einstecken, in nt_helper neu verbinden.
2. Entscheiden: Soll der Kurztest mit 16 und 32 Sekunden Loop-Speicher noch laufen? Dafür müsste am NT kurz ein leeres Preset geladen sein (nichts speichern). Nicht dringend.
3. Freiwillig: härtesten Fall im eigenen Preset ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern).

## 3. Letzte Testergebnisse
- Mac-Tests (b5): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b5: kein schwerer Fehler.
- Review: „Halten“ unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext).
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- NT-Kurztest (Test-Slot, 8 Sekunden, Standardwerte): bestanden, 38 Regler, Slot 15 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte.
- Kurztest b5 vor dem Neustart (vorläufig): 8 Sekunden bestanden, Slot 15 %; 16 und 32 Sekunden nicht möglich, weil „Dub Machine Test“ statt „Init“ geladen war.
- Offen: Kurztest mit 16 und 32 Sekunden; warum der Slot mal 16 %, mal 19 % zeigt.

## 4. Nächster Schritt laut Bauplan
- Zuerst b5 („Clock-Ausfall“) von Manfred am NT hören lassen.
- Danach Schritt 3 im Bauplan (`docs/PLAN_v0.2.md`): **Plate Reverb** mit Wash-Rückführung.
