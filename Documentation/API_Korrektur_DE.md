# NT Dub Machine Beta 0.1.1 — Korrektur für Firmware 1.18.0

> Hinweis vom 25.11.2026: Dieses Dokument ist ein historischer Bericht zu Beta 0.1.1. Ab Beta 0.2 wird bewusst gegen API 14 gebaut (Firmware 1.19.0 oder neuer), siehe `docs/design/step1-2.md` und `Vendor/SDK_PIN.txt`.

Stand: 12.10.2026. Die installierte Firmware 1.18.0 wurde vom Nutzer bestätigt.

## Ursache

Die ausgelieferte Beta 0.1 wurde gegen den damaligen neuesten SDK-Hauptzweig gebaut, Commit `6975a630cb5f86de6f8c709f5467f4666bbd4579`. Dessen Header definiert `kNT_apiVersionCurrent = kNT_apiVersion14`. `pluginEntry(kNT_selector_version, ...)` gab deshalb tatsächlich 14 zurück. Die Disassemblierung der ausgelieferten ARM-Datei zeigt `moveq r0, #14`.

Das war ein Fehler in meiner Auswahl des SDK-Stands und meiner Kompatibilitätsangabe. Der neueste SDK-Hauptzweig ist nicht automatisch mit der neuesten veröffentlichten Firmware kompatibel. Die ursprünglichen PDFs und das ursprüngliche README mit der Zuordnung „Firmware 1.18.0 / API14“ sind in diesem Punkt falsch; dieser Bericht ersetzt diese Angabe.

Die offiziellen Quellen zeigen:

- Firmware 1.15.0 führte API13 ein. Firmware 1.18.0 erschien am 04.09.2026.
- Der offizielle SDK-Stand `f440d20c2a96a9ca43892c7418a1d8185ad47eb5` vom 03.08.2026 verwendet API13 und liegt vor dem Firmware-Release 1.18.0.
- API14 wurde erst im Commit `f8b7d69b629f5bf40ee14979bcda7e50a31111e7` vom 29.09.2026 hinzugefügt. Sie ergänzt `kNT_unitString` und den Factory-Callback `stringParameterBuffer`.
- Die Ablehnung „Incompatible API version“ passt genau zu der zu hohen Versionsanforderung. Ein Hinweis im neuen Header auf Rückwärtskompatibilität bedeutet nicht, dass eine bereits veröffentlichte ältere Firmware zukünftige API-Versionskennungen akzeptiert.

## Korrektur der tatsächlichen Schnittstelle

Es wurde keine Versionszahl in einer bestehenden Binärdatei gepatcht. Beta 0.1.1 wurde vollständig neu mit dem unveränderten offiziellen API13-Header gebaut. Der neue Header wurde byteweise mit dem genannten Git-Stand verglichen. Seine SHA-256 lautet `2fb0a626ee495cd69d7c2c68aa3ec1206ca7f853e7967aad8f709fc4613e4206`.

`pluginEntry` gibt weiterhin `kNT_apiVersionCurrent` aus dem tatsächlich verwendeten Header zurück. Zusätzlich erzwingt `Source/ApiCompatibility.h`, dass dieser Header API13 ist. Ein versehentlicher Austausch gegen den alten API14-Header wurde als Negativtest durchgeführt und führt jetzt nachweislich zum Compilerfehler.

Die vollständige Factory wird im API13-Datenlayout erzeugt: auf ARM 92 Bytes statt der 96 Bytes des API14-Layouts. Geprüft werden Größen und Feldpositionen der Factory, Parameter, Parameterseiten, Globals, Algorithmuszeiger, Specifications und Speicheranforderungen. Insbesondere liegen `calculateRequirements`, `construct`, `step` und `draw` an den API13-Positionen 28, 32, 40 und 44 Bytes.

Keine neue String-Unit, kein `stringParameterBuffer`, kein `NT_requestSetupUi` und keine andere nachträglich ergänzte Schnittstelle werden verwendet. Die 64 Busse und die Parameterseitengruppen sind bereits im API13-Header enthalten. Die einzige globale Host-Eigenschaft, die der Adapter verwendet, ist `NT_globals.sampleRate`.

Die später eingeführte `_NT_DRAM_SECTION`-Markierung wurde ebenfalls entfernt. `pluginEntry` liegt jetzt in der gewöhnlichen `.text`-Sektion wie im offiziellen API13-Gain-Beispiel. Das ist eine Angleichung an den passenden SDK-Stand; es wird nicht behauptet, dass diese Markierung die gemeldete Versionsablehnung verursacht hat.

## Metadaten und Zielarchitektur

| Prüfung | Ergebnis |
|---|---|
| Firmwareziel | vom Nutzer bestätigte 1.18.0 |
| Angeforderte API | 13; im erzeugten ARM-Code bestätigt |
| Factory-Anzahl | 1 |
| Name | NT Dub Machine |
| GUID | NDb1 / 0x3162444e, unverändert |
| Parametersatz / Reihenfolge | unverändert, 33 Parameter |
| Specification | Loop seconds, 8-32, Standard 32 |
| Factory-Layout | API13, 92 Bytes auf ARM |
| Einstiegspunkt | globales C-Symbol pluginEntry, Thumb-Funktion in .text |
| Format | ELF32, little endian, ARM EABI5, relocatable |
| Prozessor / FPU | Cortex-M7, Thumb-2, FPv5-D16, hard-float |
| Compiler | Arm GNU Toolchain 14.3.Rel1 / GCC 14.3.1 |

