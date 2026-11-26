# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (b12 läuft auf dem NT; b13 mit neuen Ducker-Startwerten am Mac fertig; wartet auf Manfreds Okay)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b12** („NT DUB MACHINE 0.2 b12“, 32.660 Byte, installiert 26.11.2026 etwa 21:09 Uhr, ohne Aus-/Einschalten): THROW, Ducker, Freeze-CV; sonst wie b11.
- **Test b12 bestanden:** THROW (Gate und Regler), Halten mit Würfen, Ducker, Freeze-Gate. **Schritt 5 ist abgeschlossen.** Die Regler stehen wieder auf den Preset-Werten; nichts gespeichert.
- **b13 ist am Mac fertig** (32.668 Byte, getestet, committet; noch nicht auf dem NT): wie b12, nur startet der Ducker mit Tiefe 100 und Rückkehr 80 ms.

## 2. Wartet auf Manfred
0. **Okay für die Installation von b13 geben.** Claude installiert und lädt „Dub Machine Test“ neu (kein Test mit Kabeln nötig).
1. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's-Ausgang prüfen); an Eingang 5 funktioniert alles.
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b13): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. b12: Review ohne schweren Fehler, drei Punkte behoben.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b12:** Kurztest bestanden (56 Regler). Hall aus Slot 19 %, gesamt 20 %; mit Hall und Ducker Slot 25 %, gesamt bis 26,5 % (Grenze 35 %). Speicher: DRAM 8.537.184 Byte, SRAM 5.424 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- Schritt 6 im Bauplan (`docs/PLAN_v0.2.md`): **eingebaute Presets** (SOUND mit 8 Klängen, Überblendung, Preset-Wechsel ohne „Zip“) planen und Manfred zeigen.
