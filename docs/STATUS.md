# Stand NT Dub Machine

Zuletzt geändert: 25.11.2026 (Manfred hat b6 freigegeben; Installation wartet, weil der NT nt_helper nicht antwortet)

## 1. Stand jetzt
- Schritt 2 mit „Halten“ ist gehört, gemessen und damit am Gerät abgeschlossen (bis auf die zwei kleinen Punkte unten).
- **Auf dem NT läuft b5** („NT DUB MACHINE 0.2 b5“, 18.892 Byte, installiert 25.11.2026, von Manfred am Display abgelesen): ohne Clock weiterlaufen, Display „EXT LOST“. **Hörtest von Manfred bestanden.**
- **b6 (Schritt 3: Plate Reverb mit Wash) ist am Mac fertig** (26.676 Byte): gebaut, getestet, unabhängig geprüft. Vier neue Regler: SPACE, Reverb decay, Damping, Wash. Alte Presets klingen exakt gleich. **Manfred hat die Installation freigegeben** (Startwerte: Wash sanft, Echos treten bei SPACE 100 zurück; er entscheidet beides beim Hörtest am NT). **Noch nicht installiert:** Der NT antwortet nt_helper nicht (Zeitüberschreitung beim Lesen der Karte).

## 2. Wartet auf Manfred
0. **USB-Kabel am NT neu einstecken und in nt_helper neu verbinden** (nt_helper dabei nicht beenden), dann Bescheid geben. Danach wird b6 installiert. Kein Preset laden, solange die Installation läuft.
1. Nach der Installation: NT aus- und einschalten, „NT DUB MACHINE 0.2 b6“ ablesen, „Dub Machine Test“ laden (soll klingen wie vorher), dann SPACE 60 und Wash 50: CPU ablesen. Hörtest: Wash sanft genug oder kräftiger? Echos bei SPACE 100 zurück oder gleich laut? Die jeweils andere Art braucht eine neue Fassung (b7). Nichts speichern.
2. Entscheiden: Soll der Kurztest mit 16 und 32 Sekunden Loop-Speicher noch laufen? Dafür müsste am NT kurz ein leeres Preset geladen sein (nichts speichern). Nicht dringend.
3. Freiwillig: härtesten Fall im eigenen Preset ablesen (Filter type BP, Resonance 100, Saturation 100, Feedback 110; danach zurück auf Soft, 0, 0, 70; nichts speichern).

## 3. Letzte Testergebnisse
- Mac-Tests (b6): alle grün (`sh Tests/run.sh`), Objektprüfung bestanden. Review b6: drei Funde, alle behoben und mit Test belegt. Hall-CPU geschätzt 6,5 Punkte (6 bis 8), noch nicht am NT gemessen.
- Review: „Halten“ unabhängig geprüft, kein schwerer Fehler. b4 ohne eigenes Review (nur Anzeigetext).
- CPU am NT, Manfreds Preset: Slot 16 bis 19 % (Grenze 35 %), Kerne bis 19 % / 22 %.
- NT-Kurztest (Test-Slot, 8 Sekunden, Standardwerte): bestanden, 38 Regler, Slot 15 %.
- Härtester Fall (Test-Slot: BP, Resonance 100, Saturation 100, Feedback 110): Slot 17 %. Auf Manfreds Preset geschätzt etwa 21 %.
- Speicher (16 Sekunden): DRAM 8.448.016 Byte (Grenze 12 MB), SRAM 3.936 Byte.
- Kurztest b5 vor dem Neustart (vorläufig): 8 Sekunden bestanden, Slot 15 %; 16 und 32 Sekunden nicht möglich, weil „Dub Machine Test“ statt „Init“ geladen war.
- Offen: Kurztest mit 16 und 32 Sekunden; warum der Slot mal 16 %, mal 19 % zeigt.

## 4. Nächster Schritt laut Bauplan
- b6 (Hall) auf dem NT installieren, sobald er wieder antwortet; dann messen und hören. Danach Schritt 4 im Bauplan (`docs/PLAN_v0.2.md`): **EVOLVE**.
