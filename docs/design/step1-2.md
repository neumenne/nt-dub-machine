# NT Dub Machine – Plan für Schritt 1 und 2 (Beta 0.2)

- **Datum:** 25.11.2026
- **Bezug:** `docs/PLAN_v0.2.md`, Abschnitt 6, Schritt 1 (API-Update auf Firmware 1.19.0) und Schritt 2 (Feedback-Filter mit Sättigung im Delay, Limiter am Ausgang)
- **Erstellt von:** Agent `dsp-architect` (nur gelesen und in einem Wegwerf-Ordner ausprobiert, nichts im Projekt geändert)
- **Status:** **Von Manfred am 25.11.2026 freigegeben.** Die Fragen 1 bis 4 sind beantwortet (siehe „Entscheidungen von Manfred“). Die Hörfragen (siehe „Noch offen“) werden nach dem Bau von Schritt 2 geklärt.

- **Umsetzung:** Schritt 1 ist am Gerät bestätigt. Schritt 2 ist am 25.11.2026 umgesetzt und auf dem Mac getestet, noch nicht am NT. Was dabei vom Plan abweicht, steht am Ende unter „Step 2 as built“ und auf Deutsch in `docs/CHANGELOG.md`.

Teil A ist die Erklärung für Manfred auf Deutsch. Teil B ist der vollständige technische Entwurf auf Englisch für die Umsetzung.

---

# Teil A – Erklärung für Manfred

## Schritt 1: Anpassung an Firmware 1.19

- **Was passiert:** Das Plugin benutzt noch die Schnittstellen-Datei von Expert Sleepers für Firmware 1.18. Sie wird gegen die offizielle Datei für 1.19.0 getauscht, und unsere Sicherheitsprüfungen werden daran angepasst.
- **Was du hörst:** Nichts Neues. Ein Probebau zeigte, dass sich im fertigen Plugin nur eine einzige Zahl ändert (13 wird 14).
- **Folge:** Das Plugin lädt danach nur noch ab Firmware 1.19.0. Für ältere Firmware bleibt die jetzige Version 0.1.1 im Projekt erhalten.
- **Nutzen:** Wir brauchen das für die spätere eigene Bedienoberfläche.
- **Prüfung:** Bauen, Objekt prüfen, Tests auf dem Mac, dann Kurztest am NT. Dort lädt Manfred sein Preset und hört, ohne zu speichern.

## Schritt 2: Filter, Sättigung, Begrenzer

Es kommen vier neue Regler dazu, alle hinten angehängt:

| Regler | Wirkung |
|---|---|
| **TONE** | Macht die Echos dunkler oder heller. |
| **Filter type** | Soft / LP / BP / HP. "Soft" ist das jetzige sanfte Filter. |
| **Resonance** | Lässt die Echos an der Filterkante "singen". |
| **Saturation** | Macht jede Wiederholung wärmer und dichter, wie Band. |

- **Feedback bis 110 %:** Bis 100 % klingt das Echo immer aus. Darüber hört es nicht mehr auf und wird zu einer dichten, warmen Fläche in fester Lautstärke. Es kann sich nicht hochschaukeln, weil jede Wiederholung durch die Sättigung muss.
- **Begrenzer am Ausgang:** Er hält alles bei ±5 Volt. Bei normalem Pegel greift er nie ein und verändert nichts.
- **Alte Presets:** Alle neuen Regler stehen auf "wie bisher". Im Probeaufbau war der Klang dann exakt gleich wie 0.1.1.
- **Rechenlast:** geschätzt 15,5 bis 16 % statt 13 %, die Grenze ist 35 %.

## Reihenfolge

1. Mess-Vergleich mit 0.1.1 bauen, damit jede Abweichung auffällt.
2. Begrenzer einbauen.
3. Die vier Regler anlegen, noch ohne Wirkung, und am NT prüfen, ob das alte Preset lädt.
4. Filter und TONE, danach Sättigung, danach Feedback bis 110 %.
5. Nach jedem Teil Test auf dem Mac und unabhängige Prüfung, am Ende NT und Manfreds Ohr.

## Noch nicht sicher

- **Alte Presets am NT:** Ob der NT ein altes Preset sauber lädt, wenn das Plugin mehr Regler hat, steht nirgends offiziell. Deshalb der frühe Test in Punkt 3.
- **Rechenlast:** Die Zahlen sind Schätzungen, gemessen wird am Gerät.
- **Speicher:** Das Plugin braucht in der Standard-Einstellung schon heute etwa 14,6 MB, die Projektregel sagt 12 MB. Entschieden am 25.11.2026: siehe Entscheidung 5 unten.

## Entscheidungen von Manfred (25.11.2026)

1. **Firmware:** Ja. Das Plugin läuft ab 0.2 nur noch ab Firmware 1.19.0.
2. **Filter:** Ja. "Soft" bleibt als vierte Wahl und ist der Startwert.
3. **Feedback:** Nein, Feedback ist nicht per CV oder MIDI zugeordnet. Der Bereich darf also auf 110 % erweitert werden.
4. **Begrenzer:** Ja, so lassen. Er fängt auch ein sehr lautes Originalsignal bei ±5 Volt ab.
5. **Speicher:** Neue Instanzen starten mit 16 Sekunden Loop-Speicher statt 32. 32 Sekunden bleiben wählbar. Das sind bei 48 kHz etwa 8,4 MB statt 14,6 MB und liegt damit unter der 12-MB-Regel. Das wird als eigene kleine Änderung nach Schritt 1 umgesetzt, damit Schritt 1 nachweisbar nur die Schnittstelle ändert.

## Noch offen (beim Hören nach dem Bau von Schritt 2)

- Ist die maximale Sättigung stark genug?
- Stimmt die Lautstärke bei Feedback 110?
- Soll bei LP/BP/HP schon das erste Echo gefiltert sein?

---

# Teil B – Technical design (English)

Design for `docs/PLAN_v0.2.md` section 6, steps 1 and 2. Design only: nothing in the repo was changed while producing it, and no device or nt_helper calls were made. All experiments ran in a temporary scratch folder outside the repo.

Markers: **[V]** verified by reading code, official sources or a scratch build/measurement. **[E]** estimate. **[A]** assumption, not verifiable here.

File and line references refer to the repo at commit `a646c29` (Beta 0.1.1 import).

