# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (Hörtest b6 liegt vor; b7 mit dunklerem Hall in Arbeit; eine Frage an Manfred offen)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b6** (Plate Reverb mit Wash, 26.676 Byte, installiert 25.11.2026 etwa 19:25 Uhr). Manfreds Hörtest: Hall zu hell, Startwerte zu mächtig; Wash sanft und zurücktretende Echos bleiben.
- **b7 ist am Mac in Arbeit:** Hall deutlich dunkler (Höhen bis etwa 3 bis 5 kHz, Damping 100 wirklich dumpf), Reverb decay startet bei 40.

## 2. Wartet auf Manfred
0. **Frage zum Startwert von SPACE:** Soll SPACE bei 0 starten (Hall aus, bis du aufdrehst; alte Presets klingen wie bisher) oder bei 35 (Hall sofort an; dann bekommen vermutlich auch deine alten Presets beim Laden SPACE 35)?
1. Danach: Okay für die Installation von b7 geben und vorher am NT das leere Preset „Init“ laden.
2. Freiwillig: härtesten Fall im eigenen Preset ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern).

## 3. Letzte Testergebnisse
- Mac-Tests (b6): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b6: drei Funde, alle behoben und mit Test belegt. Hall-CPU geschätzt 6,5 Punkte (6 bis 8), noch nicht am NT gemessen.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- **CPU am NT mit Hall (b6):** Slot 22 %, gesamt 24 % (Grenze 35 %); der Hall kostet etwa 6 Punkte.
- NT-Kurztest b6 (leeres Preset „Init“, Hall aus): 8, 16 und 32 Sekunden bestanden, 42 Regler, Slot 16 bis 17 %.
- Review: „Halten“ unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext).
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden, mit b5 gemessen): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte. Für b6 berechnet: DRAM 8.537.168 Byte, am NT noch nicht gemessen.
- Offen: Speicher von b6 am NT; warum der Slot mal 16 %, mal 19 % zeigt.

## 4. Nächster Schritt laut Bauplan
- b7 (dunklerer Hall) am Mac fertig bauen, testen und prüfen, dann mit Manfreds Okay auf den NT. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
