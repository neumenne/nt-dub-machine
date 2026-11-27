# Bauplan NT Dub Machine – Beta 0.2

**Ziel:** Ein einfacher Chord rein, ein sich entwickelnder Dub-Chord raus. Sofort spielbar, ohne Handbuch.
Beta 0.2 = Hall, Feedback-Filter mit Sättigung, EVOLVE, eingebaute Presets, eigene Bedienoberfläche, THROW, Ducking.
Beta 0.3 (später) = Grain-Teil (Classic/Texture/Rhythmic-artig), Presets Shimmer/Cloud/Stutter voll ausgebaut.

Sprache: Bedienung, Parameter, Presets, Code = **Englisch** (ASCII, internationaler Markt). Dokumente für Manfred = Deutsch.

---

## 1. Signalweg

```
IN L/R ─┬──────────────────────────────────────────────── DRY ──┐
        │                                                       │
        ├─(THROW: voller Send, solange gehalten)                 │
        ▼                                                       ▼
   [Send] → [Tape Looper] → [Dub Delay] ──→ [Plate Reverb] ──→ [MIX] → [Ducker] → [Limiter] → OUT L/R
                  ▲          │  ▲  │             │
                  │          │  │  └─ Feedback: Filter (LP/BP/HP) + Tape-Sättigung + Drift (Wow/Flutter)
                  │          │  └──── WASH: Teil des Halls zurück ins Delay
                  │          │
             EVOLVE (langsame, taktgebundene Modulation von TONE, Filter-Resonanz, Drift, Feedback, Hall-Größe, Stereo)
```

- **Ducker:** CV-Eingang (Kick). Senkt nur das Nasssignal kurz ab (Attack 2 ms, Release 80–300 ms).
- **Limiter:** weicher Ausgangsbegrenzer, verhindert Übersteuerung bei FEEDBACK über 100 %.

## 2. Bedienung auf einen Blick (eigene Oberfläche, `customUi` + `draw`)

| Bedienelement am NT | Funktion |
|---|---|
| Encoder L drehen | **SOUND** – Preset wählen (mit kurzer Überblendung) |
| Encoder R drehen | **MIX** |
| Poti L | **TONE** (dunkel ←→ hell, bewegt Lowpass und Highpass gemeinsam) |
| Poti C | **FEEDBACK** (bis 110 %, darüber „kippt“ es kontrolliert) |
| Poti R | **SPACE** (Hallanteil und -größe) |
| Poti-Druck C | **EVOLVE** umschalten: aus / langsam / schnell (Feintuning im Menü) |
| Taste 1 (halten) | **THROW** |
| Taste 2 | **FREEZE** an/aus |
| Encoder-Druck L | Preset neu laden (zurück zu den Preset-Werten) |

Soft-Takeover der Potis über `setupUi`. Alle übrigen Parameter bleiben im normalen Parameter-Menü.

### Display (256 × 64, 16 Graustufen)

```
┌────────────────────────────────────────────────────────────┐
│ FOG                         120 BPM EXT        [FREEZE]    │  Zeile 1: Preset, Tempo, Status
│   ▁▂▅▇▅▃▂▁ ▁▂▃▂▁  ▁▁▂▁   ░▒▓▒░░▒▓▓▒░░                      │  Echos als abklingende Balken,
│                                       Hall als Nebel       │  Helligkeit = Lautstärke
│ ~~~~~~~ EVOLVE-Welle ~~~~~~~                               │  langsame Linie = EVOLVE
│ TONE ████░░  FDBK ██████░  SPACE ███░░░  MIX ████░         │  Zeile 4: die 4 Hauptwerte
└────────────────────────────────────────────────────────────┘
```

Echos laufen sichtbar von links nach rechts und werden dunkler. Bei THROW blitzt der erste Balken hell auf. Bei FREEZE friert die Animation ein.

## 3. Parameter

**Neue Parameter werden hinten angehängt** (Preset-Kompatibilität mit 0.1.1, GUID `NDb1` bleibt).

Seite **Play** (Performance-Seite):
SOUND · TONE · FEEDBACK · SPACE · MIX · EVOLVE · THROW · FREEZE

Seite **Delay:** Delay division · Ping pong · Stereo width · DRIFT · Saturation · Filter type (LP/BP/HP) · Resonance · DUB DELAY

