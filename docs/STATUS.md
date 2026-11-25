# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026, 20:41 (b7 läuft auf dem NT; Hörtest mit Manfred läuft in Claude Code)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b7** („NT DUB MACHINE 0.2 b7“, 26.888 Byte, installiert 25.11.2026 etwa 20:41 Uhr, ohne Aus-/Einschalten): Hall deutlich dunkler. Damping setzt eine feste Decke für die Höhen: 5 kHz bei 0, etwa 2,6 kHz bei 30, 1,4 kHz bei 60, 600 Hz bei 100. Startwerte: Reverb decay 40, Damping 30, SPACE 0.
- „Dub Machine Test“ ist neu geladen. Für den Hörtest stehen (nicht gespeichert): SPACE 35, Reverb decay 40, Damping 100, Feedback 55.

## 2. Wartet auf Manfred
0. **Hörtest b7, Schritt 3:** Damping 30 war zu hell, **Damping 60 passt** (Höhen bis etwa 1,4 kHz). Jetzt steht Damping 100 (bis etwa 600 Hz): Ist das als dunkelstes Ende richtig, oder zu dumpf? Danach Damping 0 (hellstes Ende).
1. Bitte einmal die erste Displayzeile im Plugin ablesen: „NT DUB MACHINE 0.2 b7“.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b7): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b7: kein schwerer Fehler; ein Test maß die Höhen-Abklingzeit nicht mehr sauber (behoben), dazu Kleinigkeiten (behoben). Danach alles noch einmal gebaut und getestet.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b7:** Kurztest 16 Sekunden bestanden (42 Regler, Slot 16 %). „Dub Machine Test“: Hall aus Slot 16 %, gesamt 18 %; mit Hall (SPACE 35) Slot 22 %, gesamt 24 % (Grenze 35 %). Altes Preset lädt sauber (SPACE 0).
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden, mit b5 gemessen): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte. Für b6 berechnet: DRAM 8.537.168 Byte, am NT noch nicht gemessen.
- Offen: Speicher von b6 am NT; warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- Hörtest b7 abschließen. Danach die User-Speicherplätze („User 1“ bis „User 4“) planen und Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
