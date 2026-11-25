# NT Dub Machine Beta 0.2 (in Arbeit)

**Aktueller Stand: Schritt 2 von Beta 0.2 läuft auf dem NT (ohne „Halten“); die Fassung mit „Halten über 100 %“ ist auf dem Mac fertig und getestet, aber noch nicht installiert.** Neu: vier Regler (TONE, Filter type, Resonance, Saturation), Feedback bis 110 % und ein Begrenzer am Ausgang. Über 100 % Feedback wird das Echo gehalten statt aufgeschaukelt. Mit den Standardwerten der neuen Regler klingt alles wie Beta 0.1.1.

Seit dem 25.11.2026 wird das Plug-in gegen den offiziellen API14-Header gebaut (distingNT_API, Tag `v1.19.0`). Es lädt damit nicht mehr auf Firmware 1.18.0 und älter. Für ältere Firmware bleibt Beta 0.1.1 (API13) im Git-Verlauf erhalten, Commit `a646c29`.

## Direkt verwenden

`Plugin/NT_Dub_Machine.o` ist die gebaute ARM-Datei. Sie ersetzt die alte Datei unter `/programs/plug-ins/` auf der MicroSD; keine zweite Kopie der alten Version behalten. In `Misc > Plug-ins > View info…` muss API14 erscheinen. Die eigene Displayansicht zeigt „NT DUB MACHINE 0.2 dev“.

## Inhalt

Vollständiger Source, unveränderter offizieller API14-Header, ARM-.o, Build-Anleitung, Makefile, Compiler-Downloadhelfer, ABI-Sicherungen, Objektprüfskript, Hosttests und Testprotokolle. Pläne stehen in `docs/`.

Build: `sh Build/build_macos_arm64.sh` oder `make -C Build CROSS=/path/arm-none-eabi-`.

Tests: `sh Tests/run.sh` (etwa 45 Sekunden). Hörbeispiele als WAV nach `Tests/out/`: `sh Tests/render.sh`.

Objekt prüfen: `python3 Build/audit_object.py /path/arm-none-eabi-`.

## Grenzen

Stand Schritt 2 (25.11.2026): Cross-Build, Objektprüfung, alle Mac-Tests inklusive Dauerläufen und fünf unabhängige Test- und Prüfdurchgänge bestanden. Diese Fassung wurde noch nicht auf dem Gerät ausgeführt; CPU-Last (geschätzt 14,5 bis 16 %, im ungünstigsten Fall bis 19 %), das Laden alter Presets mit vier zusätzlichen Reglern und der Klang sind am NT noch zu prüfen. Auf dem NT liegt die Fassung aus Schritt 1 mit 16 Sekunden Startwert.

Stand Schritt 1: Cross-Build, Objektprüfung, Sanitizer-Tests, simulierter 20-Minuten-Audiolauf und unabhängige Code-Prüfung bestanden. Kurztest am Gerät am 25.11.2026 bestanden (Firmware 1.19.0): Plug-in lädt, 34 Parameter (33 eigene plus „Bypass“ des NT), 13 % CPU bei 8 und bei 32 Sekunden Loop-Speicher. Die danach gebaute Fassung mit 16 Sekunden als Startwert für den Loop-Speicher ist ebenfalls installiert und besteht denselben Kurztest (13 % CPU mit Startwert, 8 und 32 Sekunden); dass der Startwert am Gerät wirklich 16 anzeigt, ist noch nicht abgelesen. Hörtest durch Manfred am 25.11.2026 bestanden (klingt wie vorher). Der Speicherbedarf wurde am Gerät nicht gemessen. Loop-Audio bleibt flüchtig im RAM. Das Projekt ist privat und wird nicht veröffentlicht.

Die Vorgeschichte der API-Korrektur von Beta 0.1 auf 0.1.1 steht in `Documentation/API_Korrektur_DE.md`.
