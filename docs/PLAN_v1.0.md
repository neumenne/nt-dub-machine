# Bauplan NT Dub Machine – bis 1.0 und danach

Stand 27.11.2026. Dokument für Manfred, Deutsch.

## Offen bis 1.0 (daran wird jetzt gearbeitet)

1. ~~CPU von Shimmer unter 35 %~~ **erledigt** (b21: Shimmer Slot 32 %, gesamt 34,5 %).
2. ~~Prüfungen am Gerät: Stutter mit Loop, CV auf EVOLVE~~ **erledigt** (27.11.2026, beides gut).
3. ~~Lizenz~~ **entschieden: MIT** (Manfred, 27.11.2026).
4. ~~Fassung 1.0~~ **gebaut** (27.11.2026): wie b21, Display zeigt „1.0“; `Build/v1.0/NT_Dub_Machine.o`.
5. ~~Wo anbieten~~ **entschieden: NT Gallery** (Manfred, 27.11.2026). Offen: Mail an Os als Höflichkeit (Entwurf auf Wunsch, Manfred schickt selbst).

## Nach 1.0

**Gestartet am 28.11.2026 („Release vorbereiten“).** Stand: README, LICENSE, Screenshots, Browser-Demo fertig; Tag v1.0.0 und Release (privates Repo) angelegt. Offen: Repo öffentlich schalten und GitHub Pages (beides Manfred).

### A. Release (NT Gallery)

- `README.md` auf Englisch mit diesen Teilen:
  - Overview
  - Installation (NT Gallery, nt_helper, oder manuell nach `/programs/plug-ins/`)
  - Inputs & Outputs
  - Parameter-Tabelle mit Bereich und Default
  - Presets
  - Controls
  - CV-Eingänge
  - Lizenz
- `LICENSE` (MIT) plus Hinweis auf die Expert-Sleepers-API-Lizenz.
- Screenshots der eigenen Oberfläche in `docs/screens/`:
  - je Werks-Preset, dazu FREEZE und THROW aktiv;
  - jeweils im Original 256×64 und 8-fach vergrößert mit Nearest-Neighbor (2048×512);
  - nur den Bildschirm auslesen, keine Presets speichern.
- Finale `.o` bauen, Tag `v1.0.0`, Release mit der `.o` als Asset.
- **Repo NICHT öffentlich schalten.** Das macht Manfred selbst.

### B. Browser-Demo „NT Dub Machine Lab“

- Ordner `web/`: den bestehenden DSP-Kern mit Emscripten nach WebAssembly kompilieren und in einem AudioWorklet laufen lassen. Es ist derselbe Code, keine Kopie.
- Eine HTML-Seite im dunklen Stil mit:
  - eingebautem Demo-Akkord (selbst erzeugt);
  - Datei-Upload;
  - Play/Loop;
  - Presets wie im Plugin;
  - Reglern EVOLVE, TONE, FEEDBACK, SPACE und MIX;
  - Tasten FREEZE und THROW;
  - Pixel-Display im 256×64-Look;
  - WAV-Export;
  - Download-Link zum Plugin.
- Veröffentlichung über GitHub Pages, erst zusammen mit dem Release.
