# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026, 21:09 (b12 läuft auf dem NT; geführter Test läuft)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b12** („NT DUB MACHINE 0.2 b12“, 32.660 Byte, installiert 26.11.2026 etwa 21:09 Uhr, ohne Aus-/Einschalten): THROW, Ducker, Freeze-CV; sonst wie b11.
- „Dub Machine Test“ ist neu geladen; für den Test gesetzt (nicht gespeichert): Feedback 55, DUB DELAY 60, SPACE 35, Duck CV None (Tiefe 100, Rückkehr 80 ms), Freeze CV = Input 7.

## 2. Wartet auf Manfred
0. **Test b12, Schritt 8 (Freeze-Gate):** Auch nach dem Umstellen kein „FREEZE“. Gegenprobe von Claude: An Eingang 7 kommt ein Signal an (Ducker reagiert), aber es erreicht nie 1 Volt (THROW reagiert auf demselben Eingang nicht; an Eingang 5 ging THROW). Bitte an Pam's prüfen: Pegel/Level dieses Ausgangs (voll, etwa 5 V), Ausgang wirklich Gate, Kabel wirklich in Eingang 7. Display zeigt 58–60 BPM bei externer Clock.
1. Danach: THROW per Regler, Halten, Ducker (Eingang 6), Freeze-Gate (Eingang 7).
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b12): alle grün (`sh Tests/run.sh`, neu `Tests/test_step5.cpp`), Objektprüfung bestanden. Review b12: kein schwerer Fehler, drei Punkte behoben. CPU geschätzt ohne Hall 18 %, ungünstigster Fall 25 %.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b12:** Kurztest bestanden (56 Regler, Slot 18 bis 19 %); „Dub Machine Test“ lädt sauber. Hall aus Slot 19 %, gesamt 20 % (Grenze 35 %).
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- Geführten Test b12 abschließen. Danach Schritt 6 (eingebaute Presets).
