# NT Dub Machine – Handbuch (Beta 0.2, Fassung b16)

Ein einfacher Akkord rein, ein sich entwickelnder Dub-Akkord raus.
Die NT Dub Machine ist ein Plugin für den Expert Sleepers disting NT (Firmware 1.19.0 oder neuer).

> Stand 27.11.2026. Die Bedienung mit Encodern, Potis und Tasten (Abschnitt 2) kommt mit b16 und
> ist am Gerät noch nicht geprüft. Bis dahin läuft auf dem NT b14: dort geht alles über das
> normale Parameter-Menü.

---

## 1. Schnellstart

1. Plugin in einen Slot laden. „Input L/R“ auf deine Akkordquelle legen, „Output L/R“ auf die Ausgänge.
2. Akkord spielen. Du hörst das trockene Signal und die Echos.
3. **SOUND** drehen (Encoder links) und einen Klang wählen, zum Beispiel **Fog**.
4. Mit **TONE**, **FEEDBACK** und **SPACE** (die drei Potis) den Klang formen.
5. **Taste 1** halten, um einen Akkord tief ins Echo zu werfen (THROW).
6. **Taste 2** friert ein, was gerade im Loop ist (FREEZE).

---

## 2. Bedienung am NT (ab b16)

Gilt, solange das Display der Dub Machine zu sehen ist.

| Bedienelement | Wirkung |
|---|---|
| Encoder links drehen | **SOUND**: einen der acht Klänge wählen |
| Encoder links drücken | den gewählten Klang neu laden (zurück zu seinen Werten) |
| Encoder rechts drehen | **MIX**: trocken ↔ nass, 1 % pro Raste |
| Poti links | **TONE**: dunkel ↔ hell (Mitte = neutral) |
| Poti Mitte | **FEEDBACK**: 0 bis 110 % |
| Poti rechts | **SPACE**: Hall |
| Poti Mitte drücken | **EVOLVE**: aus → langsam → schnell → aus |
| Taste 1 halten | **THROW** |
| Taste 2 | **FREEZE** an/aus |

- **Die Potis springen nicht.** Ein Poti wirkt erst, wenn du es über den aktuellen Wert drehst.
  Nach einem Klangwechsel gelten die neuen Werte als Ausgangspunkt.
- Der rechte Encoder-Druck und die Tasten 3 und 4 bleiben beim NT, also für das normale Menü.
- Alle anderen Regler findest du im Parameter-Menü (Abschnitt 5).

---

## 3. Das Display (ab b16)

```
Fog*          120 BPM EXT           FREEZE  0.2 b16
 ▌  ▌ ▌   ▌    ▌     (Echos)                 THROW
 ░░░░░░░░░░░ (Hall)   ~~~ EVOLVE ~~~         DUCK
TONE [==|  ]  FDBK [====:]  SPACE [==  ]  MIX [===  ]
```

- **Oben:** Name des Klangs. Ein `*` dahinter heißt: du hast danach etwas verstellt.
  Daneben stehen das Tempo und die Clock: **EXT** (externe Clock läuft), **EXT WAIT** (wartet auf
  die erste Clock), **EXT LOST** (Clock fehlt, das Echo läuft im letzten Tempo weiter).
  Rechts steht der Zustand: FREEZE, REC (nimmt auf), ARMED (wartet auf den Aufnahmestart),
  STOP, LOOP. Ganz rechts klein die Fassung.
- **Mitte:** Die Echos laufen als Balken von links nach rechts und werden dunkler. Der Hall
  erscheint als Nebel dahinter, EVOLVE als langsame Linie. Bei FREEZE steht das Bild still.
- **Rechts klein:** THROW, DUCK (Ducker drückt), EVO S / EVO F (EVOLVE langsam/schnell),
  RANDOM (Rhythmus-Ereignis), LIM (Begrenzer arbeitet), SHORT (Loop gekürzt, weil der Speicher
  nicht reicht).
- **Unten:** Balken für TONE, FDBK (Strich bei 100 %), SPACE und MIX.

---