Die Compiler-Version 14.3 ist unabhängig von der Plug-in-API-Version 13. Die ursprünglichen Architekturflags waren richtig und bleiben erhalten:

```
-std=c++11 -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb
-fno-rtti -fno-exceptions -Os -fPIC
```

Diese entsprechen dem offiziellen SDK-Beispiel. Die verbleibenden externen Symbole sind `NT_drawText`, `NT_globals`, `NT_intToString`, `expf`, `memset` sowie die PIC-GOT-Referenz. Die NT-Funktionen und ihre Signaturen sind im API13-Header vorhanden; die C-Laufzeitfunktionen entsprechen der bisherigen SDK-Nutzung. Keine neuere NT-Funktion, kein Heap-Allocator und keine Exception-Runtime werden importiert.

## Durchgeführte Prüfung

- Echter erneuter ARM-Cross-Build ohne Compilerfehler oder Warnungen.
- ARM-Datenlayout durch Compiler-Assertions geprüft.
- Generierten Versionsselector, Factory-Größe, GUID, Architektur, Sektionen und Importliste direkt an der neuen .o-Datei geprüft.
- Hosttests prüfen jetzt zusätzlich die bisher fehlende Versionskennung, Factory-Identität, Specification und Callback-Zeiger.
- Erneuter kompletter AddressSanitizer-/UndefinedBehaviorSanitizer-Lauf: 13.736.811 Assertions bestanden.
- Erneute optimierte Gesamtsuite einschließlich 20 simulierter Audiominuten: 52.136.844 Assertions bestanden.
- DSP-Quelldateien byteweise unverändert gegenüber Beta 0.1; geändert wurden SDK-Anbindung, Buildschutz, Versionsanzeige und Tests.

Die Rohprotokolle stehen unter Build/ und Tests/. Die Zahlen zählen auch wiederholte numerische Prüfungen, nicht so viele unabhängige Funktionen. SDK-/ABI-Kompatibilität ist anhand der offiziellen Schnittstelle und des erzeugten Codes geprüft; der vollständige Firmwareloader wurde nicht emuliert. Die neue Datei wurde noch nicht auf einem disting NT ausgeführt. Laden, Klang, CPU-Last und Bedienung benötigen daher erneut den Gerätetest.

## Neue Datei und Installation

Datei: `Plugin/NT_Dub_Machine.o` — 14.648 Bytes.

SHA-256:

```
dfab7056e6d374bdf4b564961a882ddc147343da76e22bc8aad3612159d2bf53
```

1. Modul ausschalten und die bisherige `NT_Dub_Machine.o` auf der MicroSD unter `/programs/plug-ins/` durch diese Datei ersetzen.
2. Keine zweite alte oder umbenannte Kopie im Plug-in-Ordner oder dessen Unterordnern lassen: beide Versionen haben absichtlich dieselbe Algorithmus-GUID.
3. Karte sicher auswerfen, einsetzen und den NT vollständig neu starten. Damit wird der Plug-in-Scan erneut ausgeführt und ein bereits geladener alter Stand verworfen.
4. Unter `Misc > Plug-ins > View info…` den Scanstatus kontrollieren. Die API-Anzeige muss jetzt **13** sein.
5. Unter `Add algorithm` den Eintrag `NT Dub Machine` laden (`Load`) und hinzufügen (`Add`). In der eigenen Statusansicht erscheint `NT DUB MACHINE 0.1.1`.
6. Für den ersten Audiotest ein leeres Preset mit 48 kHz /24 Frames, Input 1/2, Output 1/2 und Output mode Replace verwenden. Zunächst REPEAT, DRIFT und DUB DELAY auf 0, MIX auf 100. Eine Aufnahme starten und nach deren Ende den Eingang stoppen.

Bleibt die gleiche Fehlermeldung bestehen, zuerst die tatsächlich kopierte Datei per Prüfsumme und mögliche alte Duplikate kontrollieren. Scan-Anzeige und genauen Fehlertext dokumentieren. Es wurde kein Firmwareupdate vorgenommen und nichts veröffentlicht oder versendet.

## Offizielle Quellen

- [Firmware-Historie: 1.15/API13 und 1.18.0](https://expert-sleepers.co.uk/distingNTfirmwareupdates.html)
- [Firmware-Release 1.18.0](https://github.com/expertsleepersltd/distingNT/releases/tag/v1.18.0)
- [Verwendeter offizieller API13-Header](https://github.com/expertsleepersltd/distingNT_API/blob/f440d20c2a96a9ca43892c7418a1d8185ad47eb5/include/distingnt/api.h)
- [Offizielles Gain-Beispiel dieses Stands](https://github.com/expertsleepersltd/distingNT_API/blob/f440d20c2a96a9ca43892c7418a1d8185ad47eb5/examples/gain.cpp)
- [Offizielles Makefile dieses Stands](https://github.com/expertsleepersltd/distingNT_API/blob/f440d20c2a96a9ca43892c7418a1d8185ad47eb5/examples/Makefile)
- [Spätere Einführung von API14](https://github.com/expertsleepersltd/distingNT_API/commit/f8b7d69b629f5bf40ee14979bcda7e50a31111e7)
- [Handbuch 1.18, Plug-in-Installation S. 69-70](https://expert-sleepers.co.uk/downloads/manuals/disting_NT_user_manual_1.18.pdf)
