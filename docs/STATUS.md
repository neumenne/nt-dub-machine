# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (nach Commit „STATUS.md eingeführt“)

## 1. Stand jetzt
- **b4 liegt seit 25.11.2026, 14:45 Uhr auf der Karte des NT** (18.716 Byte, zeigt „NT DUB MACHINE 0.2 b4“, Klang wie b3). Sie rechnet erst nach dem Aus- und Einschalten des NT; bis dahin läuft b3 („0.2 dev“).
- Schritt 2 mit „Halten“ ist von Manfred gehört und bestätigt (Soft und BP halten bei Feedback 110).
- Daneben: eigene Aufgabe „Clock-Ausfall“ (Display „EXT LOST“), wartet dort auf Manfred.

## 2. Wartet auf Manfred
1. **NT aus- und einschalten.**
2. „Dub Machine Test“ laden und die erste Displayzeile ablesen: soll **„NT DUB MACHINE 0.2 b4“** zeigen.
3. NT in nt_helper neu verbinden, **ohne nt_helper neu zu starten**. Dann Claude Bescheid geben.
4. Danach misst Claude Speicher, Kurztests und den härtesten Fall an einem eigenen Test-Slot (BP, Resonance 100, Saturation 100, Feedback 110). Manfreds Preset bleibt unverändert.

## 3. Letzte Testergebnisse
- Mac-Tests (b4): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden.
- Review: „Halten“ (b3) unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext getauscht).
- CPU am NT (b3, Manfreds Preset): Slot 16 %, Kerne 16 % / 19 % (Manfred las 16,3 % / 16,8 % ab). Grenze 35 %.
- Speicher (b3, 16 Sekunden): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte.
- NT-Kurztest: für b3/b4 noch nicht gelaufen.
- Härtester Fall: noch nicht gemessen.

## 4. Nächster Schritt laut Bauplan
- Erst Schritt 2 abschließen: b4 installieren, Speicher, Kurztests und härtesten Fall messen.
- Dazwischen: Manfreds Wunsch „Clock-Ausfall“ (nicht im Bauplan, eigene Aufgabe).
- Danach Schritt 3 im Bauplan (`docs/PLAN_v0.2.md`): **Plate Reverb** mit Wash-Rückführung.
