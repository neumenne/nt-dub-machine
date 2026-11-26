# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (b8 läuft auf dem NT; b9 mit User 1 bis 4 ist am Mac fertig und geprüft; wartet auf Manfreds Okay)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b8** („NT DUB MACHINE 0.2 b8“, 26.892 Byte, installiert 25.11.2026 etwa 20:53 Uhr, ohne Aus-/Einschalten): dunkler Plate Reverb mit Wash. Damping setzt die Decke für die Höhen (5 kHz bei 0, 1,4 kHz bei 60, 600 Hz bei 100). Startwerte: SPACE 0, Reverb decay 40, Damping 60, Wash 0.
- „Dub Machine Test“ ist neu geladen und steht auf den gespeicherten Werten (Feedback 70, SPACE 0). Manfreds guter Klang: SPACE 35, Reverb decay 40, Damping 60, Feedback 55.
- **Schritt 3 (Hall) ist abgeschlossen.**
- **b9 (Speicherplätze „User 1“ bis „User 4“) ist am Mac fertig** (30.964 Byte, gebaut, getestet, unabhängig geprüft, committet; noch nicht auf dem NT). Zwei neue Regler: SOUND (Init, User 1 bis 4) lädt, „Save to“ speichert (mit Bestätigung). Die Plätze liegen im NT-Preset: jedes NT-Preset hat eigene, und sie halten nur, wenn danach das NT-Preset gespeichert wird.

## 2. Wartet auf Manfred
0. **Okay für die Installation von b9 geben.** Claude installiert, lädt „Dub Machine Test“ neu und führt durch den Test: Klang einstellen, auf User 1 speichern, verstellen, User 1 laden. Für den Test „bleibt es nach dem Speichern des NT-Presets erhalten“ braucht es zusätzlich ein Ja zum Speichern eines NEUEN Test-Presets.
1. Freiwillig: erste Displayzeile im Plugin ablesen („NT DUB MACHINE 0.2 b8“).
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b9): alle grün (`sh Tests/run.sh`, neu `Tests/test_slots.cpp`), Objektprüfung bestanden. Review b9: kein schwerer Fehler, Absicherungen eingebaut.
- Bekannt bei b9: Platz mit stark anderer Delay-Länge und Filter Soft gibt beim Laden einen kurzen lauten „Zip“ (wie beim Drehen von Hand); Manfred hört und entscheidet.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b8:** Kurztest 16 Sekunden bestanden (42 Regler, Slot 16 bis 17 %). „Dub Machine Test“: Hall aus Slot 16 %, gesamt 18 %; mit Hall (b7 gemessen, SPACE 35) Slot 22 %, gesamt 24 % (Grenze 35 %). Speicher: DRAM 8.537.184 Byte (Grenze 12 MB), SRAM 4.592 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b9 mit Manfreds Okay auf den NT und geführter Test der Plätze. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
