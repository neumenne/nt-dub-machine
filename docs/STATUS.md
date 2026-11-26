# Stand NT Dub Machine

Zuletzt geändert: 26.11.2026 (b10 läuft auf dem NT; Schritt 4 EVOLVE als b11 am Mac in Arbeit, Plan freigegeben)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b10** („NT DUB MACHINE 0.2 b10“, 27.216 Byte, installiert 26.11.2026 etwa 18:29 Uhr, ohne Aus-/Einschalten): dunkler Hall wie b8, Ping pong blendet weich um, SOUND zeigt nur „Init“ (Platzhalter für Schritt 6). Kein „Save to“ mehr, das Plugin speichert nichts Eigenes.
- „Dub Machine Test“ ist neu geladen und steht auf den gespeicherten Werten. Nichts gespeichert.
- **In Arbeit am Mac: b11 mit EVOLVE** (Plan freigegeben): ein Regler EVOLVE (0 = aus) bewegt langsam und im Takt Klangfarbe, Echo gegen Hall, Leiern und Breite; neue Seite „Evolve“ mit Rate (Start 8 Takte) und Zielen. Nur der Klang, nicht der Looper.

## 2. Wartet auf Manfred
0. Freiwillig: kurz hören, ob alles klingt wie vorher, und im Plugin die erste Displayzeile „NT DUB MACHINE 0.2 b10“ ablesen.
1. Bei Gelegenheit: Plan für Schritt 4 EVOLVE freigeben (kommt als Nächstes).
2. **Neue Arbeitsweise (ab jetzt):** Claude installiert, lädt „Init“ und „Dub Machine Test“ selbst über das nt_helper-Fenster, stellt beim Hörtest die Regler ein und misst; Manfred sagt nur, was er hört. Dafür: Claude-App nicht im Vollbild, nt_helper auf demselben Schreibtisch offen, nt_helper nie beenden.
3. In `.claude/settings.json` die Erlaubnis-Zeilen für nt_helper selbst eintragen oder bei der ersten Nachfrage „immer erlauben“ wählen (Claude darf seine eigenen Erlaubnisse nicht lockern; die Sperre für `edit_preset` ist eingetragen).

## 3. Letzte Testergebnisse
- Mac-Tests (b10): alle grün (`sh Tests/run.sh`, neu `Tests/test_b10.cpp`), Objektprüfung bestanden.
- Bekannt (seit 0.1.1): starker Sprung der Delay-Länge mit Filter Soft gibt einen kurzen lauten „Zip“; wird für Schritt 6 wichtig.
- Höhen des Halls bei Dauersignal (b7, bezogen auf 500 Hz): Damping 30: 4 kHz −15 dB, 8 kHz −47 dB; Damping 100: 2 kHz −39 dB. b6 hatte bei Damping 100 nur −10 dB bei 4 kHz.
- **NT b10:** Kurztest bestanden (43 Regler, Slot 16 bis 17 %); „Dub Machine Test“ lädt sauber, Hall aus Slot 16 %, gesamt 18 %. Mit Hall (b8/b9 gemessen) Slot 22 %, gesamt 24 % (Grenze 35 %). Speicher (b8): DRAM 8.537.184 Byte.
- **Hörtest b6 (Manfred, 25.11.2026):** Hall zu hell, auch bei Damping 100. Gut: SPACE 35, Reverb decay 40, Feedback 55. Wash sanft richtig, Echos bei SPACE 100 passen.
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Offen: warum der Slot mal 16 %, mal 19 % zeigt; härtester Fall im eigenen Preset (BP, Resonance 100, Saturation 100, Feedback 110).

## 4. Nächster Schritt laut Bauplan
- b11 (EVOLVE) am Mac bauen, testen, prüfen; dann mit Manfreds Okay auf den NT und geführter Hörtest. Danach Schritt 5 (THROW, Ducker, CV-Eingänge).