---

## STEP 1 – API update to firmware 1.19.0

### 1.1 What the official sources say [V]

Sources were read through anonymous raw GitHub / GitHub REST calls with a generic user agent and no project data.

| Fact | Source |
|---|---|
| Local `Vendor/distingnt/api.h` (sha256 `2fb0a626…`) is byte-identical to tag `v1.18.0` = commit `f440d20c…`, API 13 | `cmp` against the downloaded tag file |
| Tag `v1.19.0` = commit `6975a630cb5f86de6f8c709f5467f4666bbd4579` (2026-09-29). Its `api.h` declares `kNT_apiVersionCurrent = kNT_apiVersion14` | tag ref + file |
| That `api.h`: sha256 `ec609acff01f5b4f2afcc09ee4af1ee45807f19324c98e503f31b51c2d7da411`, 22,596 bytes, git blob `39451be38ff8980c8421c98096a2f9d6ba388063`; last changed in `f8b7d69` ("API v14") | download + `git hash-object` |
| API repo release `v1.19.0` (2026-10-16): "For firmware v1.19.0. Requires API version 14." Release `v1.18.0`: "Requires API version 13." | GitHub releases |
| Firmware history page, 1.19.0 (16/10/2026): "The C++ API is updated to v14." 1.19.0 is the newest firmware listed | expert-sleepers.co.uk firmware page |
| Header comment: `kNT_apiVersion14, // Add kNT_unitString and stringParameterBuffer(). Compatible with v4-13.` | header at tag |
| `main` is already API **16** (`f4110f8`, 2026-11-17; v15 added 2026-11-16). No released firmware supports it | commit list + `main` header |

Changes API 13 → 14, complete:
1. `kNT_apiVersion14` added, `kNT_apiVersionCurrent = 14`.
2. `_NT_factory` gets one trailing slot: `int (*stringParameterBuffer)(_NT_algorithm*, int p, char*& buff)`.
3. `_NT_parameterUnit`: `kNT_unitString` (= 18) inserted after `kNT_unitConfirm`. `kNT_unitAudioInput = 100` etc. are explicit, so every unit value this plugin uses is unchanged.
4. New constant `kNT_minimumStepsInWorkBuffer = 12`.
5. New macro `_NT_DRAM_SECTION` (section `.text.nt_dram`). Optional: only `examples/gain.cpp` uses it; the other examples checked at the tag (including the API-14 `stringParameterExample.cpp`) do not.
6. New function `NT_requestSetupUi(void)`.

No other struct, offset or enum changed.

**Local diff file matches.** Applying `Build/header_changes_13_to_14.diff` to the official v1.18.0 header gives a file byte-identical to the official v1.19.0 header. Its `index b01d999..39451be` line matches the two official blob hashes.

Sizes for 32-bit ARM EABI, computed with the project cross compiler against the official v1.19.0 header [V]:
- `sizeof(_NT_factory) = 96` (was 92); `stringParameterBuffer` at offset 92; `parameterString` still 88.
- Unchanged: `calculateRequirements` 28, `construct` 32, `parameterChanged` 36, `step` 40, `draw` 44, `tags` 56, `hasCustomUi` 60, `customUi` 64, `setupUi` 68, `serialise` 72, `deserialise` 76.
- Unchanged: `_NT_globals` 24, `_NT_algorithm` 16 (`v` at 12), `_NT_algorithmRequirements` 20, `_NT_algorithmMemoryPtrs` 16, `_NT_parameter` 16 (`enumStrings` at 12), `_NT_parameterPage` 12 (`params` at 8), `_NT_parameterPages` 8, `_NT_specification` 20, `_NT_uiData` 20, `kNT_lastBus` 64.

**Scratch trial build** (copy of `Source/`, edited copy of `ApiCompatibility.h`, official v1.19.0 header) [V]:
- Compiles with zero warnings under the unchanged flags.
- A rebuild of the untouched repo is bit-identical to the shipped object, so the toolchain reproduces 0.1.1.
- API-14 build vs API-13 build: the code differs in exactly one instruction (`moveq r0,#13` → `#14`). The factory symbol grows 92 → 96 bytes. Import list is identical. No `.text.nt_dram` section. Object size 14,652 bytes.

### 1.2 Decisions

- **Header to vendor:** `include/distingnt/api.h` from tag `v1.19.0` (commit `6975a630…`, hashes above). Do **not** take `main`: it is API 16, and building against "latest" is exactly what got Beta 0.1 rejected (`Documentation/API_Korrektur_DE.md:7`).
- **`pluginEntry(kNT_selector_version)`:** keep `return kNT_apiVersionCurrent;` (`Source/main.cpp:212`), which becomes 14. This matches the selector documentation and every official example. Vendoring API 14 while returning 13 is advised against: it contradicts the documented contract and saves nothing.
- **Backward compatibility:** after step 1 the plugin needs firmware ≥ 1.19.0.
  - [V] The release note says "Requires API version 14".
  - [A] That older firmware actually refuses it rests on this project's own record (Beta 0.1 reporting 14 was rejected by 1.18.0 with "Incompatible API version", `Documentation/API_Korrektur_DE.md:7,16`). The header does not state it.
  - Rollback for older firmware: the 0.1.1 object in commit `a646c29`.
  - Forward: the `main` header says v16 is "Compatible with v4-15", so later firmware should still load an API-14 plugin (header comment only).
- **Why do it at all:** 0.1.1 already runs on 1.19.0, so step 1 has no audible benefit. It satisfies CLAUDE.md rule 2 and makes `NT_requestSetupUi` available for steps 6/7 (pot soft-takeover resync after a SOUND change). [A] Whether firmware 1.19.0 exports that symbol can only be proven on the device when first used.
- **`_NT_DRAM_SECTION`:** do not use it. Keep `pluginEntry` in `.text`, as proven on the device.

### 1.3 Exact changes (no DSP or functional change)

`Source/ApiCompatibility.h`:

| Line | Change |
|---|---|
| 5–6 | Comment: firmware 1.19.0 / API 14, tag v1.19.0, commit `6975a630…` |
| 7–8 | `kNT_apiVersionCurrent == kNT_apiVersion14`; message "requires the audited API14 SDK header". Keep the strict `==` so an API 15/16 header fails to compile |
| 9 | `kNT_apiVersion14 == 14` |
| 29 | `sizeof(_NT_factory) == 96`, "complete API14 layout" |
| 35 | keep `parameterString == 88`, message "API13 slot" |
| new 36 | `offsetof(_NT_factory, stringParameterBuffer) == 92`, "Last API14 slot" |
| 10–12, 16–28, 30–34 | unchanged (all re-verified) |