## 4. Die acht Klänge (SOUND)

| Klang | Charakter |
|---|---|
| **Fog** | dunkel, endlos, der Hauptklang |
| **Deep Water** | wanderndes Bandpass-Echo |
| **Tape Echo** | warm, leiernd, gesättigt, schmal |
| **Cloud** | Fläche mit langem Hall |
| **Shimmer** | heller und luftig |
| **Stutter** | rhythmisch, schnelle Echos (REPEAT und CHAOS wirken, sobald ein Loop läuft) |
| **Clean** | einfaches, klares Echo |
| **Init** | Startwerte des Plugins |

- Ein Klang stellt 30 Klangregler auf einmal: Echo, Filter, Sättigung, Leiern, Hall, Wash,
  EVOLVE, Ducker, Mischung und Rhythmus.
- **Er ändert nicht:** Loop-Länge, laufende Aufnahme, Tempo und Clock, Verkabelung, THROW, Seed.
- Beim Weiterdrehen über mehrere Klänge wird erst geladen, wenn SOUND kurz (0,15 s) stehen bleibt.
- Der Wechsel ist weich. Ändert sich die Echo-Länge, wird umgeblendet wie bei einem
  Tonkopf-Wechsel, ohne „Zip“.
- Beim Laden eines NT-Presets wird kein Klang von selbst geladen. Deine gespeicherten Werte bleiben.
- Cloud, Shimmer und Stutter werden mit dem Grain-Teil (Beta 0.3) noch reicher.

---

## 5. Alle Regler im Menü

### Seite Performance
| Regler | Bereich (Start) | Wirkung |
|---|---|---|
| LOOP | 1/16 … 4 bars (1 bar) | Länge der nächsten Loop-Aufnahme |
| REPEAT | 0–100 % (20) | wie oft der Loop Stücke wiederholt (nur mit Loop) |
| DRIFT | 0–100 % (15) | Band-Leiern (Wow/Flutter) |
| DUB DELAY | 0–100 % (30) | wie laut die Echos sind |
| CHAOS | 0–100 % (10) | zufällige Sprünge und Rückwärts-Stücke im Loop (nur mit Loop) |
| MIX | 0–100 % (50) | trocken ↔ nass |
| TONE | −100 … +100 (0) | dunkel ↔ hell, bewegt Lowpass und Highpass gemeinsam |
| SPACE | 0–100 % (0) | Hallanteil |
| EVOLVE | 0–100 % (0) | Stärke der langsamen Veränderung |
| SOUND | Fog … Init (Init) | Klang wählen |
| THROW | Off/On (Off) | Signal lauter ins Echo werfen |

### Seite Looper
| Regler | Wirkung |
|---|---|
| Record arm | von Off auf On: Aufnahme startet auf dem nächsten Rasterschritt und dauert LOOP lang, danach spielt der Loop |
| Freeze | hält den Loop fest; beendet auch eine laufende Aufnahme vorzeitig (weich übergeblendet) |
| Reverse | Loop rückwärts |
| Overdub | spielt neue Akkorde in den laufenden Loop hinein |
| Speed | 25–200 % (100): Bandgeschwindigkeit des Loops |
| Clear | löscht Loop und Echos |

### Seite Transport
| Regler | Wirkung |
|---|---|
| BPM | 40–240 (120): Tempo bei interner Clock |
| Clock source | Internal oder External CV |
| Clock PPQN | 1, 4 oder 24 Pulse pro Viertel (Start 4) |
| Run | Lauf an/aus |
| Reset | auf den Taktanfang zurück |

Ohne Clock-Signal läuft das Echo nach 2 Sekunden im letzten Tempo weiter (Display „EXT LOST“).

