# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (b7 mit dunklerem Hall am Mac fertig und geprüft; wartet auf Manfred)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b6** (Plate Reverb mit Wash, 26.676 Byte, installiert 25.11.2026 etwa 19:25 Uhr). Manfreds Hörtest: Hall zu hell, Startwerte zu mächtig; Wash sanft und zurücktretende Echos bleiben.
- **b7 ist am Mac fertig** (26.888 Byte, gebaut, getestet, unabhängig geprüft; noch nicht auf dem NT): Hall deutlich dunkler. Damping setzt jetzt eine feste Decke für die Höhen: 5 kHz bei 0, etwa 2,6 kHz bei 30, 1,4 kHz bei 60, 600 Hz bei 100. Startwerte: Reverb decay 40, Damping 30; SPACE weiter 0.

## 2. Wartet auf Manfred
0. **Frage zum Startwert von SPACE:** Soll SPACE bei 0 starten (Hall aus, bis du aufdrehst; alte Presets klingen wie bisher) oder bei 35 (Hall sofort an; dann bekommen vermutlich auch deine alten Presets beim Laden SPACE 35)?
1. **Okay für die Installation von b7 geben** und vorher am NT das leere Preset „Init“ laden. Danach „Dub Machine Test“ neu laden, „NT DUB MACHINE 0.2 b7“ ablesen und hören: SPACE 35, Reverb decay 40, Feedback 55, Damping erst 30, dann 0, 60 und 100. CPU ablesen (erwartet etwa 22 bis 23 %). Nichts speichern.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b7): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b7: kein schwerer Fehler; ein Test maß die Höhen-Abklingzeit nicht mehr sauber (behoben), dazu Kleinigkeiten (behoben). Danach alles noch einmal gebaut und getestet.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- Hall-CPU b7 am Mac geschätzt 7,1 Punkte (b6: 6,5; am NT gemessen etwa 6).
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- **CPU am NT mit Hall (b6):** Slot 22 %, gesamt 24 % (Grenze 35 %); der Hall kostet etwa 6 Punkte.
- NT-Kurztest b6 (leeres Preset „Init“, Hall aus): 8, 16 und 32 Sekunden bestanden, 42 Regler, Slot 16 bis 17 %.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden, mit b5 gemessen): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte. Für b6 berechnet: DRAM 8.537.168 Byte, am NT noch nicht gemessen.
- Offen: Speicher von b6 am NT; warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b7 (dunklerer Hall) mit Manfreds Okay auf den NT, hören und messen. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**. Neu im Bauplan bei Schritt 6: eigene Speicherplätze „User 1“ bis „User 4“.