Seite **Reverb:** Size · Decay · Damping · Pre-delay · Wash (Hall → Delay) · Reverb mod

Seite **Evolve:** Evolve rate (4–64 Takte) · Evolve depth · Targets (Tone / Space / Drift / Feedback / Width, je an/aus)

Seite **Looper:** wie bisher (Record arm, Freeze, Reverse, Overdub, Speed, Clear, LOOP)

Seite **Rhythm:** wie bisher (REPEAT, CHAOS, Density, Complexity, Seed)

Seite **Transport:** wie bisher (BPM, Clock source, Clock PPQN, Run, Reset)

Seite **Routing:** Input L/R, Output L/R, Output mode, Clock, Reset CV, **Duck CV**, **Throw gate CV**, **Evolve CV**, **Freeze gate CV**

## 4. Eingebaute Presets (Startwerte, werden beim Hören angepasst)

| SOUND | Delay | Fdbk | Tone | Filter | Sat | Drift | Space | Size/Decay | Wash | Evolve | Mix | Charakter |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Fog** | 1/8 dotted | 72 | −35 | LP | 30 | 30 | 60 | groß/lang | 25 | langsam, 32 Takte | 45 | dunkel, endlos, Hauptsound |
| **Deep Water** | 1/4 dotted | 65 | −10 | BP, Res 45 | 25 | 15 | 35 | mittel | 15 | 16 Takte, Ziel Tone | 40 | wanderndes Bandpass-Echo |
| **Tape Echo** | 1/8 dotted | 60 | −20 | LP | 55 | 45 | 20 | klein | 5 | aus | 40 | warm, leiernd, gesättigt |
| **Cloud** | 1/2 | 85 | −25 | LP | 20 | 20 | 90 | riesig | 50 | langsam, 64 Takte | 60 | Fläche, Drone, für Freeze |
| **Shimmer** | 1/4 | 70 | +25 | HP | 10 | 10 | 75 | groß | 35 | 32 Takte | 50 | hell, schwebend (Oktav-Grains ab 0.3) |
| **Stutter** | 1/16 | 40 | 0 | BP | 20 | 5 | 15 | klein | 0 | 8 Takte, Ziel Rhythm | 45 | rhythmisch, Chaos/Repeat aktiv |
| **Clean** | 1/8 | 35 | +10 | LP | 0 | 5 | 15 | klein | 0 | aus | 30 | einfaches Delay für Percussion |
| **Init** | 1/8 dotted | 50 | 0 | LP | 15 | 10 | 30 | mittel | 10 | aus | 40 | neutraler Startpunkt |

Ein Preset setzt alle Werte. Danach ist alles frei veränderbar. Die NT-Presets des Nutzers speichern weiterhin den Gesamtzustand.

## 4a. Eigene Speicherplätze „User 1“ bis „User 4“ (Wunsch von Manfred, 25.11.2026)

**Gestrichen am 26.11.2026 (Entscheidung von Manfred): Das Plugin speichert keine eigenen Presets.** In b9 gebaut und am NT ausprobiert, in b10 wieder entfernt. Gründe: Mit Firmware 1.19.0 geht keine gemeinsame Datei auf der Karte, und am NT speichert „Save to“ sofort ohne Nachfrage. `SOUND` bleibt für die acht eingebauten Presets. Der Rest dieses Abschnitts ist nur noch Verlauf.

Gehört zu Schritt 6, wird aber vorgezogen (Fassung b9, Plan von Manfred am 25.11.2026 freigegeben; Entwurf: `docs/design/step6a-user-slots.md`).

**Ergebnis der Prüfung:** Mit Firmware 1.19.0 kann ein Plugin keine eigene Datei auf die SD-Karte schreiben. Die Plätze werden deshalb im NT-Preset mitgespeichert (jedes NT-Preset hat eigene Plätze; sie halten nur, wenn danach das NT-Preset gespeichert wird). Eine gemeinsame Datei ist erst mit einer späteren Firmware möglich und bleibt vorgesehen. Gespeichert wird über den Regler „Save to“ (mit Bestätigung); langes Drücken am Encoder kommt in Schritt 7.

Ursprünglicher Wunsch:

