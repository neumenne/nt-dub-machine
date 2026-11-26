# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (b9 läuft auf dem NT; Manfred will keine User-Presets im Plugin; Klärung, was genau entfernt wird)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b9** („NT DUB MACHINE 0.2 b9“, 30.964 Byte, installiert 26.11.2026 etwa 07:52 Uhr, ohne Aus-/Einschalten): dunkler Hall wie b8, dazu die Speicherplätze „User 1“ bis „User 4“. SOUND (Seite Performance) lädt, „Save to“ (Seite Presets) speichert. Die Plätze liegen im NT-Preset und halten nur, wenn danach das NT-Preset gespeichert wird.
- „Dub Machine Test“ ist neu geladen. Claude hat zum Test auf User 1 gespeichert (SPACE 35, Feedback 55, sonst die Preset-Werte); SOUND steht auf User 1. Nichts auf der Karte gespeichert.

## 2. Wartet auf Manfred
0. **Entscheiden:** Manfred möchte nicht, dass im Plugin User-Presets gespeichert werden (am NT fragt „Save to“ nicht nach, es speichert sofort). Soll die Funktion ganz entfernt werden (zurück zum Stand von b8), oder nur ruhen?
1. Bis dahin: am NT läuft b9; „Save to“ auf der Seite „Presets“ bitte nicht anfassen. Die angefangene b10 (Speichern erst nach 1,5 s) ist gestoppt und nicht committet.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b9): alle grün (`sh Tests/run.sh`, neu `Tests/test_slots.cpp`), Objektprüfung bestanden. Review b9: kein schwerer Fehler, Absicherungen eingebaut.
- Bekannt bei b9: Platz mit stark anderer Delay-Länge und Filter Soft gibt beim Laden einen kurzen lauten „Zip“ (wie beim Drehen von Hand); Manfred hört und entscheidet.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b9:** lädt auf 1.19.0, Kurztest bestanden (44 Regler, Slot 16 bis 17 %). Altes Preset unverändert. Speichern auf User 1 und Laden von Init / User 1 über nt_helper funktionieren. Mit Hall Slot 22 %, gesamt 24 % (Grenze 35 %). Speicher (b8): DRAM 8.537.184 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- Test der Plätze mit Manfred abschließen. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
