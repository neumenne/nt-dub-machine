# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (nach Commit „STATUS.md eingeführt“)

## 1. Stand jetzt
- Schritt 2 mit „Halten über 100 % Feedback“ ist fertig und von Manfred am NT gehört: Soft und BP halten bei Feedback 110.
- **Auf dem NT läuft: Fassung b3** (Display zeigt noch „0.2 dev“), 18.716 Byte, installiert am 25.11.2026 um 14:00 Uhr, aktiv seit dem Aus- und Einschalten des NT.
- In Arbeit: eigene Aufgabe „Clock-Ausfall“ (ohne Clock weiterlaufen, Display „EXT LOST“), dort entsteht zuerst ein Plan für Manfred.

## 2. Wartet auf Manfred
1. **Verbindung Claude ↔ nt_helper herstellen.** nt_helper wurde neu gestartet, dadurch ist die Leitung dieser Claude-Sitzung tot („Upstream session is not connected“). In der Claude-App `/mcp` tippen und bei „nt_helper“ auf „Reconnect“ drücken; nt_helper dabei nicht beenden. Hilft das nicht: neue Claude-Sitzung starten, während nt_helper läuft.
2. Danach installiert Claude **b4** (Freigabe vom 25.11.2026 liegt vor; `Build/b4/NT_Dub_Machine.o`, 18.716 Byte, sha256 `f85ccf51…`).
3. Nach der Installation: NT aus- und einschalten, „Dub Machine Test“ laden, erste Displayzeile ablesen (soll „NT DUB MACHINE 0.2 b4“ zeigen), NT in nt_helper neu verbinden **ohne nt_helper neu zu starten**.
4. Härtester Fall: Manfred hat erlaubt, dass Claude ihn an einem eigenen Test-Slot misst (BP, Resonance 100, Saturation 100, Feedback 110). Sein Preset bleibt unverändert.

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
