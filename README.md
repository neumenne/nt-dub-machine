# NT Dub Machine Beta 0.1.1

**Korrigierter API13-Build für die bestätigte Firmware 1.18.0.**

Die alte Beta 0.1 meldete fälschlich API14 und wurde deshalb vom Gerät mit „Incompatible API version“ abgewiesen. Diese Version wurde gegen den vollständigen offiziellen API13-Header neu kompiliert. Versionskennung, Factory-Datenlayout, Zielarchitektur und verwendete Funktionen wurden geprüft. Der Audio-DSP ist unverändert.

## Direkt verwenden

`Plugin/NT_Dub_Machine.o` ist die tatsächlich neu kompilierte ARM-Datei. Bei ausgeschaltetem Modul die alte Datei unter `/programs/plug-ins/` auf der MicroSD ersetzen. Keine zweite Kopie der alten Version behalten. Neu starten; in `Misc > Plug-ins > View info…` muss API13 erscheinen. Anschließend unter Add algorithm laden und hinzufügen. Die eigene Displayansicht zeigt 0.1.1.

Die vollständige Analyse, Prüfnachweise und Installationsschritte stehen in `Documentation/API_Korrektur_DE.md`. Sie berichtigt insbesondere die falsche API14-Kompatibilitätsangabe aus den früheren PDFs; diese werden hier nicht als aktuelle Dokumentation erneut beigelegt.

## Inhalt

Vollständiger Source, unveränderter offizieller API13-Header, ARM-.o, Build-Anleitung, Makefile, Compiler-Downloadhelfer, ABI-Sicherungen, Objektprüfskript, Hosttests und neue Testprotokolle.

Build: `sh Build/build_macos_arm64.sh` oder `make -C Build CROSS=/path/arm-none-eabi-`.

Tests: `sh Tests/run.sh`.

Objekt prüfen: `python3 Build/audit_object.py /path/arm-none-eabi-`.

Paket prüfen: `shasum -a 256 -c SHA256SUMS.txt` im entpackten Projektordner.

## Grenzen

Cross-Build, ABI-Prüfung, Sanitizer-Tests und simulierter 20-Minuten-Audiolauf bestanden. Die neue Datei wurde noch nicht auf dem Gerät ausgeführt; erneuter Lade- und Audiotest steht aus. Loop-Audio bleibt flüchtig im RAM. Keine Veröffentlichung, keine Nachricht an Oz, kein Firmwareupdate.
