# NT Dub Machine – Projektregeln für Claude Code

Dub-Techno-Effekt-Plugin (C++) für den Expert Sleepers **disting NT**.
Ziel: *Ein einfacher Chord rein, ein sich entwickelnder Dub-Chord raus.*
Inspiriert von Fragments-artigem Granular-Processing, aber eigenständig (keine fremden Namen, kein fremder Code).

Besitzer: Manfred Neumann (NEUMENNE). Er programmiert nicht selbst, testet aber am Gerät und hört.
**Mit ihm auf Deutsch sprechen, einfach und ohne Fachjargon. Code, Kommentare, Parameter- und Preset-Namen auf Englisch.**

## Aktueller Stand
- Beta 0.1.1 (aus ChatGPT übernommen) läuft auf dem NT: Firmware 1.19.0, 13 % CPU, Audio, Delay, Looper, Freeze, Reverse, Speed, Overdub und externe Clock wurden am Gerät getestet (25.11.2026).
- Noch ungetestet: CHAOS, REPEAT, Density, Complexity, Reset-CV, andere LOOP-Längen.
- Beta 0.2 in Arbeit laut `docs/PLAN_v0.2.md`. Schritt 1 (API 14, Startwert 16 Sekunden Loop-Speicher) ist auf dem NT installiert und von Manfred bestätigt (25.11.2026).
- Schritt 2 (Begrenzer, Filterarten, TONE, Saturation, Feedback bis 110 %) mit **„Halten über 100 % Feedback“** ist seit 25.11.2026 auf dem NT installiert (`Plugin/NT_Dub_Machine.o`, 18.716 Byte, sha256 `fb6b9472…`); Manfred hat „Dub Machine Test“ danach neu geladen. Das alte Preset lädt sauber. Gemessen mit seinem Preset: Slot 18 % CPU, Kerne 18 % / 21 %, DRAM 8.448.016 Byte, SRAM 3.920 Byte (die Fassung ohne „Halten“ hatte dieselben Werte).
- Kurztest am NT: mit 8 Sekunden Loop-Speicher bestanden (15 % CPU). Mit 16 und 32 Sekunden ließ sich neben dem geladenen Preset kein zweiter Slot anlegen (vermutlich Speicher); auf leerem Preset wiederholen. Manfreds Hörtest und Ablesung nach dem Neustart des NT (25.11.2026): Soft und BP halten bei 110 %, Slot 16,3 % CPU, gesamt 16,8 %. Die Werte davor in dieser Zeile stammen von der alten Fassung. Offen: Speicher, Kurztests und härtester Fall der neuen Fassung.
- Fassung **b4** (Versionsangabe „NT DUB MACHINE 0.2 b4“ im Display, sonst wie b3; `Build/b4/NT_Dub_Machine.o`, 18.716 Byte, sha256 `f85ccf51…`) **läuft seit 25.11.2026 auf dem NT** (von Manfred am Display abgelesen). Gemessen: Slot 16 bis 19 % CPU mit seinem Preset, härtester Fall am Test-Slot 17 % (Standardwerte 15 %), DRAM 8.448.016 Byte, SRAM 3.936 Byte, Kurztest mit 8 Sekunden bestanden. Aktueller Stand: `docs/STATUS.md`.
- Fassung **b5** („ohne Clock weiterlaufen“, Display „EXT LOST“ nach 2 Sekunden ohne Clock) ist am Mac gebaut, getestet und geprüft: `Build/b5/NT_Dub_Machine.o`, 18.892 Byte, sha256 `f248f490…`. **Läuft seit 25.11.2026 auf dem NT** (von Manfred am Display abgelesen). Manfreds Hörtest ist bestanden (Echo läuft ohne Clock weiter, „EXT LOST“). Die Messung von CPU und Speicher steht aus.
- Fassung **b6** (Schritt 3: Plate Reverb mit Wash; 41 Regler, neu SPACE, Reverb decay, Damping, Wash; `Source/PlateReverb.*`, Entwurf `docs/design/step3-reverb.md`; `Build/b6/NT_Dub_Machine.o`, 26.676 Byte, sha256 `2985289d…`) **läuft seit 25.11.2026 auf dem NT**. Manfreds Hörtest: Hall zu hell, auch bei Damping 100; SPACE 60 / Reverb decay 60 zu mächtig (gut: SPACE 35, Reverb decay 40, Feedback 55); **Wash sanft bleibt** (`PlateReverb::strongWash = false`); **Echos treten bei SPACE 100 zurück, bleibt** (`Engine::directDip = 0.6`). CPU mit Hall: Slot 22 %, gesamt 24 %.
- Fassung **b7** (Hall dunkler: 4-Pol-„Decke“ vor dem Hall, Damping 0/30/60/100 = 5 kHz / 2,6 kHz / 1,4 kHz / 600 Hz; Startwerte Reverb decay 40, Damping 30, SPACE 0; `Build/b7/NT_Dub_Machine.o`, 26.888 Byte, sha256 `04557f41…`) **läuft seit 25.11.2026 auf dem NT** (ohne Aus-/Einschalten; belegt durch die neuen Startwerte 40/30). Gemessen mit „Dub Machine Test“: Hall aus Slot 16 %, mit Hall (SPACE 35) Slot 22 %, gesamt 24 %. Fehlende Regler bekommen beim Laden alter Presets ihren Startwert. Manfreds Hörtest: Damping 30 noch zu hell, 60 passt, 100 passt als dunkelstes Ende, das helle Ende (0) bleibt.
- Fassung **b8** (wie b7, nur Startwert Damping 60; `Build/b8/NT_Dub_Machine.o`, 26.892 Byte, sha256 `46415132…`) **läuft seit 25.11.2026 auf dem NT** (belegt durch Damping 60 im neu geladenen Preset). Gemessen: Hall aus Slot 16 %, DRAM 8.537.184 Byte, SRAM 4.592 Byte. **Schritt 3 (Hall) ist abgeschlossen.**
- Fassung **b9** (Speicherplätze „User 1“ bis „User 4“ im NT-Preset, Regler `SOUND` und `Save to`; `Build/b9/NT_Dub_Machine.o`, 30.964 Byte) **läuft seit 26.11.2026 auf dem NT**. Ergebnis: lädt auf 1.19.0, aber „Save to“ speichert am Gerät sofort ohne Nachfrage. **Manfred will keine User-Presets im Plugin** (26.11.2026).
- Fassung **b10** (User-Plätze und „Save to“ wieder entfernt; 42 Regler; `SOUND` bleibt mit dem einzigen Wert „Init“ und ohne Wirkung als Platz für die eingebauten Presets aus Schritt 6; Ping pong geglättet; sonst b8) ist am Mac gebaut und getestet: `Build/b10/NT_Dub_Machine.o`, 27.216 Byte, sha256 `7e938e60…`. **Läuft seit 26.11.2026 auf dem NT** (Kurztest bestanden, „Dub Machine Test“ lädt sauber, Slot 16 %). Der Entwurf der User-Plätze liegt in `docs/design/step6a-user-slots.md` (Code: Commit 9c33c07).
- Fassung **b11** (Schritt 4 EVOLVE: 49 Regler, neu `EVOLVE` auf Performance und Seite „Evolve“; `Source/Evolve.*`, Entwurf `docs/design/step4-evolve.md`; nur Klang, nicht Looper; Startrate 8 Takte; dazu Denormal-Schutz der Bandfärbung) ist am Mac gebaut, getestet und geprüft: `Build/b11/NT_Dub_Machine.o`, 30.568 Byte, sha256 `ec6ee1be…`. **Läuft seit 26.11.2026 auf dem NT** (Kurztest bestanden, Slot 17 %, mit SPACE 35 Slot 23 %). Manfreds Hörtest bestanden (EVOLVE 50 sanft, 100 passend, Ziele gefallen, Halten hält, kein Hall bei SPACE 0); **Schritt 4 abgeschlossen**. Offen: CV auf EVOLVE legen.
- Fassung **b12** (Schritt 5: THROW, Ducker, CV-Eingänge Throw/Duck/Freeze; 55 Regler, Seite „Duck“; Entwurf `docs/design/step5-throw-duck.md`; dazu Überblendung, wenn Freeze eine Aufnahme beendet) ist am Mac gebaut, getestet und geprüft: `Build/b12/NT_Dub_Machine.o`, 32.660 Byte, sha256 `8becffa2…`. **Läuft seit 26.11.2026 auf dem NT** (Kurztest bestanden, Slot 19 % ohne Hall). Manfreds Test bestanden (THROW, Ducker, Freeze-Gate); **Schritt 5 abgeschlossen**. Vorliebe: Duck depth 100, Duck release 80 ms. Nächstes: Schritt 6 (eingebaute Presets).
- Fassung **b13** (wie b12, nur Startwerte Duck depth 100 und Duck release 80 ms) ist am Mac gebaut und getestet: `Build/b13/NT_Dub_Machine.o`, 32.668 Byte, sha256 `d9316963…`. **Läuft seit 26.11.2026 auf dem NT** (Kurztest bestanden, Slot 19 %).
- Fassung **b14** (Schritt 6: SOUND mit acht Klängen Fog, Deep Water, Tape Echo, Cloud, Shimmer, Stutter, Clean, Init; 30 Klangregler, Rückruf per `NT_setParameterFromAudio` mit 0,5 s Sperre nach dem Start und 150 ms Ruhezeit; Tonkopf-Wechsel `DubDelay::jumpTo` bei Echo-Längen-Wechsel im Klangwechsel; Klangname im Display; Entwurf `docs/design/step6-sounds.md`) ist am Mac gebaut, getestet und geprüft: `Build/b14/NT_Dub_Machine.o`, 35.000 Byte, sha256 `8803382c…`. **Läuft seit 27.11.2026 auf dem NT** (Kurztest bestanden, Slot 19 %, mit Fog 27 %). Hörtest bestanden (alle acht Klänge sauber und passend); Preset-Lade-Prüfung von Manfred ausgelassen.
- Fassung **b15** (Tonkopf-Wechsel auch beim Drehen von Delay division von Hand, `Engine::crossfadeAllDivisionChanges = true`; Start setzt die Echo-Länge direkt mit `DubDelay::placeAt`) ist am Mac gebaut, getestet und geprüft: `Build/b15/NT_Dub_Machine.o`, 35.100 Byte, sha256 `10102def…`. Noch nicht auf dem NT.
- Fassung **b16** (Schritt 7: eigene Bedienoberfläche `hasCustomUi`/`customUi`/`setupUi`, Vollbild-Display mit Echo-Balken, Hall-Nebel, EVOLVE-Linie, Wertebalken; kein Zip nach Clear; enthält b15; Entwurf `docs/design/step7-ui.md`) ist am Mac gebaut, getestet und geprüft: `Build/b16/NT_Dub_Machine.o`, 38.188 Byte, sha256 `371a09b9…`. Noch nicht auf dem NT (Manfred: alles später zusammen übertragen). Am Gerät prüfen: NT-Menü erreichbar, MIX-Schrittweite, EVOLVE langsam/schnell.
- Details und offene Punkte: `docs/CHANGELOG.md` und `docs/design/step1-2.md` („Step 2 as built“, „Hold above 100 %“).
- Test-Preset am NT: „Dub Machine Test“ (nie überschreiben). Vor jeder Installation am NT Manfred fragen.

