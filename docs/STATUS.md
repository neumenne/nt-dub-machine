# Stand NT Dub Machine

Zuletzt geändert: 27.11.2026 (b18 mit Grains am Mac fertig; Übertragung später)

## 1. Stand jetzt
- **Auf dem NT läuft b14** („0.2 b14“, 35.000 Byte, installiert 27.11.2026 etwa 07:37 Uhr).
- **Am Mac fertig, noch nicht auf dem NT:** b15 (Echo-Länge von Hand sauber umblenden), b16 (eigene Bedienung und Display), **b18** (Beta 0.3: Grains Mist/Shine/Pulse, neue Seite „Grain“, Cloud/Shimmer/Stutter mit Grains; 44.764 Byte, Display „0.3 b18“). b18 enthält alles davor.
- Handbuch: `docs/HANDBUCH.md` (mit Seite Grain).

## 2. Wartet auf Manfred
1. **Wenn du bereit bist:** Okay, b18 auf den NT zu bringen (Claude lädt „Init“ über den Datei-Browser, installiert, Kurztest, lädt „Dub Machine Test“ wieder).
2. Danach Hörtest Schritt für Schritt: Bedienung (Encoder, Potis, Tasten, NT-Menü erreichbar), Echo-Länge von Hand, dann Grains: Cloud, Shimmer, Stutter, und GRAIN von Hand in Mist/Shine/Pulse. CPU mit Cloud und Shimmer messen.
3. Offen aus Schritt 8: Stutter mit Loop (REPEAT/CHAOS), CV auf EVOLVE, MIX 1 % pro Raste, EVOLVE langsam/schnell.
4. Zum Vorhören am Mac (ohne NT): `Tests/out/sound_Cloud_b18.wav`, `sound_Shimmer_b18.wav`, `sound_Stutter_b18.wav`, `grain_mist.wav`, `grain_shine12_feed.wav`, `grain_pulse.wav`.
5. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's prüfen).
6. Auf der Karte liegt `/presets/DubSoundTst.json` (von Claudes Test, nicht nötig). Löschen darfst nur du.

## 3. Letzte Testergebnisse
- Mac-Tests (b18): alle grün (neu `Tests/test_grains.cpp`), Objektprüfung bestanden, unabhängige Prüfung ohne schweren Fehler. Mit GRAIN 0 Sample für Sample gleich b16; Fog, Deep Water, Tape Echo, Clean, Init unverändert.
- CPU geschätzt (b18): Cloud 31 %, Shimmer 32 %, Stutter 29 % (Grenze 35 %). Ein strengerer Bezug ergibt bis 35,4 %. Erst die Messung am NT entscheidet.
- Mac-Tests (b16): alle grün; Klang gleich b15. CPU geschätzt 25–27 % mit SPACE 35.
- **NT b14:** Kurztest bestanden (56 Regler, Slot 19 %). Mit Fog Slot 27 %, gesamt bis 30 %.
- **Hörtest b14:** alle acht Klänge wechseln sauber und passen.
- Speicher am NT (b12): DRAM 8.537.184 Byte, SRAM 5.424 Byte. Grains brauchen keinen neuen DRAM.

## 4. Nächster Schritt laut Bauplan
- b18 auf den NT (mit Manfreds Okay), Hörtest Bedienung und Grains, CPU messen.
- Dann Werte nach Gehör (Schritt 8 und Grains) → Beta 0.2/0.3 fertig.
