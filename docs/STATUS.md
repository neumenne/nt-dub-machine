# Stand NT Dub Machine

Zuletzt geändert: 27.11.2026 (Handbuch geschrieben; b16 wartet auf Übertragung)

## 1. Stand jetzt
- **Auf dem NT läuft b14** („0.2 b14“, 35.000 Byte, installiert 27.11.2026 etwa 07:37 Uhr).
- **Am Mac fertig, noch nicht auf dem NT:** b15 (Echo-Länge auch von Hand sauber umblenden) und **b16** (Schritt 7: eigene Bedienung mit Encodern, Potis und Tasten, neues Display, kein „Zip“ nach Clear; 38.188 Byte). b16 enthält b15. Auf Manfreds Wunsch wird alles später zusammen übertragen.
- **Neu:** Handbuch auf Deutsch `docs/HANDBUCH.md` (Bedienung, Display, Klänge, alle Regler, Tipps); README auf den aktuellen Stand gebracht.

## 2. Wartet auf Manfred
1. **Wenn du bereit bist:** Okay, b16 auf den NT zu bringen (Claude lädt „Init“ über den Datei-Browser, installiert, Kurztest, lädt „Dub Machine Test“ wieder). Danach Hörtest Schritt für Schritt: Echo-Länge von Hand drehen; jedes Bedienelement; ob das NT-Menü weiter erreichbar ist.
2. Danach Schritt 8: Die acht Klänge passen laut Hörtest b14 schon. Offen nur: Stutter mit Loop (REPEAT/CHAOS), CV auf EVOLVE, Wahl MIX 1 % pro Raste und EVOLVE langsam/schnell. Dann ist Beta 0.2 fertig.
3. Wenn du magst: Handbuch lesen und sagen, was unklar ist.
4. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's prüfen).
5. Auf der Karte liegt `/presets/DubSoundTst.json` (von Claudes Test, nicht nötig). Löschen darfst nur du.

## 3. Letzte Testergebnisse
- Mac-Tests (b16): alle grün (neu `Tests/test_step7.cpp`), Objektprüfung bestanden, Review ohne schweren Fehler; Klang Sample für Sample gleich b15. CPU geschätzt 25–27 % mit SPACE 35.
- Mac-Tests (b15): alle grün, Objektprüfung bestanden, unabhängige Prüfung ohne Fehler.
- Mac-Tests (b14): alle grün (`sh Tests/run.sh`, neu `Tests/test_step6.cpp`), Objektprüfung bestanden, Review ohne schweren Fehler. CPU geschätzt höchstens etwa 28 % (Cloud).
- **NT b14:** Kurztest bestanden (56 Regler, Slot 19 %). Mit Fog Slot 27 %, gesamt bis 30 % (Grenze 35 %).
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b12:** Kurztest bestanden (56 Regler). Hall aus Slot 19 %, gesamt 20 %; mit Hall und Ducker Slot 25 %, gesamt bis 26,5 % (Grenze 35 %). Speicher: DRAM 8.537.184 Byte, SRAM 5.424 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b16 auf den NT (mit Manfreds Okay), Hörtest der Bedienung. Dann Schritt 8 (Feintuning der Klänge am Gerät mit Manfred) → Beta 0.2.