Other files:
- `Vendor/distingnt/api.h`: replace with the tag file. `Vendor/SDK_PIN.txt`: new commit, date, API 14.
- `Build/audit_object.py`: line 27 `fsize==92` → `96`; line 35 regex `#13` → `#14`; lines 40–42 message texts. Line 29 (no `.text.nt_dram`) and line 38 (import set) stay.
- `Tests/test.cpp`: lines 314–315 `== 13` → `== 14`; lines 326–327 add `!fac->stringParameterBuffer`; comment 313 and message 328.
- `Source/main.cpp`: only the comment at line 208. Optional: version text at line 183, so the new build is recognisable on screen.
- No change: `Build/Makefile` (flags equal the official v1.19.0 example Makefile plus warnings), `Tests/run.sh`, all DSP files.
- Regenerate or update: `Plugin/NT_Dub_Machine.o`, `Build/object_audit.txt`, `Build/build.log`, `Tests/test_results.txt`, `Build/build_manifest.json`, `README.md`, `Build/Build-Anleitung_DE.md:30,42`, `docs/CHANGELOG.md`.
- `SHA256SUMS.txt` goes stale on any change: regenerate or drop it.
- `Build/api14_rejection_test.txt` becomes history: replace with a negative test against the API-13 and API-16 headers.

### 1.4 Verification sequence and pass criteria

1. Header identity: sha256 `ec609acf…da411`, git blob `39451be3…`.
2. `make -C Build CROSS=…`: no errors, no warnings.
3. `python3 Build/audit_object.py …`: all PASS with 14 / 96; import set exactly as today.
4. Disassembly diff against the 0.1.1 object: only `#13` → `#14` (plus any display string, if changed).
5. `sh Tests/run.sh`: ALL PASS in both runs.
6. Negative test: building against the old API-13 header and against the `main` header must stop at the `static_assert`.
7. `realtime-reviewer` on the diff.
8. Device (`nt-device-tester`, after the owner confirms the connection):
   - install, then `smoke_test_plugin` for GUID `NDb1` with specs 8 and 32;
   - plug-in info shows API 14, 33 parameters, CPU 13 % ± 1, memory unchanged;
   - preset identical before and after;
   - the owner loads his own preset by hand, listens, does not save.
   - Pass: no "Incompatible API version", and sound as before.

---

## STEP 2 – feedback filter, saturation, output limiter

### 2.1 Current signal flow [V]

```
IN L/R (volts) -- safe(): NaN->0, clamp +-20 ------------------------------ Engine.cpp:76
  |------------------------------------------------ dry -------------------------------.
  v                                                                                    |
[TapeLooper] speed*(1+mod); passes input through when no loop  Engine.cpp:143-148      |
  | x wetGate (run/stop fade, 20 ms)                           Engine.cpp:149-150      |
  v                                                                                    |
[TapeCharacter], amount = DRIFT                    Engine.cpp:151, TapeCharacter.cpp:12-20
  |  1-pole LP (coef 15000/sr, about 2.9 kHz), blended in by DRIFT*0.65                |
  |  drive = 1+1.8*DRIFT; 5*sat(x*drive/5)/drive; blended in by DRIFT                  |
  v colored                                                                            |
  |----------------------------------------------.                                     |
  | x DUB DELAY (send)        Engine.cpp:153      |                                    |
  v                                               |                                    |
 (+) <-- x fb (clamp 0..0.94, :8) <-- L/R swap (:22) <-- HP1 "Highpass" <-- LP1 "Lowpass" <--.
  | rec = in + filtered*fb (:23)                          (6 dB/oct each, :19-21)            |
  v                                                                                          |
 5*sat(safe(rec)/5)  write clip, ceiling +-5 V (DubDelay.cpp:24-25)                          |
  v                                                                                          |
 [delay line, 6 s, DRAM] -> interpolated read at delay*(1+mod) (:9-18) -- wet --+------------'
                                                                                | returned RAW (:30)
  wet = colored + echo * DUB DELAY (return)   Engine.cpp:155  <-----------------'
  | M/S width                                 Engine.cpp:156-157
  v 5*sat(x/5) per channel (wet soft clip +-5 V)   Engine.cpp:158
  v
 out = dry*(1-MIX) + wet*MIX                  Engine.cpp:159   (no limiter)
  v bus write, replace or add                 main.cpp:156-177
```

Facts that matter for step 2:
- **The only loop filter** is LP1 → HP1 from the parameters "Lowpass" (200–16000 Hz, default 4500) and "Highpass" (10–2000 Hz, default 100), `main.cpp:69-70`. Coefficient targets are computed on change (`Engine.cpp:67-71`, `DubDelay.h:22-25`) and smoothed per sample with τ = 20 ms (`Engine.cpp:14`, `DubDelay.cpp:5-6`). There is no TONE parameter and no resonance.
- **The echo output is taken before the filter** (`DubDelay.cpp:30`): echo 1 is unfiltered, echo n is filtered n−1 times.
- **Saturation already exists in three places:** TapeCharacter (on the source, outside the loop, driven by DRIFT), the delay write clip, and the wet clip. `sat()` is the odd, C1-smooth Padé tanh in `Common.h:11-14`; `5*sat(x/5)` has unity small-signal gain and a ±5 V ceiling.
- **DRIFT does three things at once:** wow/flutter depth on loop speed and delay time, tone blend, drive (`Engine.cpp:142`, `TapeCharacter.cpp:10,15-16`).
- **DUB DELAY is applied twice** (send and return, `Engine.cpp:153,155`), so echo level goes with the square. Not changed here; it affects how hard the new saturation is hit.
- **Feedback** is 0–94 % (`main.cpp:68`), hard-clamped at 0.94 (`DubDelay.cpp:8`).
- **Dry is not bounded** except ±20 V; tests accept up to 20.01 (`Tests/test.cpp:226`).
- **Presets:** no `serialise`/`deserialise` (`main.cpp:198-207`, `Tests/test.cpp:327`). Official preset JSON files (firmware repo, tag v1.19.0) store `"parameters"` as positional arrays without names [V].
- **No denormal protection** anywhere, and no self-healing if a filter state ever became NaN (the write `safe()` would silence the loop permanently).

