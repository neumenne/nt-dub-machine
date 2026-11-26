# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (b11 läuft auf dem NT; b12 mit THROW, Ducker und CV-Eingängen ist am Mac fertig und geprüft; wartet auf Manfreds Okay)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b11** („NT DUB MACHINE 0.2 b11“, 30.568 Byte, installiert 26.11.2026 etwa 19:45 Uhr, ohne Aus-/Einschalten): wie b10, dazu EVOLVE (Regler auf Performance, Seite „Evolve“).
- **Hörtest b11 bestanden:** EVOLVE 50 „gut, sanft“, 100 „passend“, einzelne Ziele gefallen, Halten hält, kein Hall bei SPACE 0. **Schritt 4 ist abgeschlossen.** Die Regler stehen wieder auf den Preset-Werten; nichts gespeichert.
- **b12 ist am Mac fertig** (32.660 Byte, getestet, unabhängig geprüft, committet; noch nicht auf dem NT): THROW (Performance + Eingang), Ducker (Seite „Duck“ + Eingang), Freeze-CV. Ohne Kabel klingt alles wie b11.

## 2. Wartet auf Manfred
0. **Okay für die Installation von b12 geben.** Für den Test bereithalten: Pam's-Gate an NT-Eingang 5 (Throw), Kick-Trigger an Eingang 6 (Duck), Gate an Eingang 7 (Freeze).
1. Freiwillig vorher: Hörbeispiele `Tests/out/step5_*.wav`.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b12): alle grün (`sh Tests/run.sh`, neu `Tests/test_step5.cpp`), Objektprüfung bestanden. Review b12: kein schwerer Fehler, drei Punkte behoben. CPU geschätzt ohne Hall 18 %, ungünstigster Fall 25 %.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b11:** Kurztest bestanden (50 Regler, Slot 17 %). Hall aus Slot 17 %, gesamt 19 %; mit Hall und EVOLVE 100 Slot 23 %, gesamt 24,5 % (Grenze 35 %). Speicher (b8): DRAM 8.537.184 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b12 mit Manfreds Okay auf den NT und geführter Test (Eingänge 5, 6, 7). Danach Schritt 6 (eingebaute Presets).