## Projektaufbau
- `Source/` – DSP (namespace `dub`) und `main.cpp` (NT-Adapter: Parameter, Seiten, step, draw, customUi)
- `Vendor/distingnt/api.h` – offizieller API-Header (MIT, expertsleepersltd/distingNT_API). Nur durch eine offizielle Version ersetzen, nie von Hand ändern.
- `Build/` – Makefile, Build-Skript. Cross-Compiler auf dem Mac: `~/Documents/Codex/2026-10-12/referenced-chatgpt-conversation-this-is-an/work/arm-gnu-toolchain-14.3.rel1-darwin-arm64-arm-none-eabi/bin/arm-none-eabi-`
- `Tests/` – Host-Tests (clang++, ASan/UBSan, Soak-Test). Ergebnis-WAVs nach `Tests/out/` (nicht einchecken)
- `Plugin/NT_Dub_Machine.o` – gebautes Plugin
- `docs/` – Pläne, Presets, Handbuch

## Befehle
- Bauen: `make -C Build CROSS=<toolchain-pfad>/arm-none-eabi-`
- Objekt prüfen: `python3 Build/audit_object.py <toolchain-pfad>/arm-none-eabi-`
- Tests: `sh Tests/run.sh`

## Harte Regeln (Echtzeit und Gerät)
1. **Keine Speicherreservierung, keine Systemaufrufe, keine Locks in `step()`.** Speicher kommt nur aus `calculateRequirements` (SRAM/DRAM/DTC/ITC).
2. **API-Version:** Zielfirmware ist 1.19.0. Den passenden offiziellen Header (API 14) aus dem GitHub-Repo von Expert Sleepers holen (über Context7/GitHub prüfen), `ApiCompatibility.h` anpassen, Abwärtskompatibilität dokumentieren. Kein Raten.
3. **Budgets:** CPU ≤ 35 % bei 48 kHz und 24 Frames; DRAM ≤ 12 MB im Standard-Spec; SRAM-Struktur klein halten.
4. **Keine NaN, keine Denormals, keine Übersteuerung:** Feedback-Pfade mit Soft-Clipper/Limiter; Denormal-Schutz in Filtern und Hall.
5. **Klickfrei:** alle Parameter glätten; Preset-Wechsel über kurze Überblendung; Loop-Grenzen mit Crossfade.
6. **Kompatibilität der Presets:** GUID `NDb1` bleibt. Parameter nur **hinten anhängen** oder eine neue Version sauber per `serialise/deserialise` migrieren, damit alte Presets des Nutzers weiter laden.
7. **Namen nur ASCII** (Display). Parameter-Namen ≤ 16 Zeichen, Preset-Namen ≤ 12 Zeichen.
8. Build-Flags nicht ändern: `-std=c++11 -mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb -fno-rtti -fno-exceptions -Os -fPIC`.