### 2.2 Proposed signal flow

```
 colored x DUB DELAY --> (+) --> SAT: (5/D)*sat(D*safe(rec)/5), D = 1..6 --> [delay line] --> read -- wet --.
                          ^         unity small-signal gain, ceiling 5/D V                                  |
                          | x fb (0..1.10)                                                                  |
                          |                                                                                 v
                      L/R swap <-- HP1 <-- LP1 <-- x = wD*wet + n*(wL*low + wH*high) + wB*k*band  <-- [TPT SVF]
                                    |                    (convex weights, all outputs peak-normalised)
                                    '-- filtered (pre-swap) --> tap = mix(wet, filtered, 1-wD) --> echo

 wet = colored + echo*DUB DELAY -> width -> 5*sat(x/5) -> [duck gain: step 5 goes HERE, wet only]
     -> MIX with dry -> LIMITER (stereo-linked, ceiling +-5.0 V, zero latency) -> OUT
```

- **Limiter position:** the last operation of `Engine::process`, replacing the plain `return mix(...)` at `Engine.cpp:159`.
- **Ducker later:** one multiply on `wet` between lines 158 and 159. The plan text says the ducker lowers only the wet signal, so it must sit before the MIX sum; the limiter needs no rework.
- **WASH (step 3):** inject at `rec`, before the write saturator, so the same clip bounds it.

**Filter type** gets four values. The fourth one is what keeps old presets identical:

| Type | Loop filter | Echo output |
|---|---|---|
| **Soft** (default) | LP1(Lowpass) → HP1(Highpass), exactly 0.1.1; SVF skipped | raw tap (0.1.1) |
| LP | SVF low-pass 12 dB at Lowpass, then HP1(Highpass); LP1 opened | post-filter |
| BP | SVF band-pass at sqrt(Lowpass·Highpass), 671 Hz at defaults; LP1 opened, HP1 at 10 Hz | post-filter |
| HP | SVF high-pass 12 dB at Highpass, then LP1(Lowpass); HP1 at 10 Hz | post-filter |

- **TONE** (−100…+100) shifts the effective cutoffs before the table above is applied:
  - dark side: Lowpass × 2^(4t), Highpass × 2^(t);
  - bright side: Highpass × 2^(4t), Lowpass × 2^(1.5t);
  - Highpass is kept at least one octave below Lowpass;
  - TONE = 0 takes the untouched 0.1.1 code path.
- **Post-filter tap for LP/BP/HP** makes the filter audible from the first echo. It is a tunable choice, to be confirmed by ear.

### 2.3 Algorithms (published methods only, no third-party code)

**Filter: trapezoidal (TPT/ZDF) state-variable filter.** Published by Zavalishin ("The Art of VA Filter Design") and in Simper's trapezoidal SVF papers.
- `g = tan(pi*fc/fs)`, `k = 1/Q`, `a1 = 1/(1+g(g+k))`; two states per channel; low, band and high from one structure.
- Why this one:
  - stable for every g, k > 0;
  - well behaved under fast coefficient changes (states are integrator charges, coefficients only scale inputs), which EVOLVE needs;
  - no delay-free-loop problems;
  - one structure, so type changes become a crossfade of output weights instead of a topology switch.
- `tan` uses the Padé form `x(15−x²)/(15−6x²)`, error < 1 % up to 0.4·fs. This avoids importing `tanf`: with these flags `tanf` and `sqrtf` become firmware imports [V], and their presence in the firmware is unknown.
- Square roots (BP centre, normalisation) use a Heron iteration at control rate.
- Resonance 0–100 % maps to Q = 0.5 · 8^r (0.5 … 4) via `expf`, which is already imported.
- **Peak normalisation:** LP/HP are scaled by `n = k*sqrt(1−k²/4)` (exactly 1/peak gain when Q > 0.707, else 1); BP uses `k*band` (peak exactly 1). The bilinear map preserves magnitudes, so |H| ≤ 1 at all frequencies for every type, every resonance, and every mix during a morph. With LP1 and HP1 (each ≤ 1) and the unitary L/R swap, **linear loop gain ≤ fb at every frequency**.
- Musical effect: Resonance makes echoes "sing" at the cutoff while the rest decays faster. Whether the loop sustains is decided by FEEDBACK alone, never by Resonance.

**Saturation: the existing Padé tanh at the existing write point**, with drive D = 1 + 5·S² (S = Saturation 0…1).
- `y = (5/D) * sat(D*x/5)`. Small-signal gain is exactly 1, incremental gain ≤ 1, ceiling 5/D.
- At S = 0 it is the 0.1.1 expression, bit for bit.
- Odd-symmetric, so it generates no DC and no even harmonics. The loop has a DC zero in every type (HP1 or the SVF), so no DC blocker is needed.
- **No oversampling in step 2.** Prototype: for content around 1 kHz and below, alias products are negligible. A 5 kHz, 3 V sine at maximum drive gives in-band aliases of about −23 to −29 dBc (measured with D = 8). Later passes are low-passed. If the owner hears digital dirt on bright sources: add a one-pole low-pass on the send, or 2× oversampling (about +1 % CPU).
- No make-up gain. It was tried and rejected: gain after the line multiplies old, hotter line content when Saturation is raised (transient up to 2× in the prototype).

**Limiter: feed-forward peak limiter, no lookahead** (standard gain-computer design, cf. Giannoulis/Massberg/Reiss, JAES 2012).
- Latency 0 samples; attack instantaneous (`g = C/peak`).
- Hold 10 ms; release one-pole with τ = 150 ms.
- Stereo-linked on max(|L|, |R|).
- Ceiling C = 5.0 V, enforced by a final clamp.
- Exactly transparent (`g == 1.0f`, output returned untouched) whenever the mix peak is ≤ 5 V.
- No lookahead because it would delay the dry path and break exact dry bypass.
- Why 5.0 V: the wet clip already ends at 5 V and the mix is convex, so for any input ≤ ±5 V the limiter never engages and the output is bit-identical to 0.1.1. It only acts on dry input hotter than 5 V.
- No user parameter. Optional "LIM" text in `draw()` so the owner sees when it works.
- Reuse: the same class can later serve as a wet-bus limiter beside the ducker if the wash should duck under new chords.