- **Vier eigene Plätze** zusätzlich zu den 8 eingebauten Presets: „User 1“ bis „User 4“.
- **Bedienung:** Mit dem SOUND-Regler erscheinen nach den eingebauten Presets die Plätze User 1 bis 4. Speichern über eine einfache Geste, zum Beispiel Encoder lange drücken = aktuellen Klang auf den gewählten User-Platz speichern. Kurze Bestätigung im Display („SAVED U2“). Kurzer Encoder-Druck bleibt „Preset neu laden“.
- **Gespeichert werden alle Klangregler**, nicht die Verkabelung (Ein-/Ausgänge, Clock-Eingang).
- **Wichtig:** Die User-Plätze sollen unabhängig vom NT-Preset gelten, also in jedem Preset, in dem die Dub Machine geladen ist, dieselben sein.
- **Vor dem Planen prüfen** (aktuelle API-Doku über Context7, kein Raten): Darf ein Plugin eine eigene Datei auf der SD-Karte schreiben? Falls nicht: als Notlösung im NT-Preset mitspeichern (`serialise`/`deserialise`) und Manfred den Unterschied erklären.
- **Ablauf:** erst planen (`dsp-architect`), Manfred den Plan auf Deutsch zeigen, dann bauen.

## 5. Budgets

| Block | CPU (Schätzung) | Speicher |
|---|---|---|
| Looper + Delay + Tape (Bestand) | 13 % | wie bisher, DRAM |
| Feedback-Filter + Sättigung | 2 % | – |
| Plate Reverb (Stereo) | 6–10 % | ca. 200 KB (DTC/SRAM wenn möglich) |
| EVOLVE, Ducker, Limiter | 1 % | – |
| Display/UI | außerhalb Audio | – |
| **Summe Ziel** | **≤ 30 %** (Grenze 35 %) | DRAM ≤ 12 MB im Standard |

## 6. Reihenfolge der Umsetzung

1. **API-Update:** offiziellen Header für Firmware 1.19.0 (API 14) übernehmen, bauen, auf dem NT smoke-testen. Kein Funktionsumbau.
2. **Feedback-Filter + Sättigung** im Delay (LP/BP/HP, Resonanz), Limiter am Ausgang.
3. **Plate Reverb** inkl. Wash-Rückführung.
4. **EVOLVE**-Modulator (taktgebunden, sanfte Zufallskurven). Gebaut als b11 (26.11.2026): nur Klang, kein eigener CV-Eingang (CV-Zuweisung des NT), EVOLVE-Regler ist zugleich die Tiefe.
5. **THROW**, **Ducker**, neue CV-Eingänge. Gebaut als b12 (26.11.2026): THROW nur lauter ins Echo; Ducker drückt nur Echos und Hall (vor MIX); Eingänge Throw/Duck/Freeze CV, kein Evolve-CV.
6. **Preset-System** (SOUND, Überblendung, Encoder-Druck = neu laden). Keine eigenen Speicherplätze (gestrichen, siehe Abschnitt 4a). Beim Preset-Wechsel muss ein Sprung der Delay-Länge sauber überblendet werden („Zip“). Gebaut als b14 (27.11.2026); Encoder-Druck kommt mit Schritt 7.
7. **Eigene Oberfläche** (`hasCustomUi`, `customUi`, `setupUi`, `draw`). Gebaut als b16 (27.11.2026), Entwurf `docs/design/step7-ui.md`; Encoder-Druck links lädt den Klang neu. Noch nicht am Gerät.
8. Feintuning der Presets am Gerät mit Manfred → **Beta 0.2**.
9. **Beta 0.3, Grains:** gebaut als b17/b18 (27.11.2026), Entwurf `docs/design/step9-grains.md`. Noch nicht am Gerät.

Nach **jedem** Schritt: `dsp-tester` → `realtime-reviewer` → Build + Audit → `nt-device-tester` → Manfred hört → Commit.

## 7. Offene Fragen an Manfred
- Name des Plugins bleibt „NT Dub Machine“?
- Soll EVOLVE auch den Looper beeinflussen (z. B. gelegentlich Reverse/Speed), oder nur Klangfarbe?
- Welche Taste soll THROW sein, falls Taste 1 im Live-Setup ungünstig liegt?