## Arbeitsweise
- Größere Änderungen zuerst im **Plan-Modus** planen und von Manfred freigeben lassen.
- Jedes neue DSP-Modul: erst Host-Test (Agent `dsp-tester`), dann Review (Agent `realtime-reviewer`), dann Gerät (Agent `nt-device-tester`).
- Am Gerät **nie ein Preset speichern oder überschreiben** und keine Slots des Nutzers löschen. Nur temporär testen (`smoke_test_plugin`). Speichern nur, wenn Manfred es ausdrücklich sagt.
- Vor der Installation auf dem NT immer: Build, Objekt-Audit und Host-Tests grün.
- **Installation nur, wenn am NT ein leeres Preset („Init“) geladen ist** (Regel von Manfred, 25.11.2026; ersetzt „nach jeder Installation aus- und einschalten“). Ablauf, den Claude selbst erledigt: (1) `show_preset` prüfen. (2) Ist nicht „Init“ ohne Slots geladen: über das nt_helper-Fenster (Bildschirmsteuerung) im Datei-Browser „Init“ laden. **Nicht `new` verwenden:** der nt_helper-Befehl `new` schreibt sofort `/presets/<Name>.json` auf die Karte (Befund 27.11.2026), wirkt also wie Speichern. (3) Installieren (`install_plugin`), Kurztest (`smoke_test_plugin`). (4) „Dub Machine Test“ über den Datei-Browser neu laden. Während die Installation läuft, kein Preset laden. **Kein Aus-/Einschalten des NT mehr**, außer es läuft nachweislich noch die alte Fassung (Versionszeile im Display prüfen, `show_screen`). Manfreds Okay pro Fassung gilt weiter (Zeile „Vor jeder Installation am NT Manfred fragen“).
- **Hörtests direkt in Claude Code** (Regel von Manfred, 25.11.2026): Nach einer Installation führt Claude Manfred Schritt für Schritt durch den Hörtest, stellt die Regler selbst ein (`edit_parameter`), misst die CPU (`show_cpu`) und fragt ihn nur, was er hört. Ein Schritt nach dem anderen, genaue Reglerwerte nennen, keine Übergabetexte für den Chat. Am Ende die Regler zurückstellen; nichts speichern.
- **Slots:** Nur Slots entfernen, die Claude selbst angelegt hat (`add`/`remove` nur für eigene Test-Slots). Manfreds Presets nie speichern, umbenennen oder überschreiben; `save`, `rename_preset` und `edit_preset` sind in `.claude/settings.json` gesperrt.
- **Voraussetzung auf dem Mac:** Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen (sonst kann Claude das nt_helper-Fenster nicht bedienen).
- **Bei jeder Fassung, die auf den NT geht, die Nummer in `Source/Version.h` erhöhen** (`DUB_BUILD_LABEL`, erste Displayzeile) und am Gerät ablesen lassen, welche Fassung läuft.
- Nach jedem Meilenstein: committen (kleine Commits, englische Commit-Messages), `docs/CHANGELOG.md` auf Deutsch ergänzen.
- **`docs/STATUS.md` pflegen** (Regel von Manfred, 25.11.2026; Deutsch, einfach, höchstens 40 Zeilen) mit vier Teilen: (1) Stand jetzt in 1–3 Sätzen: woran gearbeitet wird und welche Fassung auf dem NT läuft (Version, Dateigröße, Uhrzeit der Installation); (2) Wartet auf Manfred: was er tun oder entscheiden soll (Hörtest, Freigabe, NT aus/ein usw.), mit genauen Reglerwerten; (3) Letzte Testergebnisse: Mac-Tests, Review, NT-Kurztest, CPU, Speicher; (4) Nächster Schritt laut Bauplan. **STATUS.md nach jedem Teilschritt aktualisieren, committen und pushen, und immer, bevor Manfred etwas gefragt wird.** So kann der Claude-Chat den Stand über GitHub lesen.
- Repo ist privat. Nichts veröffentlichen, keine Releases, keine E-Mails ohne Manfreds Auftrag.

