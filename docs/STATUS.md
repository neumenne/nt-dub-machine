# Stand NT Dub Machine

Zuletzt geändert: 27.11.2026 (b13 läuft auf dem NT; b14 mit acht Klängen ist am Mac fertig und geprüft; wartet auf Manfreds Okay)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b13** („NT DUB MACHINE 0.2 b13“, 32.668 Byte, installiert 26.11.2026 etwa 21:47 Uhr, ohne Aus-/Einschalten): THROW, Ducker (Start Tiefe 100, Rückkehr 80 ms), Freeze-CV, EVOLVE, dunkler Hall.
- **Test b12 bestanden:** THROW (Gate und Regler), Halten mit Würfen, Ducker, Freeze-Gate. **Schritt 5 ist abgeschlossen.** Die Regler stehen wieder auf den Preset-Werten; nichts gespeichert.
- **b14 ist am Mac fertig** (35.000 Byte, getestet, unabhängig geprüft, committet; noch nicht auf dem NT): SOUND mit acht Klängen, Wechsel der Echo-Länge ohne „Zip“, Klangname im Display.

## 2. Wartet auf Manfred
0. **Okay für die Installation von b14 geben.** Danach geführter Hörtest aller acht Klänge; dabei darf einmal ein neues Test-Preset „DubSoundTst“ gespeichert werden.
1. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's-Ausgang prüfen); an Eingang 5 funktioniert alles.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b14): alle grün (`sh Tests/run.sh`, neu `Tests/test_step6.cpp`), Objektprüfung bestanden, Review ohne schweren Fehler. CPU geschätzt höchstens etwa 28 % (Cloud).
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b12:** Kurztest bestanden (56 Regler). Hall aus Slot 19 %, gesamt 20 %; mit Hall und Ducker Slot 25 %, gesamt bis 26,5 % (Grenze 35 %). Speicher: DRAM 8.537.184 Byte, SRAM 5.424 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b14 mit Manfreds Okay auf den NT und Hörtest der Klänge; seine Korrekturen sammeln für Schritt 8. Danach Schritt 7 (eigene Bedienoberfläche).
