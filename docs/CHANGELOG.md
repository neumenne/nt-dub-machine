# Änderungen

## 0.1.1 (Oktober 2026, aus ChatGPT übernommen)
- API13-Build, läuft auf Firmware 1.19.0.
- 25.11.2026: Am Gerät getestet – Audio, Delay, Ping-Pong, externe Clock (Pam's ×4), Record, Freeze, Reverse, Speed 50 %, Overdub. CPU 13 %.
- Preset „Dub Deepchord“ auf der SD-Karte gespeichert.

## 0.2 (in Arbeit)
- Siehe `docs/PLAN_v0.2.md`.
- 25.11.2026, Schritt 1: Das Plugin wird jetzt gegen die offizielle Schnittstelle für Firmware 1.19.0 gebaut (API 14). Es lädt damit nur noch ab Firmware 1.19.0. Am Klang ist nichts geändert; im fertigen Plugin hat sich nur die Versionszahl geändert (13 wird 14).
- Geprüft auf dem Mac: Bau ohne Warnungen, Objektprüfung, alle Tests inklusive 20-Minuten-Dauerlauf, unabhängige Code-Prüfung. Falsche Schnittstellen-Dateien (zu alt, zu neu) werden beim Bauen abgelehnt.
- Noch offen: Kurztest am NT. Er wurde am 25.11.2026 vor der Installation abgebrochen, weil nt_helper keinen Ordner freigegeben hatte und einen anderen Stand zeigte als das Display des NT. Auf der SD-Karte liegt deshalb weiter 0.1.1.
- Entscheidungen von Manfred für Schritt 2 stehen in `docs/design/step1-2.md` (unter anderem: neue Instanzen starten künftig mit 16 Sekunden Loop-Speicher, 32 bleibt wählbar).
