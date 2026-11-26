# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026, 19:45 (b11 mit EVOLVE läuft auf dem NT; Hörtest mit Manfred läuft)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b11** („NT DUB MACHINE 0.2 b11“, 30.568 Byte, installiert 26.11.2026 etwa 19:45 Uhr, ohne Aus-/Einschalten): wie b10, dazu EVOLVE (Regler auf Performance, Seite „Evolve“).
- „Dub Machine Test“ ist neu geladen; für den Hörtest stehen (nicht gespeichert): SPACE 35, Feedback 55, EVOLVE 50, Evolve rate 4 bars. CPU damit: Slot 23 %, gesamt 24,5 %.

## 2. Wartet auf Manfred
0. **Hörtest b11, Schritt 2:** EVOLVE 0 klingt wie vorher (bestätigt). Jetzt: EVOLVE 50, Evolve rate 4 Takte, etwa eine Minute hören. Ändern sich Klangfarbe und Breite langsam? Gibt es Sprünge oder störendes Leiern?
1. Danach führt Claude durch EVOLVE 50 und 100, einzelne Ziele, Halten und SPACE 0.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b11): alle grün (`sh Tests/run.sh`, neu `Tests/test_step4.cpp`), Objektprüfung bestanden. Review b11: kein schwerer Fehler, zwei Punkte behoben. EVOLVE-CPU geschätzt +0,1 bis 0,2 Punkte.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b11:** Kurztest bestanden (50 Regler, Slot 17 %); „Dub Machine Test“ lädt sauber mit EVOLVE 0. Hall aus Slot 17 %, gesamt 19 %; mit SPACE 35 Slot 23 %, gesamt 21,5 % (Grenze 35 %). Speicher (b8): DRAM 8.537.184 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- Hörtest b11 abschließen (Stärke, Ziele, Rate). Danach Schritt 5 (THROW, Ducker, CV-Eingänge).
