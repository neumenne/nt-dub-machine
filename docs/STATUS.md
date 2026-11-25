# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026, 19:30 (b6 liegt auf dem NT; wartet auf Aus-/Einschalten und Manfreds Hörtest)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **b6 (Schritt 3: Plate Reverb mit Wash) liegt seit 25.11.2026, etwa 19:25 Uhr, auf dem NT** (`NT_Dub_Machine.o`, 26.676 Byte, Freigabe von Manfred). Vier neue Regler: SPACE, Reverb decay, Damping, Wash. Startwerte wie gewünscht: Wash sanft, Echos treten bei SPACE 100 zurück.
- **Der NT muss noch aus- und eingeschaltet werden.** Erst danach gilt b6 als laufend; vorher lief b5 („NT DUB MACHINE 0.2 b5“).

## 2. Wartet auf Manfred
0. **NT aus- und einschalten.** Danach erste Displayzeile ablesen: „NT DUB MACHINE 0.2 b6“. Wenn der NT nt_helper nicht antwortet: USB neu einstecken, in nt_helper neu verbinden (nt_helper nicht beenden).
1. „Dub Machine Test“ laden: soll klingen wie vorher (SPACE 0, Wash 0). Dann SPACE 60 und Wash 50 einstellen und die CPU ablesen (erwartet etwa 6 bis 8 Punkte mehr). Hörtest: Hall groß und dunkel genug? Wash sanft genug oder kräftiger? Echos bei SPACE 100 zurück oder gleich laut? Die jeweils andere Art braucht eine neue Fassung (b7). **Nichts speichern.**
2. Freiwillig: härtesten Fall im eigenen Preset ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern).

## 3. Letzte Testergebnisse
- Mac-Tests (b6): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b6: drei Funde, alle behoben und mit Test belegt. Hall-CPU geschätzt 6,5 Punkte (6 bis 8), noch nicht am NT gemessen.
- **NT-Kurztest b6 (leeres Preset „Init“, Standardwerte, Hall aus): 8, 16 und 32 Sekunden bestanden.** Jeweils 42 Regler (41 + Bypass), Slot 16 % (bei 32 Sekunden 16 bis 17 %), Kern 19 %. Test-Slot jedes Mal entfernt, nichts gespeichert. Vorläufig, weil vor dem Aus-/Einschalten gemessen.
- Review: „Halten“ unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext).
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden, mit b5 gemessen): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte. Für b6 berechnet: DRAM 8.537.168 Byte, am NT noch nicht gemessen.
- Offen: CPU mit Hall und Speicher von b6 am NT; warum der Slot mal 16 %, mal 19 % zeigt.

## 4. Nächster Schritt laut Bauplan
- b6 (Hall) nach dem Aus-/Einschalten am NT messen und hören; nach Manfreds Urteil gegebenenfalls b7. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