**Guarantee for FEEDBACK above 100 %:**
- *Structural bound.* Every sample written to the delay line passes the write saturator, so line content is ≤ 5/D V, whatever fb, resonance, modulation or filter state. The tap is an interpolation of line content. Filter outputs are BIBO-bounded. The wet clip and the limiter bound the output. Runaway is impossible; this does not rely on linear stability.
- *Behaviour.* Below 100 % loop gain is < 1 everywhere, so the tail always dies. From 100 to 110 % each repeat grows by up to 0.83 dB until the saturator's falling gain balances the loop.
- *Level.* Prototype at 110 % after ±20 V noise, 120 s: sustained peak 1.7–3.1 V at Saturation 0, 0.8–1.4 V at 50, 0.3–0.5 V at 100; no growth.
- *Sound.* Echoes stop dying and pile into a dense, saturated wash that slowly narrows to the band the filter passes best (BP: a pitched tone near the centre). It holds a fixed loudness. Pulling FEEDBACK below 100 lets it decay again. From quiet, the build-up at 110 % takes roughly 20–25 repeats.

**Prototype results** (scratch code, host) [V for the prototype, not for the final code]:
- Defaults vs 0.1.1 `DubDelay`: max difference exactly 0 over 20 s.
- 300 s with all new controls randomised every 24 samples, fb 1.10, ±20 V input: no NaN, line ≤ 2.3 V, SVF states ≤ 4.9.
- fb 0.99: every type decays (RMS ratio ≤ 0.13 after 15 s).
- All 12 type transitions every 250 ms: largest sample step 0.97× the worst steady-state step, i.e. click-free.
- Limiter: peak exactly 4.800000 at the 4.8 V prototype ceiling; bit-exact below it; 0.054 dB gain ripple at 40 Hz.

### 2.4 Parameters

Layout today: enum `Param` in `main.cpp:6-41`, 33 entries, routing last (indices 26–32). Table `main.cpp:50-80`. Pages `main.cpp:81-91`, with hard-coded counts at lines 89–91 that must be updated.

**Append after `pResetCv`, in this order:**

| Idx | Name | Range | Default | Unit | Smoothing |
|---|---|---|---|---|---|
| 33 | `TONE` | −100…100 | 0 | % | cutoff coefficients, 20 ms one-pole per sample (existing) |
| 34 | `Filter type` | Soft / LP / BP / HP | 0 = Soft | enum | output weights 20 ms one-pole (about 90 ms morph), cutoffs glide |
| 35 | `Resonance` | 0…100 | 0 | % | k and n, 20 ms; no effect in Soft |
| 36 | `Saturation` | 0…100 | 0 | % | drive, 20 ms |

- `pCount` becomes 37. Names are ASCII and ≤ 16 characters.
- Pages (no effect on stored values): add `TONE` to "Performance"; add Filter type, Resonance, Saturation to "Dub Delay". Lowpass and Highpass stay visible. The final "Play" page is step 7.
- Limiter: no parameter.

**Existing parameter that changes – compatibility risk:** `Feedback` (index 17) max 94 → 110, same scale, default 55; internal clamp 0.94 → 1.10.
- Stored values 0–94 keep their meaning, so old presets sound the same.
- Risk [A]: a CV/MIDI mapping or a custom Performance-page range on Feedback may stretch with the new maximum.
- Alternative: leave Feedback at 94 and append a separate boost parameter. Safer for mappings, but two feedback controls is exactly the complexity the owner does not want. Recommendation: extend the range.

**Why old presets load and sound the same:**
- Values are positional; the first 33 are untouched; the four new defaults select the exact 0.1.1 path (prototype: zero difference).
- [A] That the firmware fills parameters missing from an old preset with their defaults is not documented in any source found. Verify on the device: the owner loads his existing preset with the new build and does not save.
- Where it cannot be identical: dry input hotter than ±5 V is now limited to 5 V. After the owner has moved a new control and returned it to 0, values are equal to about 1e-7 rather than bit-exact.

**Constraints on later steps:**
- Parameter-table defaults are now frozen to 0.1.1-equivalent values. The plan's "Init" sound (Sat 15, LP) can only be applied by the SOUND preset logic in step 6, and SOUND's own default must mean "leave values alone".
- EVOLVE (step 4) should modulate the engine controls before smoothing. Recomputing the cutoff set every block costs roughly 0.4–0.6 % CPU unless the square-root iteration is seeded from the previous value [E].

### 2.5 Memory

- SRAM today: `sizeof(Algorithm)` = 368 bytes on ARM [V]; 392 on the host.
- Added [E, from prototype struct sizes]:
  - `DubDelay` +72 (SVF states 16, g/k/n current+target 24, weights 16, type 4, drive 8, flags 4);
  - limiter 24;
  - `Controls` +16;
  - change-detection caches +16.
  - About **+128 bytes, total about 496 bytes SRAM**.
- DRAM, DTC, ITC: unchanged. No allocation in `step()`: all new state is plain members of the placement-constructed `Algorithm` (`main.cpp:108`).
- Finding outside this scope [V]: DRAM at the default spec (32 s) is `8 × (1,536,000 + 288,000)` = **14,592,000 bytes**, above the 12 MB budget in CLAUDE.md rule 3 already today (`main.cpp:93,103`). A 24 s default would give 11.52 MB.

### 2.6 CPU [E]

10,000 cycles per sample = 100 % at 480 MHz / 48 kHz.

Basis:
- ARM instruction counts at `-Os`: 0.1.1 `DubDelay::process` executes about 280 instructions including callees; the prototype about 420; limiter about 40.
- Calibration: device 13 % ≈ 1,300 cycles for about 1,030 instructions, so about 1.26 cycles per instruction.
- Cross-check by host timing: new stages add 27.6 % to the whole 0.1.1 engine, which scales to 3.6 points; treated as the upper bound.