## Verbindung zum NT
`.mcp.json` verbindet Claude Code mit dem nt_helper-MCP-Server (`http://127.0.0.1:3847/mcp`). nt_helper muss auf dem Mac laufen, der NT per USB verbunden sein und in nt_helper „Enable MCP Service“ aktiv sein. Falls die Verbindung fehlt: Port prüfen mit `lsof -nP -iTCP -sTCP:LISTEN | grep -i nt_helper`.

**Wenn der NT nicht antwortet** („Upstream session is not connected“, Zeitüberschreitungen; Regel von Manfred, 25.11.2026): selbst reparieren über das nt_helper-Fenster (Bildschirmsteuerung): Menü ⋮ → Switch → MIDI-Liste aktualisieren → Connect, danach den MCP-Server in Claude neu laden. Erst wenn das zweimal scheitert, Manfred bitten, das USB-Kabel neu einzustecken. **nt_helper nie beenden.**

Wird nt_helper neu gestartet, bleibt die Verbindung der laufenden Claude-Sitzung tot („Upstream session is not connected“), auch nach „Reconnect“. Der Dienst selbst antwortet dann trotzdem: Man kann ihn direkt ansprechen (JSON-RPC per HTTP an dieselbe Adresse: `initialize`, dann `tools/call` mit der `mcp-session-id` aus der Antwort). Dieselben Regeln gelten (Manfred fragen, nichts speichern, eine Abfrage nach der anderen).
