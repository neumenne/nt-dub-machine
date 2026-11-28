# Stand NT Dub Machine

Zuletzt geändert: 28.11.2026 (Release 1.0 vorbereitet)

## 1. Stand jetzt
- **Auf dem NT läuft b18** („0.3 b18“, 44.764 Byte, installiert 27.11.2026 auf leerem „Init“; Kurztest bestanden: 65 Regler, Slot 19–20 %). „Dub Machine Test“ lädt sauber: Slot 22 %, gesamt 23,5 %.
- **Auf dem NT läuft b19** („0.3 b19“, 45.268 Byte, installiert 27.11.2026 abends auf leerem „Init“; Kurztest bestanden: 65 Regler, Slot 19 %). „Dub Machine Test“ lädt sauber (Slot 19 %, gesamt 21 %). Neu: THROW kräftiger, Stutter mit mehr Grains, weniger CPU, MIX groß im Display. Englisches Handbuch `docs/MANUAL.md`.
- b18 enthält b15 (Echo-Länge von Hand sauber umblenden), b16 (eigene Bedienung und Display) und (Beta 0.3: Grains Mist/Shine/Pulse, neue Seite „Grain“, Cloud/Shimmer/Stutter mit Grains; 44.764 Byte, Display „0.3 b18“). b18 enthält alles davor.
- Handbuch: `docs/HANDBUCH.md` (mit Seite Grain).

## 2. Wartet auf Manfred
1. **Release v1.0.0 ist angelegt** (https://github.com/neumenne/nt-dub-machine/releases/tag/v1.0.0, mit `NT_Dub_Machine.o`, 46.600 Byte). Das Repo ist privat; öffentlich schalten machst du selbst.
2. Browser-Demo `web/` ist fertig und lokal getestet; GitHub Pages schaltest du ein, wenn das Repo öffentlich ist.
3. Danach: Einreichen in der NT Gallery; auf Wunsch Entwurf einer Mail an Os (du schickst selbst).
4. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's prüfen).
5. Auf der Karte liegt `/presets/DubSoundTst.json` (von Claudes Test, nicht nötig). Löschen darfst nur du.

## 3. Letzte Testergebnisse
- **b21 am NT:** Shimmer 32 % (gesamt 34,5 %), Cloud 32 %, Stutter 30 %; Shimmer klingt wie vorher; Stutter mit Loop gut; CV auf EVOLVE sauber.
- **Hörtest b18 (Manfred):** Bedienung komplett gut (Potis ohne Sprung, MIX 1 %, FREEZE, EVOLVE langsam/schnell, SOUND, NT-Menü erreichbar). THROW zu schwach. Cloud und Shimmer gefallen, Stutter zu wenig (mit GRAIN 85 / Density 90 gut).
- **CPU b18 am NT:** Cloud 31 % (gesamt 34,5 %), Shimmer 33 % (gesamt 36 %, zu hoch), Stutter 29 % (gesamt 32,5 %).
- Mac-Tests (b18): alle grün (neu `Tests/test_grains.cpp`), Objektprüfung bestanden, unabhängige Prüfung ohne schweren Fehler. Mit GRAIN 0 Sample für Sample gleich b16; Fog, Deep Water, Tape Echo, Clean, Init unverändert.
- CPU geschätzt (b18): Cloud 31 %, Shimmer 32 %, Stutter 29 % (Grenze 35 %). Ein strengerer Bezug ergibt bis 35,4 %. Erst die Messung am NT entscheidet.
- Mac-Tests (b16): alle grün; Klang gleich b15. CPU geschätzt 25–27 % mit SPACE 35.
- **NT b14:** Kurztest bestanden (56 Regler, Slot 19 %). Mit Fog Slot 27 %, gesamt bis 30 %.
- **Hörtest b14:** alle acht Klänge wechseln sauber und passen.
- Speicher am NT (b12): DRAM 8.537.184 Byte, SRAM 5.424 Byte. Grains brauchen keinen neuen DRAM.

## 4. Nächster Schritt laut Bauplan
- Repo öffentlich schalten und Pages einschalten (Manfred), dann NT Gallery.
- Dann Werte nach Gehör (Schritt 8 und Grains) → Beta 0.2/0.3 fertig.