| Block | Cycles/sample | % CPU | % of the 35 % budget |
|---|---|---|---|
| Feedback filter (SVF, weights, one divide); only when type ≠ Soft | about 150 (150–190) | 1.5–1.9 | 4.3–5.4 |
| Saturation extras (drive smoothing, two extra divides) | about 60 (50–150) | 0.6 (up to 1.5) | 1.7–4.3 |
| Limiter | about 50 | 0.5 | 1.4 |
| TONE / coefficient set (on change only), per-block state hygiene | under 10 | under 0.1 | – |
| **Worst case total** | about 250 (250–390) | **2.5 (up to 3.9)** | 7–11 |
| Default settings (Soft, Sat 0) | about 100 | about 1.0 | 3 |

- Expected total 15.5–16 % on the device, worst case below 17 %.
- Against the plan budget (2 % plus the limiter's share of 1 %): on target to slightly over.
- If measured above 16.5 %: update SVF coefficients every 8 samples instead of every sample, and precompute the saturator scale factors at control rate.

### 2.7 Risks and prevention

| Risk | Prevention |
|---|---|
| Denormals in LP1, HP1, SVF states, limiter gain | Once per block: any state with magnitude < 1e-15 is set to 0. Limiter gain snaps to exactly 1. |
| NaN or Inf | Every coefficient denominator is ≥ 1 or clamped (`1+g(g+k)`, `15−6x²` ≥ 5.5, drive ≥ 1). The same per-block pass resets non-finite states so the loop heals itself. `safe()` stays at the write. |
| Coefficient jumps | None: every coefficient is a smoothed value. New variables are snapped to target at init so there is no start-up glide. |
| Clicks on filter-type change | Single fixed topology with crossfaded convex weights. The SVF starts from zero states at weight 0 and is switched off only below 1e-3 weight. |
| Resonance plus feedback self-oscillation | Peak normalisation keeps loop gain ≤ fb; below 100 % it cannot sustain. A transient overshoot while Resonance moves is caught by the saturator. |
| Runaway above 100 % | Structural bound (2.3). |
| Limiter pumping or LF distortion | It only engages above 5 V; 10 ms hold; 150 ms release. |
| Limiter never returning to unity | **Found in the prototype:** a plain one-pole release stalls in float at about 0.9998 and never reaches 1. Release toward 1.001 and clamp at 1 (prototype: exact unity after 938 ms). There is a test for it. |
| Level change vs 0.1.1 | Defaults are bit-identical for input ≤ ±5 V. High Saturation lowers hot echoes (ceiling 5/D): by design, judged by ear. |
| Aliasing from saturation | See 2.3; measured in tests, mitigation named. |
| New firmware imports | The design uses only `expf` plus inline operations. `audit_object.py:38` fails the build if any import appears. Avoid pointer-array initialisers, which can pull in `memcpy`. |
| Preset load with more parameters | Device check with the owner's existing preset before anything else is built on it. |
| Clock jitter | Not touched by step 2 (delay-time smoothing unchanged). |

### 2.8 Test list for dsp-tester

All levels in volts. Build the regression test with `-ffp-contract=off`. Reference: a frozen copy of the 0.1.1 DSP from commit `a646c29` in its own namespace under `Tests/`.

| # | Render | Measure | Pass |
|---|---|---|---|
| T1 Regression | Whole engine, new parameters at default, chord stab + held chord + noise ≤ 5 V, 30 s, old parameters automated identically; 44.1 / 48 / 96 kHz | max abs(new − reference) | ≤ 1e-6 V (expected 0) |
| T2 Worst case | FEEDBACK 110, Resonance 100, each type, Saturation 0 and 100, TONE −100/0/+100; input ±10 V noise + 2 V DC + NaN/Inf every 997 samples; 5 min at 48 kHz, plus the 20 min soak | NaN/Inf; output peak; line content; growth; DC | none; ≤ 5.000 V; ≤ 5.0 V; peak in minute 5 ≤ 1.05 × minute 2; tap mean ≤ 0.01 V after input stops |
| T3 Tip-over level | As T2, input stops after 2 s, 120 s | sustained tap peak in the last second | 0.2–3.3 V at Sat 0; ≤ 0.6 V at Sat 100 |
| T4 Decay | FEEDBACK 99, all types, Resonance 0 and 100 | RMS(20–21 s) / RMS(5–6 s) | < 0.5 |
| T5 No self-oscillation | FEEDBACK 90, Resonance 100, LP/BP/HP, impulse then silence, 100 ms delay | RMS(20–21 s) / RMS(1–2 s) | < 1e-3 |
| T6 Type-switch clicks | Noise-free 4-note chord, FEEDBACK 70, all 12 transitions every 250 ms, 30 s; at the tap and at the output | largest sample-to-sample step | ≤ 1.5 × worst steady-state step of any single type |
| T7 Sweeps | TONE, Resonance, Saturation, Feedback: full-range jumps every block and slow 2 s sweeps, 997 Hz 2 V sine, 60 s | NaN; peak; step; component at 2 kHz ± 997 Hz | none; ≤ 5.0 V; ≤ 2 × steady state; ≤ −80 dBc |
| T8 Filter response | Filter block alone, each type × Resonance 0…100 in steps of 10 × five cutoffs | max magnitude; LP/HP at cutoff with Resonance 0; BP peak; cutoff accuracy | ≤ +0.05 dB; −6.0 ± 0.3 dB; 0 ± 0.1 dB; ± 3 % up to 8 kHz |
| T9 Saturation | 10 mV sine at Sat 0/50/100; 1 V 220 Hz at Sat 100; 997 Hz and 4999 Hz 3 V at Sat 50/100 | small-signal gain; DC and even harmonics; aliased products | ± 0.1 dB; ≤ 1 mV and ≤ −80 dBc; 997 Hz ≤ −60 dBc; 4999 Hz in-band: report, fail if worse than −20 dBc |
| T10 Limiter | (a) any signal ≤ 5.0 V; (b) 10 V 100 Hz + 20 V noise; (c) 1 s at 10 V then 0.5 V; (d) 7 V 40 Hz; (e) L hot, R quiet | (a) difference; (b) peak; (c) recovery; (d) gain ripple; (e) gain L vs R | 0 exactly; ≤ 5.000 V; within 0.1 dB in ≤ 600 ms and bit-exact unity in ≤ 2 s; ≤ 0.1 dB; equal within 1e-6 |
| T11 TONE | TONE −100…+100 in steps of 25, FEEDBACK 70 | spectral centroid of echo 3; level of echo 3 at the extremes | monotonic rising; ≥ −30 dB re echo 1 |
| T12 Table | Adapter test | first 33 parameters identical to 0.1.1 except Feedback max; `pCount` 37; new defaults 0 | exact |
| T13 Denormals | 60 s silence after a chord, FEEDBACK 50, each type | filter states | each exactly 0 or ≥ 1e-15 |
| T14 Suite | `sh Tests/run.sh`, stress extended with feedback up to 1.10 and random type/resonance/saturation/tone, five sample rates | sanitizers, bounds | all pass |
| T15 CPU | Host timing, new vs 0.1.1 engine at worst-case settings; ARM instruction delta | ratio | ≤ 1.20 target, > 1.30 fail |
| T16 Listening | WAVs to `Tests/out/`: each type at Resonance 0/50/100; FEEDBACK 110 for 60 s per type; Saturation 0/50/100; TONE sweep | – | for the owner |

For the tester's generic "−0.3 dBFS" rule, write WAVs with 0 dBFS = 5.18 V, so the 5.0 V ceiling sits at −0.3 dBFS.

**Device:**
- Smoke test at defaults: CPU ≤ 14.5 %.
- The owner sets BP, Resonance 100, Saturation 100, FEEDBACK 110 and reads CPU: target ≤ 16.0 %, fail above 16.5 %. The device tester cannot change parameters, so this reading is manual.

### 2.9 Implementation order (small commits)

Step 1:
1. **API 14 pin.** `Vendor/distingnt/api.h`, `Vendor/SDK_PIN.txt`, `Source/ApiCompatibility.h`, `Source/main.cpp` (comment), `Build/audit_object.py`, `Tests/test.cpp`.
2. **Rebuilt object and records**, after the device smoke test. `Plugin/NT_Dub_Machine.o`, `Build/*.txt|log|json`, `Tests/test_results.txt`, `README.md`, `Build/Build-Anleitung_DE.md`, `docs/CHANGELOG.md`, `SHA256SUMS.txt`.

Step 2:
3. **Frozen 0.1.1 reference and regression harness.** `Tests/` only.
4. **Limiter.** New header-only `Source/Limiter.h` (so `Source/Plugin.cpp` needs no change), `Source/Engine.h`, `Source/Engine.cpp` (line 159), optional "LIM" in `Source/main.cpp` draw, tests T10.
5. **Append four parameters, no DSP effect yet.** `Source/main.cpp` (enum, table, pages, copy into controls), `Source/Engine.h` (Controls), test T12. Worth a device check here: does the old preset load?
6. **Feedback filter and TONE.** `Source/DubDelay.h`, `Source/DubDelay.cpp`, `Source/Common.h` (tan and square-root helpers), `Source/Engine.cpp` (`prepare`), per-block state hygiene; tests T6, T7, T8, T11, T13.
7. **Saturation drive.** `Source/DubDelay.*`; test T9.
8. **Feedback range to 110 %.** `Source/main.cpp:68`, `Source/DubDelay.cpp:8`; tests T2–T5; extend the existing stress tests.
9. **Build, audit, records.** Object, logs, `docs/CHANGELOG.md` (German), version text on the display.

After 4, 6, 7 and 8: dsp-tester, then realtime-reviewer. Device and listening once after 9, plus the optional check after 5.

### 2.10 Questions for the owner

**Answered by the owner on 2026-11-25:** (1) yes, firmware ≥ 1.19.0 only; (2) yes, keep "Soft" as the default type; (3) no CV or MIDI mapping on Feedback, so the range is extended to 110 % as recommended in 2.4; (4) yes, keep the limiter on the full mix. Question 5 (listening checks) stays open until the listening test.

**Additional decision (memory, see 2.5):** the default specification for new instances becomes 16 s (DRAM `8 × (768,000 + 288,000)` = 8,448,000 bytes at the 48 kHz sizing, within the 12 MB budget); 32 s stays selectable as the maximum. Implemented on 2026-11-25 as its own small commit after step 1 (constants and `specs[]` in `main.cpp:93-96`, the null-specification fallback in `frames()`, and the checks in `Tests/test.cpp:323,336-343`). Consequence: with 16 s a loop longer than 16 s is shortened (display shows "LOOP LENGTH LIMITED"), e.g. four bars below 60 BPM, not inside the API pin, so the step 1 object diff stays limited to the version constant. [A] Presets store their specification, so existing presets should keep 32 s; confirm on the device.

Original questions:

1. From 0.2 on, the plugin only loads on firmware 1.19.0 or newer. Is that acceptable?
2. Filter type: keep the old gentle filter as a fourth choice "Soft" (the default, so old presets sound the same) next to LP / BP / HP?
3. Is there a CV or MIDI mapping on Feedback? Extending it to 110 % may stretch that mapping.
4. The limiter also holds a very loud original signal at ±5 V. Is that fine, or should the original always pass untouched?
5. Listening checks once it is built: is maximum Saturation strong enough, is the level at FEEDBACK 110 right, should the first echo already be filtered in LP/BP/HP?

### Not verified (and how to verify)

- Firmware older than 1.19 rejecting API 14: project record only. Not needed for the owner's device.
- Preset loading when the plugin has more parameters than the preset: device check in commit 5 or 9.
- `NT_requestSetupUi` being exported by firmware 1.19.0: first use in step 7.
- Mapping behaviour after the Feedback range change: device check if question 3 is "yes".
- All cycle figures: device CPU reading.
- Whether denormals cost time on this CPU: not measured; protection is included either way.

### Note on the prototype

The prototype code, the trial API-14 build and the downloaded header lived in a temporary scratch folder and are **not** part of this repo. They may no longer exist. Everything needed to reproduce them is in this document: the official header is identified by tag `v1.19.0`, commit `6975a630cb5f86de6f8c709f5467f4666bbd4579` and sha256 `ec609acff01f5b4f2afcc09ee4af1ee45807f19324c98e503f31b51c2d7da411`; the prototype numbers must be re-measured on the real code by the tests in 2.8.

---

## Step 2 as built (2026-11-25)

Implemented in commits 1f2c219..HEAD. Host tests: `sh Tests/run.sh`. Not yet on the device.

Deviations from this design and measured results:

- **Limiter:** hold is 25 ms (not 10 ms) and is re-armed while an over-level input sits within 3 % of the ceiling, so steady tones down to 20 Hz are not re-shaped each cycle (ripple 0.000 dB from 20 Hz to 1 kHz at 7 V). Legal input after an over returns to exact unity (0.1 dB after 579 ms, exact after about 960 ms). Input is passed through `safe()`. Known and accepted: with a hot one-sided transient the linked gain step can click on the other channel.
- **Loop filter:** as designed. Measured loop-filter magnitude never above -0.003 dB (settled, mid-fade and during random jumps, 32-96 kHz). Soft hand-over threshold is 0.999. Type switches: no click (second difference at most 4 mV); a level transient of up to 1.7x the quieter type's own step occurs at the tap while the comb re-settles, above the 1.5x criterion of T6 but not a discontinuity.
- **TONE:** dark side never pushes the low-pass closer than one octave above the high-pass and never raises what the owner set; bright side may raise the high-pass above its 2000 Hz parameter range, up to half the low-pass. With narrow settings (Lowpass 2500 / Highpass 200) and TONE at an extreme, echo 3 is about -29 to -33 dB below echo 1 (T11 asked for -30 dB at default cutoffs, which passes).
- **Saturation:** as designed; drive lands exactly on its target, so Saturation 0 is bit-exact again after it was moved (2.4 said "about 1e-7"). Aliasing 4999 Hz, 3 V, Saturation 100: -26.9 dBc below 16 kHz, -18.8 dBc counting everything up to Nyquist (dominated by the fifth harmonic folding to 23 kHz).
- **Feedback 110 %:** bounded as designed; sustained tap peak 2.7-3.2 V (Saturation 0), 1.2-1.4 V (50), 0.44-0.52 V (100). **It does not sustain in every setting:** only where the loop filter's peak gain exceeds 1/1.1. Soft dies at TONE -100/+100 and when Highpass is above about Lowpass/10; LP dies at TONE +100; BP always sustains. **Build-up is slower than 2.3 says:** 10-34 s to within 3 dB from a 1 V stab (20-150 s to within 1 dB), after an initial dip. 110 -> 90: -20 dB in 6.4-7.9 s. Fast delay-time changes (clock jitter above about 1 %, division changes every 2 s) kill the wash. Open design question for the owner: compensate feedback above 100 % by the filter's peak gain so that it always tips over, or keep and document.
- **Filtered tap bound:** the LP/BP/HP tap is the filter output and may ring above the line content (measured up to 1.33x the saturator ceiling); it is bounded and passes the wet clip and the limiter.
- **Bug found in 0.1.1 and fixed:** `DubDelay::process` read up to four floats past the delay buffer when the read position rounded up to exactly `capacity` (4-13 times in 30 minutes at default settings). The frozen reference in `Tests/ref011` carries the same one-line fix so the comparison stays exact.
- **Hardening beyond 2.7:** non-finite control values fall back to defaults; non-finite or stalled smoothed coefficients are healed or landed in `hygiene()`; dying tails are written as true zero; the engine's MIX/DUB/DRIFT/WIDTH/speed/gate smoothers no longer idle in the denormal range.
- **Memory:** `sizeof(Algorithm)` is 488 bytes on ARM (estimate was 496). DRAM unchanged.
- **CPU (estimate only, T15):** host ratio against 0.1.1 is 1.29 at defaults and 1.52 worst case, above the 1.30 fail line of T15. By instruction count the device should be about 14.4 % at defaults and 16.1 % worst case; scaled from the host ratio 16-20 %. Expectation 14.5-16 % / 16-19 %; the 16.5 % target may be missed in the worst case. If the device confirms: update SVF coefficients every 8 samples and compute the saturator factors at control rate (2.6).
- **Tests not automated:** T15 (CPU), the spectral part of T7 (measured once by the tester: at most -82.6 dBc at the frequencies T7 names; alternating jumps put their product at +-1 kHz instead, -55 to -90 dBc, which is modulation through the 20 ms smoother).
- **Still to verify on the device:** preset load with 37 instead of 33 parameters, real CPU at defaults and worst case, display text widths ("NT DUB MACHINE 0.2 dev", "DELAY" next to "LIM").

### Hold above 100 % (2026-11-25, replaces the 110 % tip-over)

The owner rejected the tip-over by ear: the band-pass wash collapsed to a single growing tone (about 660 Hz) within 15 s. Chosen replacement, built after he approved the rendered prototype:

- Feedback 0..1 is the loop gain as before. Above 1 the loop gain stays at exactly 1 and the recirculated signal cross-fades (smoothstep over 100..110 %) from the filtered loop to the raw line; at 110 % only a 2 Hz DC blocker is left in the loop. The echo output (tap) is unchanged, so LP/BP/HP still shape what is heard, once.
- No loop gain above 1 anywhere, so sections "Guarantee for FEEDBACK above 100 %" (behaviour, level, sound) and the tip-over figures above no longer apply; the structural bound (write saturator) does.
- Measured: at 110 % every type and every TONE holds; a quiet four-note chord keeps all notes within the same balance after 60 s and at least 71 % of its level; hot content settles faster through the saturator (20 V noise burst: 0.47 V peak at 60 s, 0.33 V at 120 s); a 0.5 V input offset settles at 0.51 V in the line instead of integrating; 110 -> 90 still decays by 20 dB within 12 s. Intermediate values (103, 105 %) give very long tails but do not hold.
- Moving Feedback quickly across 100 %: a slope corner in the cross-fade gave a 16 mV second-difference kink; the smoothstep reduces it to 2.5 mV (tested).
- Held content fades slowly because every pass still goes through the soft saturator, the read interpolation and the DC blocker. A cleaner hold (bypassing the saturator while holding) is possible later if the owner wants it.
- Review findings (2026-11-25): the DC tracker now runs all the time (a stale value gave a subsonic thump on re-entering hold). Hold is not spectrally flat: the interpolated read is a low-pass on every pass (the delay smoother stalls a fraction of a sample short of an integer target). Measured at 100 ms delay after 200 passes: 330 Hz -0.6 dB, 1 kHz -2.8 dB, 2 kHz -10.8 dB; 20 Hz -8.7 dB, 40 Hz -2.4 dB from the DC blocker. With input still playing at 110 % the line fills to the saturator ceiling (sound on sound). Tests added: energy per pass never rises for 102-110 % in every type/TONE at full resonance, re-entry thump, darkening figures, tighter DC and T3 criteria.

