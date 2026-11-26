# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (auf dem NT läuft noch b9; b10 ohne User-Plätze ist am Mac fertig; wartet auf Manfreds Okay)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft noch b9** (mit „Save to“ und User 1 bis 4). Manfred will keine User-Presets im Plugin; „Save to“ bitte nicht anfassen und das Preset nicht speichern. Auf der Karte ist nichts gespeichert.
- **b10 ist am Mac fertig** (27.216 Byte, getestet, committet): „Save to“ und die User-Plätze sind entfernt, das Plugin speichert nichts Eigenes. SOUND bleibt (nur „Init“, ohne Wirkung) als Platz für die eingebauten Presets aus Schritt 6. Ping pong blendet weich um. Sonst wie b8.

## 2. Wartet auf Manfred
0. **Okay für die Installation von b10 geben.** Claude installiert und lädt „Dub Machine Test“ neu.
1. Danach kurz prüfen: Seite „Presets“ ist weg, SOUND zeigt „Init“, Klang wie vorher.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b10): alle grün (`sh Tests/run.sh`, neu `Tests/test_b10.cpp`), Objektprüfung bestanden.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- NT b9: lädt auf 1.19.0, altes Preset unverändert; „Save to“ speichert am Gerät sofort, ohne Nachfrage. Mit Hall Slot 22 %, gesamt 24 % (Grenze 35 %). Speicher (b8): DRAM 8.537.184 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b10 mit Manfreds Okay auf den NT. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
