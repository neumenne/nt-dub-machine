# Build-Anleitung

Diese Ausgabe wurde mit Arm GNU Toolchain 14.3.Rel1 (GCC 14.3.1), macOS arm64, gebaut. Ein ARM-ELF-Objekt liegt bereits unter Plugin/NT_Dub_Machine.o.

## Apple-Silicon-Mac

Im entpackten Projektordner:

```sh
sh Build/build_macos_arm64.sh
```

Voraussetzungen: curl, tar, shasum und make (z. B. aus Apple Command Line Tools). Der Helfer lädt den Compiler (~131 MiB komprimiert) ausschließlich nach Build/.toolchain, prüft den aufgezeichneten SHA-256 und baut das Plug-in. Der Compiler wird weder systemweit installiert noch dem ZIP beigelegt. Die Prüfsumme dokumentiert genau den benutzten Download; sie ist keine separate kryptografische Signatur des Herstellers.

Compiler-Quelle:
https://developer.arm.com/-/media/Files/downloads/gnu/14.3.rel1/binrel/arm-gnu-toolchain-14.3.rel1-darwin-arm64-arm-none-eabi.tar.xz

SHA-256:
`30f4d08b219190a37cded6aa796f4549504902c53cfc3c7e044a8490b6eba1f7`

## Andere Systeme / vorhandener Compiler

Eine passende offizielle Arm-GNU-Toolchain installieren bzw. entpacken. Nicht den normalen macOS/Linux-C++-Compiler zum Erstellen der Plug-in-Datei verwenden.

```sh
make -C Build CROSS=/absoluter/pfad/bin/arm-none-eabi- all
make -C Build CROSS=/absoluter/pfad/bin/arm-none-eabi- inspect
```

Wenn die Werkzeuge bereits im Suchpfad liegen: `make -C Build`. Das SDK ist in Vendor enthalten und muss nicht erneut geladen werden. Pin: Tag `v1.19.0`, Commit `6975a630cb5f86de6f8c709f5467f4666bbd4579`, API v14 (siehe Vendor/SDK_PIN.txt). Das Plug-in braucht damit Firmware 1.19.0 oder neuer. Für identische Ausgabe denselben Compiler und die beiliegenden Quellen verwenden. Andere Compilerstände sind nicht bitgleich zugesichert. Nach einer Änderung neu bauen; keine einzelne DSP-Quelldatei allein als Plug-in installieren.

## Tests auf dem Computer

```sh
sh Tests/run.sh
```

Benötigt clang++ mit AddressSanitizer und UndefinedBehaviorSanitizer. Setzt HOST_CXX, falls der Compiler anders heißt. Die Tests erzeugen ausschließlich Host-Programme unter Build/host. Diese dürfen nicht auf dem NT als Plug-in installiert werden. Die vollständige Suite enthält einen simulierten 20-Minuten-Audiolauf und kann auf langsameren Computern einige Zeit brauchen.

## API-Kompatibilität prüfen

Der offizielle API14-Header (Firmware 1.19.0) ist unverändert beigelegt. Source/ApiCompatibility.h prüft die SDK-Version, die verwendeten Enum-Werte und beim ARM-Build die Größen und Feldpositionen der verwendeten ABI-Strukturen. Ein versehentlicher Austausch gegen einen älteren (API13) oder neueren Header führt zu einem Compilerfehler, siehe Build/api_pin_negative_test.txt. Build/audit_object.py prüft zusätzlich die Prüfsumme des Headers. Tests/test.cpp prüft zusätzlich den Versionsselector und die Factory-Metadaten.

Prüfergebnisse: Build/. Die Vorgeschichte (Beta 0.1.1, API13 für Firmware 1.18.0) steht in Documentation/API_Korrektur_DE.md.
