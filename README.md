# NT Dub Machine Beta 0.2 (in Arbeit)

Dub-Techno-Effekt-Plugin für den Expert Sleepers **disting NT** (Firmware 1.19.0, API 14).
Ein einfacher Akkord rein, ein sich entwickelnder Dub-Akkord raus.

- **Handbuch:** `docs/HANDBUCH.md`
- **Aktueller Stand:** `docs/STATUS.md`
- **Bauplan:** `docs/PLAN_v0.2.md`, Änderungen: `docs/CHANGELOG.md`

## Dateien

- `Plugin/NT_Dub_Machine.o`: das aktuell gebaute Plugin. Feste Kopien jeder Fassung liegen unter
  `Build/bN/` (Größe und Prüfsumme in `Build/build_manifest.json`).
- Auf der Karte ersetzt die Datei die alte unter `/programs/plug-ins/`; keine zweite Kopie behalten.
  Unter `Misc > Plug-ins > View info…` muss API14 stehen; die erste Displayzeile zeigt die Fassung.

## Bauen und prüfen (Mac)

- Bauen: `make -C Build CROSS=/path/arm-none-eabi-` (oder `sh Build/build_macos_arm64.sh`)
- Objekt prüfen: `python3 Build/audit_object.py /path/arm-none-eabi-`
- Tests: `sh Tests/run.sh` (etwa 15 Minuten). Hörbeispiele landen in `Tests/out/` (nicht eingecheckt).

Beta 0.1.1 (API 13, für ältere Firmware) bleibt im Git-Verlauf erhalten, Commit `a646c29`.
Die Vorgeschichte der API-Korrektur steht in `Documentation/API_Korrektur_DE.md`.
Das Projekt ist privat und wird nicht veröffentlicht.
