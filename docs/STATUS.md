# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (nach Commit „STATUS.md eingeführt“)

## 1. Stand jetzt
- Schritt 2 mit „Halten über 100 % Feedback“ ist fertig und von Manfred am NT gehört: Soft und BP halten bei Feedback 110.
- **Auf dem NT läuft: Fassung b3** (Display zeigt noch „0.2 dev“), 18.716 Byte, installiert am 25.11.2026 um 14:00 Uhr, aktiv seit dem Aus- und Einschalten des NT.
- In Arbeit: eigene Aufgabe „Clock-Ausfall“ (ohne Clock weiterlaufen, Display „EXT LOST“), dort entsteht zuerst ein Plan für Manfred.

## 2. Wartet auf Manfred
1. **Freigabe für Fassung b4** (zeigt „NT DUB MACHINE 0.2 b4“ im Display, Klang unverändert): Ja oder Nein. Datei `Build/b4/NT_Dub_Machine.o`, 18.716 Byte.
2. Nach einer Installation: NT aus- und einschalten, „Dub Machine Test“ laden, erste Displayzeile ablesen.
3. **NT in nt_helper neu verbinden, ohne nt_helper zu beenden.** Sonst kann Claude nicht messen.
4. **Härtester Fall:** entweder selbst einstellen und Slot-CPU ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern), oder Claude erlauben, das an einem eigenen Test-Slot zu tun.

## 3. Letzte Testergebnisse
- Mac-Tests (b4): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden.
- Review: „Halten“ (b3) unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext getauscht).
- CPU am NT (b3, von Manfred abgelesen, normale Einstellung): Slot 16,3 %, gesamt 16,8 %. Grenze 35 %.
- Speicher (b3): noch nicht gemessen. Erwartet 8.448.016 Byte DRAM bei 16 Sekunden.
- NT-Kurztest (b3/b4): noch nicht gelaufen. Die Werte von vor dem Neustart (18 % CPU, Kurztest mit 8 Sekunden) gehören zur älteren Fassung.
- Härtester Fall: nicht gemessen.

## 4. Nächster Schritt laut Bauplan
- Erst Schritt 2 abschließen: b4 installieren, Speicher, Kurztests und härtesten Fall messen.
- Dazwischen: Manfreds Wunsch „Clock-Ausfall“ (nicht im Bauplan, eigene Aufgabe).
- Danach Schritt 3 im Bauplan (`docs/PLAN_v0.2.md`): **Plate Reverb** mit Wash-Rückführung.
