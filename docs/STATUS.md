# Stand NT Dub Machine

Zuletzt geändert: 28.11.2026 (nach Release v1.0.0)

## 1. Stand jetzt
- **Auf dem NT läuft Fassung 1.0** (Display „NT DUB MACHINE 1.0“, `NT_Dub_Machine.o` 46.600 Byte, sha256 `8f224a55…`), installiert am 28.11.2026 auf leerem „Init“. Kurztest bestanden, „1.0“ von Manfred abgelesen.
- **Release v1.0.0 ist angelegt** (https://github.com/neumenne/nt-dub-machine/releases/tag/v1.0.0, mit der Plugin-Datei). Das Repo ist noch privat.
- Webseite: https://neumenne.com/ntdubmachine/, Browser-Demo unter https://neumenne.com/ntdubmachine/lab/ (baut Manfreds Webseiten-Chat). GitHub Pages brauchen wir nicht.
- Fertig vorbereitet: README mit Links zur Webseite, Text für die NT Gallery (`docs/GALLERY.md`), Mail-Entwurf an Os (`docs/MAIL_OS.md`, nicht gesendet).

## 2. Wartet auf Manfred
1. **Repo öffentlich schalten** (GitHub → Settings → General → „Change visibility“). Erst dann funktioniert der Download-Link für andere.
2. **Einreichen in der NT Gallery** mit dem Text aus `docs/GALLERY.md` (Kategorie Effects, Sprache C++).
3. **Mail an Os** aus `docs/MAIL_OS.md` prüfen und selbst senden.
4. Wird `web/` neu gebaut: die Dateien auch im Webseiten-Ordner `ntdubmachine/lab/` ersetzen (Claude sagt dann Bescheid).
5. Hinweis: An NT-Eingang 7 kam kein Gate über 1 V an (Kabel oder Pam's prüfen).
6. Auf der Karte liegt `/presets/DubSoundTst.json` (von Claudes Test, nicht nötig). Löschen darfst nur du.

## 3. Letzte Testergebnisse
- **1.0 am NT:** Kurztest bestanden, „Dub Machine Test“ lädt sauber.
- **CPU (b21 = 1.0):** Shimmer Slot 32 % (gesamt 34,5 %), Cloud 32 %, Stutter 30 %, ohne Hall 19–20 % (Grenze 35 %).
- **Hörtests:** alle acht Klänge gut; THROW kräftig genug; Stutter mit mehr Grains gut; CV auf EVOLVE sauber; Bedienung (Potis, MIX, FREEZE, EVOLVE, SOUND, NT-Menü) gut.
- **Mac:** alle Host-Tests grün, Objektprüfung bestanden. Browser-Demo: Rechner-Test bestanden, noch nicht angehört.
- Speicher: DRAM etwa 8,5 MB (16 s Loop), Grains ohne neuen Speicher.

## 4. Nächster Schritt laut Bauplan
- Repo öffentlich, NT Gallery, Mail an Os (alles Manfred).
- Danach: Ideen nach 1.0 in `docs/PLAN_v1.0.md` gemeinsam auswählen.
