# Änderungen

## 0.1.1 (Oktober 2026, aus ChatGPT übernommen)
- API13-Build, läuft auf Firmware 1.19.0.
- 25.11.2026: Am Gerät getestet – Audio, Delay, Ping-Pong, externe Clock (Pam's ×4), Record, Freeze, Reverse, Speed 50 %, Overdub. CPU 13 %.
- Preset „Dub Deepchord“ auf der SD-Karte gespeichert.

## 0.2 (in Arbeit)
- Siehe `docs/PLAN_v0.2.md`.
- 25.11.2026, Schritt 1: Das Plugin wird jetzt gegen die offizielle Schnittstelle für Firmware 1.19.0 gebaut (API 14). Es lädt damit nur noch ab Firmware 1.19.0. Am Klang ist nichts geändert; im fertigen Plugin hat sich nur die Versionszahl geändert (13 wird 14).
- Geprüft auf dem Mac: Bau ohne Warnungen, Objektprüfung, alle Tests inklusive 20-Minuten-Dauerlauf, unabhängige Code-Prüfung. Falsche Schnittstellen-Dateien (zu alt, zu neu) werden beim Bauen abgelehnt.
- 25.11.2026, Kurztest am NT bestanden: Das neue Plugin ist auf der SD-Karte installiert (ersetzt 0.1.1), lädt ohne Fehler, hat 34 Regler (33 eigene plus „Bypass“ vom NT) und braucht 13 % CPU, mit 8 und mit 32 Sekunden Loop-Speicher. Es wurde nichts gespeichert.
- Dafür nötig war eine Freigabe in nt_helper: Sprechblase → Zahnrad → „Allowed File Roots“, Projektordner eintragen und in der Zeile „MCP“ das Häkchen „Read“ setzen.
- 25.11.2026, **Schritt 1 am Gerät bestätigt:** Manfred hat am NT geladen und gehört. Die neue Datei (`NT_Dub_Machine.o`, 14.652 Byte) lädt, die Dub Machine klingt wie vorher. Der Speicherbedarf am Gerät wurde nicht gemessen.
- Das Test-Preset heißt ab jetzt „Dub Machine Test“ (nie überschreiben). „Dub Deepchord“ ist veraltet. Während einer Plugin-Installation darf kein Preset geladen werden: Vermutlich war das Preset deshalb zwischendurch leer.
- Entscheidungen von Manfred für Schritt 2 stehen in `docs/design/step1-2.md` (unter anderem: neue Instanzen starten künftig mit 16 Sekunden Loop-Speicher, 32 bleibt wählbar).
- 25.11.2026: Neue Instanzen starten jetzt mit 16 Sekunden Loop-Speicher statt 32 (bei 48 kHz etwa 8,4 MB statt 14,6 MB, damit unter der 12-MB-Regel). 32 Sekunden bleiben wählbar. Auf dem Mac gebaut und getestet. Am 25.11.2026 auf dem NT installiert und Kurztest bestanden (34 Regler, 13 % CPU mit Startwert, 8 und 32 Sekunden; nichts gespeichert). Noch offen: am NT ablesen, dass beim Hinzufügen „Loop seconds“ auf 16 steht; der Speicherbedarf ließ sich nicht messen. Folge: Mit 16 Sekunden wird ein Loop gekürzt, der länger als 16 Sekunden wäre (zum Beispiel 4 Takte unter 60 BPM). Das Display zeigt dann „LOOP LENGTH LIMITED“.