### Seite Dub Delay
| Regler | Bereich (Start) | Wirkung |
|---|---|---|
| Feedback | 0–110 % (55) | wie lange die Echos klingen; über 100 % werden sie gehalten, nicht lauter |
| Lowpass | 200–16000 Hz (4500) | obere Grenze der Echos |
| Highpass | 10–2000 Hz (100) | untere Grenze der Echos |
| Delay division | 1/16 … 1 bar (1/8 dotted) | Echo-Länge im Takt; jeder Wechsel blendet sauber um |
| Ping pong | Off/On (On) | Echos springen links/rechts |
| Stereo width | 0–150 % (100) | Stereobreite |
| Filter type | Soft, LP, BP, HP (Soft) | Filterart im Echo |
| Resonance | 0–100 % (0) | Filterkante singt (nur LP/BP/HP) |
| Saturation | 0–100 % (0) | Band-Sättigung, jede Wiederholung wärmer und dichter |

### Seite Reverb
| Regler | Bereich (Start) | Wirkung |
|---|---|---|
| Reverb decay | 0–100 % (40) | Halllänge |
| Damping | 0–100 % (60) | Hall dunkler (0 hell, 100 sehr dunkel) |
| Wash | 0–100 % (0) | Teil des Halls zurück ins Echo, verwischt sanft |

### Seite Evolve
| Regler | Wirkung |
|---|---|
| Evolve rate | 4, 8, 16, 32 oder 64 Takte (8) pro Veränderung |
| Evolve tone / feedback / space / drift / width | welche Klangteile EVOLVE bewegt (alle an) |

EVOLVE verändert nur den Klang, nicht den Loop. Bei Feedback über 100 % bleibt das Halten erhalten.

### Seite Duck
| Regler | Bereich (Start) | Wirkung |
|---|---|---|
| Duck depth | 0–100 % (100) | wie stark Echos und Hall bei einem Duck-Signal leiser werden |
| Duck release | 80–300 ms (80) | wie schnell sie zurückkommen |

Der Ducker drückt nur Echos und Hall, nie das trockene Signal.

### Seite Rhythm
| Regler | Wirkung |
|---|---|
| Density | Quarter, Eighth, Sixteenth (Eighth): Raster der Rhythmus-Ereignisse |
| Complexity | 0–3 (2): wie kurz die wiederholten Stücke werden können (höher = kürzer) |
| Seed | 1–32767: anderer Zufall, gleiche Zahl = gleiches Muster |

### Seite Routing
| Regler | Wirkung |
|---|---|
| Input L / Input R | Audio-Eingänge (Start: Eingang 1 und 2) |
| Output L / Output R, Output mode | Ausgänge (Start: 13 und 14) |
| Clock, Reset CV | Clock- und Reset-Eingang (Start: Eingang 3 und 4) |
| Throw CV | Gate über 1 V = THROW an |
| Duck CV | Gate über 1 V (zum Beispiel Kick) = Ducker drückt |
| Freeze CV | Gate über 1 V = Freeze, solange es anliegt |

Beim Hinzufügen fragt der NT nach **Loop seconds** (8–32, Start 16): so viel Loop-Speicher
bekommt das Plugin. 16 Sekunden brauchen etwa 8,4 MB. Ist ein Loop länger (zum Beispiel 4 Takte
unter 60 BPM), wird er gekürzt und das Display zeigt SHORT.

---

## 6. Tipps

- **Dub-Fläche, die stehen bleibt:** Feedback auf 105–110 %. Das Echo hält seine Lautstärke und
  klingt nicht aus. Mit Filter BP hält es am sichersten.
- **Hall dosieren:** SPACE 35, Reverb decay 40 passt gut zu Feedback 55.
- **Echos bei Kick wegdrücken:** Kick-Gate an „Duck CV“, Duck depth 100, Duck release 80 ms.
- **Wurf ins Echo:** Taste 1 kurz halten, während ein Akkord klingt, dann loslassen.

---

## 7. Gut zu wissen

- Rechenlast am NT: etwa 16–19 % ohne Hall, bis etwa 27 % mit Hall (Grenze 35 %).
- Der Begrenzer am Ausgang hält alles bei ±5 V.
- Alte Presets laden weiter. Fehlende neue Regler bekommen ihren Startwert.
- Der Loop wird nicht gespeichert. Nach dem Ausschalten ist er weg.
