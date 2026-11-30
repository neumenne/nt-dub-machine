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

### Schritt 2 (25.11.2026): Filter, TONE, Sättigung, Feedback bis 110 %, Begrenzer
Auf dem Mac gebaut, getestet und unabhängig geprüft. **Noch nicht auf dem NT installiert.**

Neu für dich:
- **Vier neue Regler**, hinten angehängt: TONE (Seite Performance), Filter type, Resonance, Saturation (Seite Dub Delay). Zusammen mit dem „Bypass“ des NT zeigt nt_helper jetzt 38 Regler.
- **TONE** (-100 bis +100): macht die Echos dunkler oder heller. 0 ist neutral.
- **Filter type**: Soft (wie bisher, Startwert), LP, BP, HP. Bei LP, BP und HP ist schon das erste Echo gefiltert.
- **Resonance**: lässt die Echos an der Filterkante singen. Wirkt nur bei LP, BP und HP.
- **Saturation**: macht jede Wiederholung wärmer und dichter. Höhere Werte machen die Echos leiser, nicht lauter.
- **Feedback geht jetzt bis 110 %** (vorher 94). Werte bis 94 bedeuten dasselbe wie bisher. Über 100 % klingt das Echo nicht mehr aus, sondern hält eine feste Lautstärke.
- **Begrenzer am Ausgang**: hält alles bei ±5 Volt. Unter 5 Volt greift er nie ein. Wenn er arbeitet, steht „LIM“ im Display.
- Das Display zeigt „NT DUB MACHINE 0.2 dev“.
- **Alte Presets**: Die ersten 33 Regler sind unverändert. Mit den Startwerten der neuen Regler ist der Klang im Mess-Vergleich exakt gleich wie 0.1.1 (Abweichung 0 bei 44,1, 48 und 96 kHz).

Gemessen (Mac):
- Feedback 110 %, eingeschwungene Lautstärke im Echo: etwa 2,7 bis 3,2 Volt ohne Sättigung, 1,2 bis 1,4 Volt bei Saturation 50, etwa 0,5 Volt bei Saturation 100. Kein Hochschaukeln, auch nicht im 20-Minuten-Lauf.
- Feedback von 110 zurück auf 90: Das Echo fällt in 6 bis 8 Sekunden um 20 dB.
- Begrenzer: Ein 7-Volt-Akkord wird bei MIX 40 um höchstens 1,6 dB leiser gemacht, ein 10-Volt-Akkord um höchstens 4,1 dB.
- Umschalten der Filterart, Drehen an TONE, Resonance, Saturation und Feedback: keine Knackser gemessen.

Anders als im Plan erwartet (bitte beim Hören beurteilen):
- **110 % hält nicht in jeder Einstellung.** Bei „Soft“ stirbt das Echo trotz 110 %, wenn TONE ganz links oder ganz rechts steht oder Lowpass und Highpass nah beieinander liegen (Highpass über etwa einem Zehntel von Lowpass). Bei LP stirbt es bei TONE +100. BP hält immer.
- **Das Anschwellen dauert länger als geplant**: je nach Filterart 10 bis 30 Sekunden bis fast zur Endlautstärke, nicht 20 bis 25 Wiederholungen. Die Lautstärke sinkt zuerst kurz und schwillt dann an.
- **Bei hoher Resonance wird aus der Fläche bei 110 % ein Ton** an der Filterkante (bei HP mit sehr tiefem Highpass ein tiefer Dauerton, Vorsicht bei Lautsprechern).
- **Schnelle Tempo- oder Teilungswechsel** lassen die Fläche bei 110 % absterben.
- **Rechenlast** ist nur geschätzt: etwa 14,5 bis 16 %, im ungünstigsten Fall bis 19 % (0.1.1: 13 %, Grenze 35 %). Der Wert im Plan (16,5 %) kann überschritten werden; das zeigt erst die Messung am NT.
- **Begrenzer bei sehr lauten, harten Anschlägen über 5 Volt auf nur einem Kanal**: Der andere Kanal kann dabei hörbar knacken, weil beide Kanäle gemeinsam geregelt werden. Unter 5 Volt passiert das nie.

Behobene Fehler:
- **Fehler aus 0.1.1 gefunden und behoben**: Das Echo las ein paar Mal pro halber Stunde knapp über das Ende seines Speichers hinaus. Meist unhörbar, aber unzulässig. Ein eigener Test sichert das jetzt ab.
- Ausklingende Echos enden jetzt in echter Stille (keine winzigen Restwerte mehr im Speicher und in den Filtern).

Tests: `sh Tests/run.sh` läuft etwa 45 Sekunden und enthält jetzt den Vergleich mit einer eingefrorenen Kopie von 0.1.1 (`Tests/ref011`), Filterkurven, Sättigung, Feedback 110 %, Begrenzer und Dauerläufe im ungünstigsten Fall. Hörbeispiele: `sh Tests/render.sh` schreibt 24 WAV-Dateien nach `Tests/out/`.

Noch offen:
- Installation und Test am NT mit dem Preset „Dub Machine Test“ (erst nach Manfreds Okay).
- Am NT prüfen: Lädt ein altes Preset mit den vier zusätzlichen Reglern? Wie hoch ist die CPU-Last wirklich (Normalfall und mit BP, Resonance 100, Saturation 100, Feedback 110)?
- Hörfragen: Ist die maximale Sättigung stark genug? Stimmt die Lautstärke bei Feedback 110? Soll 110 % in jeder Einstellung halten?

Nachtrag 25.11.2026, Installation von Schritt 2 am NT:
- Die neue Datei liegt auf der SD-Karte (`NT_Dub_Machine.o`, 18.492 Byte, von nt_helper geprüft). **Im geladenen Preset läuft aber noch die alte Fassung aus dem Arbeitsspeicher** (34 statt 38 Regler). nt_helper hat das Preset bei der Installation nicht neu geladen. Die neue Fassung wird erst aktiv, wenn Manfred „Dub Machine Test“ von Hand neu lädt oder den NT aus- und einschaltet. Bis dahin sind Preset-Laden, CPU und Kurztest der neuen Fassung offen.
- Erstmals gemessen (alte Fassung, 16 Sekunden Loop-Speicher, 48 kHz): 8.448.016 Byte DRAM, wie berechnet und unter der 12-MB-Regel. CPU des Slots 12 bis 13 %.
- Das Preset „Dub Machine Test“ ist unverändert, es wurde nichts gespeichert.
- Hörtest der WAV-Beispiele durch Manfred: Bei Feedback 110 % mit BP wird die Fläche nach etwa 13 Sekunden schrill. Messung: Vom Akkord bleibt ein einzelner Ton bei etwa 660 Hz übrig, der immer lauter wird. Das muss geändert werden, bevor Feedback über 100 % so bleibt.
- Die Arbeitskopien der Test-Agenten unter `.claude/worktrees` sind entfernt. Das GitHub-Repo steht auf privat (von Manfred geprüft).

Nachtrag 25.11.2026, zweiter Versuch am NT und Hörbeispiel „Halten“:
- Der NT meldet weiterhin 34 Regler, also die alte Fassung. Das Neuladen des Presets hat nicht gereicht (oder nt_helper zeigt alte Daten). Nächster Schritt: NT ganz aus- und einschalten, nt_helper neu verbinden, dann Test wiederholen. Es wurde nichts verändert und nichts gespeichert.
- Manfred hat sich für Weg 1 entschieden: Über 100 % Feedback soll das Echo **halten** statt sich aufzuschaukeln. Als Hörbeispiel gebaut, **nicht im Plugin**: `Tests/out/07_…` bis `10_hold_…wav`; die Änderung dazu steht in `docs/design/step2-hold-prototype.diff`.
- Messung am Hörbeispiel: Der Akkord bleibt ein Akkord (kein einzelner Ton mehr), nichts wird lauter. Die Fläche ist deutlich leiser als vorher, weil sie nur hält, was das Echo gerade hat (mit DUB DELAY 45 und MIX 40 etwa 0,03 Volt gegenüber 0,36 Volt vorher), und sie wird über eine Minute langsam etwas leiser. Zwischenwerte (103 %, 105 %) klingen sehr lange aus, halten aber nicht.

Nachtrag 25.11.2026, Schritt 2 läuft am NT, „Halten“ ist eingebaut:
- **Schritt 2 läuft am NT.** Nach dem Neustart des NT musste nt_helper neu gestartet und neu verbunden werden; danach wurde „Dub Machine Test“ über den Datei-Browser von nt_helper geladen (auf Manfreds Wunsch). **Das alte Preset lädt mit der neuen Fassung sauber:** alle bisherigen Werte sind unverändert, TONE steht auf 0, Filter type auf Soft, Resonance und Saturation auf 0, Feedback zeigt den neuen Bereich bis 110. Nichts gespeichert.
- Noch nicht abgelesen: CPU-Last und Speicher der neuen Fassung am NT (die Abfrage über den MCP-Dienst war nach dem Neustart von nt_helper in dieser Sitzung getrennt). Auffällig: nt_helper zeigte schon beim leeren Preset etwa 18 % und 20 % auf den beiden Kernen statt vorher 0 % und 3 %. Ursache unbekannt, muss nachgemessen werden.
- **„Halten über 100 %“ ist jetzt im Plugin** (am Mac, noch nicht auf dem NT): Über 100 % bleibt die Verstärkung im Echo bei genau 1, und das Echo wird immer weniger nachgefiltert; bei 110 % gar nicht mehr. Ergebnis laut Messung: In jeder Filterart und bei jeder TONE-Stellung bleibt das Echo bei 110 % stehen, der Akkord bleibt ein Akkord (alle vier Töne nach einer Minute noch im gleichen Verhältnis), nichts wird lauter. Leise Flächen behalten nach einer Minute mindestens 71 % ihrer Lautstärke; sehr laute werden schneller leiser. Ein Gleichanteil kann sich nicht aufstauen.
- Damit erledigt: „110 % hält nicht in jeder Einstellung“, „Anschwellen dauert lange“ und „aus der Fläche wird ein Ton“ aus der Liste oben gibt es so nicht mehr. Neu: Die gehaltene Fläche ist so laut, wie das Echo gerade war, nicht lauter.
- Beim schnellen Drehen an Feedback über die 100 % hinweg gab es zuerst einen kleinen Knick im Signal; er ist behoben und per Test abgesichert.
- Die Hörbeispiele `04_…` und `05_…` in `Tests/out` sind jetzt mit der eingebauten Fassung neu erzeugt; `07_…` bis `10_hold_…` stammen noch vom Entwurf und klingen praktisch gleich.

Nachtrag 25.11.2026, unabhängige Prüfung von „Halten“:
- Kein schwerer Fehler. Ein Fund ist behoben: Wurde das Halten verlassen und später wieder eingeschaltet, konnte ein dumpfer, sehr tiefer Rumms entstehen. Dazu gibt es jetzt einen Test.
- Bestätigt: Nichts im Echo hat mehr eine Verstärkung über 1, auch nicht zwischen 100 und 110 % und bei voller Resonanz. Ein neuer Test würde es sofort merken, wenn das Aufschaukeln zurückkäme.
- Gut zu wissen: **Beim Halten werden die Höhen langsam dunkler**, wie bei einer Bandschleife. Gemessen bei 100 ms Echozeit nach 20 Sekunden: 330 Hz -0,6 dB, 1 kHz -2,8 dB, 2 kHz -10,8 dB. Bei punktierten Achteln mit 120 BPM dauert dasselbe etwa viermal so lange. Sehr tiefe Töne (unter 40 Hz) werden ebenfalls langsam leiser.
- Gut zu wissen: **Bei 110 % mit weiterlaufender Musik** wird jede neue Note auf die gehaltene Fläche gelegt. Das füllt sich bis zur Sättigung und wird dann laut und dreckig, bis die Musik aufhört oder Feedback unter 100 % geht.


Nachtrag 25.11.2026, „Halten“ ist am NT installiert, erste Messwerte:
- **Die Fassung mit „Halten“ liegt auf dem NT** (`NT_Dub_Machine.o`, 18.716 Byte, vorher 18.492; von nt_helper geprüft, der NT erkennt `NDb1`). Manfred hat danach „Dub Machine Test“ neu geladen. Das Preset ist unverändert: ein Slot, 38 Regler (37 eigene + „Bypass“ des NT), alle Werte wie vor der Installation, Loop-Speicher 16 Sekunden. Nichts gespeichert.
- **Nicht direkt beweisbar:** ob im Slot wirklich die neue Fassung rechnet. Alte und neue Fassung melden dieselben 38 Regler und dieselben Messwerte. Dafür spricht: Datei auf der Karte ist die neue, Preset wurde danach neu geladen. Sicher zeigt es erst der Hörtest (Feedback 110 % hält statt sich aufzuschaukeln).
- **Erste Messung von Schritt 2 ohne „Halten“** (vor der Installation, Manfreds Preset, 48 kHz, 24 Frames): Slot 18 % CPU, Kerne 18 % und 22 %; DRAM 8.448.016 Byte (wie berechnet), SRAM 3.920 Byte, DTC 80 Byte, ITC 0.
- **Mit „Halten“** (nach dem Neuladen, gleiches Preset): Slot 18 % CPU, Kerne 18 % und 21 %; Speicher Byte für Byte gleich. „Halten“ kostet also messbar nichts. Gegenüber 0.1.1 (12 bis 13 %) sind es etwa 5 Punkte mehr, weit unter der Grenze von 35 %. Die Schätzung (14,5 bis 16 %) war etwas zu niedrig.
- Damit geklärt (vermutlich): Die „18 % und 20 % beim leeren Preset“ von vorhin entsprechen genau dem Wert mit geladener Dub Machine. nt_helper hat damals wohl alte Daten gezeigt.
- **Kurztest (`smoke_test_plugin`, zweiter Slot neben Manfreds Preset, danach wieder entfernt):**
  - Loop-Speicher 8 Sekunden: **bestanden.** 38 Regler, Slot-CPU 15 % / 15 % / 15 % (Grenze 25 %), Kern-Spitze 38 % mit zwei Dub Machines gleichzeitig. Test-Slot entfernt, Ausgangszustand bestätigt.
  - Standard (16 Sekunden) und 32 Sekunden: **nicht ausgeführt, der NT hat den zweiten Slot nicht angelegt** (`add_failed`, „The slot count did not increase“). Nichts wurde verändert. Wahrscheinlicher Grund: zu wenig freier Speicher neben dem geladenen Preset (frei 8.329.200 Byte, eine zweite Dub Machine mit 16 Sekunden braucht 8.448.016). Das ist eine Vermutung, der NT nennt keinen Grund. Diese beiden Tests müssten auf einem leeren Preset wiederholt werden; ob 32 Sekunden überhaupt in die 16 MB des NT passen, ist offen.
- Auffällig: Die allererste Abfrage des Plugin-Ordners vor der Installation kam einmal verstümmelt zurück (mehrere Abfragen gleichzeitig gesendet); drei Wiederholungen und alle späteren waren sauber. Ursache nicht geklärt. Seitdem nur noch eine Abfrage nach der anderen.
- Noch offen: Manfreds Hörtest und die CPU im ungünstigsten Fall (BP, Resonance 100, Saturation 100, Feedback 110), am NT abgelesen.

Nachtrag 25.11.2026, Manfreds Hörtest am NT nach der Installation von „Halten“:
- Feedback 110 mit Filter „Soft“: Die Fläche hält endlos, wird nicht lauter und stirbt nicht ab. Bestanden, klingt gut.
- **Filter BP, Feedback 110, Resonance 0, Saturation 0: wird schnell zu einem schrillen, pfeifenden Ton statt Akkord. Nicht bestanden.** Quelle: Akkord vom OP-1 Field.
- CPU am NT abgelesen: Slot 15 %, gesamt 17,5 % (normale Einstellung). Härtester Fall wegen des Pfeifens nicht gemessen.
- **Verdacht zur Ursache (noch nicht bestätigt): Im Slot läuft noch die alte Fassung ohne „Halten“.** Das Pfeifen ist genau das Verhalten der alten Fassung, und die neue besteht am Mac den Test „BP bei 110 bleibt ein Akkord“. Beim letzten Mal hat das Neuladen des Presets auch nicht gereicht, erst das Aus- und Einschalten des NT (siehe oben). Der bestandene Kurztest mit 8 Sekunden lief dann vermutlich ebenfalls mit der alten Fassung. Nächster Schritt: NT aus- und einschalten, „Dub Machine Test“ laden, BP mit 110 noch einmal hören. Pfeift es dann immer noch, liegt der Fehler im Plugin und wird am Mac mit einem OP-1-ähnlichen Akkord nachgestellt.
- Lehre: Der NT braucht nach einer Installation offenbar einen Neustart, damit die neue Fassung rechnet. Mit den Werkzeugen lässt sich nicht erkennen, welche Fassung läuft. Vorschlag: eine kleine Versionsangabe im Display der Dub Machine.
- **Neuer Fund:** Ohne Clock am Clock-Eingang (Pam's aus) gibt die Dub Machine gar kein Echo aus (Display „EXT WAIT“). **Wunsch von Manfred:** Kommt länger als etwa 2 Sekunden keine Clock, mit dem zuletzt bekannten bzw. dem internen Tempo weiterlaufen und im Display „EXT LOST“ zeigen. Noch nicht geplant und nicht gebaut.
- Preset „Dub Machine Test“ steht wieder auf Feedback 70 und Filter Soft; nichts gespeichert.

Nachtrag 25.11.2026, „Halten“ läuft am NT, BP bei 110 % hält:
- **Bestätigt durch Manfred:** Nach dem Aus- und Einschalten des NT und dem Laden von „Dub Machine Test“ hält BP bei Feedback 110 den Akkord, kein Pfeifen mehr. Das Pfeifen kam also von der **alten Fassung**, die nach der Installation trotz neu geladenem Preset weiterlief. Am Plugin war kein Fehler, am Code wurde nichts geändert.
- **Feste Regel daraus:** Nach jeder Installation den NT aus- und einschalten. Das Neuladen des Presets reicht nicht.
- Folge: Die Messwerte und der Kurztest (8 Sekunden) vom vorigen Nachtrag stammen sehr wahrscheinlich noch von der alten Fassung ohne „Halten“. Manfreds eigene Ablesung vor dem Neustart (Slot 15 %, gesamt 17,5 %) ebenfalls.
- Noch offen: CPU, Speicher und Kurztests der neuen Fassung. Nach dem Neustart des NT antwortet er nt_helper nicht mehr (CPU „could not retrieve“, Speicher Zeitüberschreitung; die Preset-Anzeige kommt aus dem Zwischenspeicher). nt_helper muss erst wieder mit dem NT verbunden werden. Außerdem offen: CPU im härtesten Fall (BP, Resonance 100, Saturation 100, Feedback 110), von Manfred abzulesen.

Nachtrag 25.11.2026, neue Fassung am NT bestätigt, Versionsangabe im Display:
- **Manfred bestätigt nach Aus- und Einschalten des NT:** Die neue Fassung läuft (38 Regler). BP bei Feedback 110 bleibt ein Akkord, kein Pfeifen. Halten mit Soft funktioniert. CPU am NT bei normaler Einstellung: **Slot 16,3 %, gesamt 16,8 %** (0.1.1: 12 bis 13 %, Grenze 35 %). Das ist die erste Messung der Fassung mit „Halten“.
- **Regel von Manfred:** Nach jeder Plugin-Installation muss der NT aus- und eingeschaltet werden. Preset neu laden reicht nicht.
- **Versionsangabe im Display (b4):** Die erste Zeile zeigt jetzt „NT DUB MACHINE 0.2 b4“ statt „0.2 dev“. Die Nummer hinter „b“ wird ab jetzt bei jeder Fassung erhöht, die auf den NT geht (`Source/Version.h`). So sieht man am Gerät sofort, welche Fassung rechnet. Am Klang ändert sich nichts. Gebaut, Objekt geprüft, Tests am Mac grün. Datei: `Plugin/NT_Dub_Machine.o` und als feste Kopie `Build/b4/NT_Dub_Machine.o`, wieder 18.716 Byte (zufällig gleich groß wie b3), sha256 `f85ccf51…`. **Noch nicht auf dem NT** (erst nach Manfreds Okay). Keine eigene Code-Prüfung durch einen zweiten Agenten, weil nur ein Anzeigetext getauscht wurde.
- Noch nicht gemessen: Speicher der neuen Fassung, Kurztests und die CPU im härtesten Fall. Der NT antwortet nt_helper seit dem Neustart nicht (CPU-Abfrage schlägt fehl); nt_helper muss neu mit dem NT verbunden werden. Der Kurztest von nt_helper kann außerdem keine Regler verstellen: Er misst eine frische Dub Machine mit Standardwerten, nicht den härtesten Fall.

Nachtrag 25.11.2026, b3 gemessen, b4 installiert:
- **Messung b3 („Halten“, nach dem Neustart des NT, Manfreds Preset, 16 Sekunden Loop-Speicher):** Slot 16 % CPU, Kerne 16 % und 19 %; DRAM 8.448.016 Byte (wie berechnet, unter 12 MB), SRAM 3.936 Byte, DTC 80 Byte, ITC 0. Passt zu Manfreds Ablesung (16,3 % / 16,8 %).
- **b4 liegt auf dem NT** (Freigabe von Manfred; 18.716 Byte, von nt_helper geprüft, Dateizeit 14:45 Uhr, `NDb1` erkannt). Preset „Dub Machine Test“ unverändert, nichts gespeichert. b4 rechnet erst nach dem Aus- und Einschalten des NT; dann zeigt die erste Displayzeile „NT DUB MACHINE 0.2 b4“.
- Technischer Hinweis: Nach einem Neustart von nt_helper bleibt die Verbindung der Claude-App zu nt_helper tot („Upstream session is not connected“), auch nach „Reconnect“. Der Dienst von nt_helper selbst antwortet aber. Diese Installation und Messung liefen deshalb über eine direkte Abfrage desselben Dienstes (`http://127.0.0.1:3847/mcp`) mit denselben Werkzeugen.

Nachtrag 25.11.2026, b4 läuft am NT, Kurztest und härtester Fall gemessen:
- **b4 läuft:** Nach dem Aus- und Einschalten zeigt der NT „NT DUB MACHINE 0.2 b4“ (von Manfred abgelesen). Die Versionsangabe erfüllt ihren Zweck.
- **Mit Manfreds Preset (16 Sekunden):** Slot 19 % CPU, Kerne 19 % und 21 bis 22 %; DRAM 8.448.016 Byte, SRAM 3.936 Byte, DTC 80, ITC 0. Kurz davor zeigte b3 mit demselben Preset 16 %. Am Code liegt das nicht (b4 unterscheidet sich nur im Anzeigetext); vermutlich hängt der Wert davon ab, was gerade läuft (Clock, Loop, Musik). Nicht geklärt.
- **Kurztest (eigener Test-Slot, 8 Sekunden, Standardwerte): bestanden.** 38 Regler, Slot-CPU fünfmal 15 %, Kern-Spitze 37 % bei zwei Dub Machines. Test-Slot entfernt.
- **Härtester Fall am eigenen Test-Slot** (mit Manfreds Erlaubnis; Filter type BP, Resonance 100, Saturation 100, Feedback 110, sonst Standardwerte, 8 Sekunden): **Slot 17 %**, sechsmal gleich. Das sind 2 Punkte mehr als derselbe Slot mit Standardwerten (15 %). Beide Dub Machines zusammen: Kerne 36 bis 37 % und 39 %. Grenze je Slot 35 %.
- Einschränkung: Der Test-Slot hatte Standardwerte, nicht Manfreds Einstellungen. Auf sein Preset übertragen wären es geschätzt etwa 21 % (19 + 2); das ist gerechnet, nicht gemessen.
- Danach: Test-Slot entfernt, Preset „Dub Machine Test“ hat wieder einen Slot, alle 38 Werte verglichen und unverändert, nichts gespeichert.
- Nicht gemessen: Kurztest mit 16 und 32 Sekunden (passt neben dem geladenen Preset nicht in den Speicher; ginge nur auf einem leeren Preset).
- **Hinweis von Manfred:** Nach dem Aus- und Einschalten des NT muss oft das USB-Kabel neu eingesteckt werden, sonst antwortet der NT nt_helper nicht.

Nachtrag 25.11.2026, Fassung b5: ohne Clock weiterlaufen ("EXT LOST"):
- **Manfreds Wunsch ist gebaut (Plan von ihm freigegeben), aber noch nicht auf dem NT.** Datei: `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b5/NT_Dub_Machine.o`, 18.892 Byte (b4: 18.716), sha256 `f248f490…`. Erste Displayzeile: „NT DUB MACHINE 0.2 b5“.
- **Ursache des alten Verhaltens:** Ohne Clock hielt die Dub Machine ihr Laufwerk an und drehte dabei den Weg vom Eingang zum Echo zu. Deshalb kam bei „EXT WAIT“ gar kein Echo.
- **Neu, Clock bleibt weg (Pam's gestoppt):** Die Dub Machine läuft ohne Lücke im zuletzt gemessenen Tempo weiter. 2 Sekunden nach dem letzten Impuls wechselt das Display von „EXT LOCK“ auf „EXT LOST“. Pam's stoppen hält die Dub Machine also nicht mehr an; dafür gibt es „Run“.
- **Neu, nie eine Clock da gewesen:** 2 Sekunden „EXT WAIT“ und still wie bisher, danach blendet sie weich ein und läuft mit dem BPM-Regler („EXT LOST“). Der BPM-Regler wirkt dann direkt.
- **Clock kommt zurück:** Der erste Impuls ist die neue Eins, ab dem zweiten steht „EXT LOCK“. Der Loop wird nicht angefasst, die Echozeit gleitet wie beim Drehen am BPM-Regler. Kein Knacken.
- **Reset (Regler und CV) und Run bei „EXT LOST“:** sofortiger Neustart im gleichen Tempo, ohne neue Wartezeit.
- Kein neuer Regler, alte Presets laden unverändert. Mit Clock und im internen Betrieb klingt alles wie vorher (Vergleich mit 0.1.1 weiter exakt 0 V Unterschied). Am Echo-Filter und Begrenzer wurde nichts geändert.
- **Tests am Mac grün** (`sh Tests/run.sh`), neu: Clock-Verlust bei 32 bis 96 kHz und 1/4/24 Impulsen pro Schlag, kein Loch (in 20-ms-Fenstern gemessen), kein Knack bei Rückkehr, einzelner Störimpuls, Reset/Run, langsamste Clock (40 BPM) löst keinen Fehlalarm aus. Objektprüfung bestanden.
- **Unabhängige Prüfung: kein schwerer Fehler.** Der Prüfer hat alt gegen neu mit Clock verglichen (bytegleich) und viele Sonderfälle durchgespielt. Bekannte Eigenheiten, bewusst so gelassen:
  - Reset oder Run aus/an in den 2 Sekunden **zwischen** letztem Impuls und „EXT LOST“: Die Dub Machine wird still und startet erst, wenn „EXT LOST“ erscheint (höchstens 2 Sekunden). Grund: Mit Clock wartet ein Reset schon immer auf den nächsten Impuls; das zu ändern würde den Betrieb mit Clock verändern.
  - Nach der Rückkehr der Clock steht bis zum zweiten Impuls kurz „EXT WAIT“, obwohl der Ton weiterläuft.
  - In den ersten 2 Sekunden „EXT WAIT“ zeigt die BPM-Zahl noch das alte Tempo, erst bei „EXT LOST“ den BPM-Regler.
  - Schon vorher so (nicht neu): Wird Pam's nur ganz kurz angehalten (bei 1 Impuls pro Schlag 0,25 bis 1,5 Sekunden Pause), hält die Dub Machine die Pause für ein neues, langsames Tempo, und die Echozeit jault einen Schlag lang. Eigener Punkt für später.
- Offen: Installation auf dem NT (nur mit Manfreds Okay), danach NT aus/an, „0.2 b5“ ablesen, Pam's stoppen und starten.

Nachtrag 25.11.2026, b5 liegt auf dem NT, Kurztest:
- **b5 ist installiert** (Freigabe von Manfred): `NT_Dub_Machine.o`, 18.892 Byte, von nt_helper geprüft, Karte danach gelesen (18.892 Byte, vorher b4 mit 18.716), `NDb1` erkannt. Nichts gespeichert. **b5 rechnet erst nach dem Aus- und Einschalten des NT**; bis dahin ist unklar, welche Fassung läuft, und die Messwerte unten sind nur vorläufig.
- Die Installation lief über die direkte Abfrage von nt_helper (die Verbindung der Claude-App war wieder tot, „Upstream session is not connected“).
- **Auffällig:** Vor der Installation meldete der NT das leere Preset „Init“ (keine Slots). Beim Kurztest direkt danach war „Dub Machine Test“ mit einem Slot geladen. nt_helper meldete bei der Installation „preset_reloaded: false“, und von hier aus wurde kein Preset geladen. Ursache ungeklärt.
- **Kurztest 8 Sekunden: bestanden** (zweiter Slot neben „Dub Machine Test“): 38 Regler, Slot-CPU fünfmal 15 % (Grenze 25 %), Kern-Spitze 36 %. Test-Slot entfernt, Ausgangszustand bestätigt.
- **Kurztest 16 und 32 Sekunden: nicht ausgeführt**, der NT hat den zweiten Slot nicht angelegt (`add_failed`), weil doch nicht das leere Preset geladen war. Frei waren 8.329.200 Byte, 16 Sekunden brauchen 8.448.016. Nichts wurde verändert.
- Danach gemessen (ein Slot, „Dub Machine Test“): Slot 16 % CPU, Kerne 16 % / 20 %; DRAM 8.448.016 Byte, SRAM 3.936 Byte, DTC 80, ITC 0.
- Offen: NT aus/an, „0.2 b5“ ablesen, Hörtest Clock-Ausfall; Kurztest 16 und 32 Sekunden auf wirklich leerem Preset.

Nachtrag 25.11.2026, b5 läuft am NT:
- **Von Manfred bestätigt:** Nach dem Aus- und Einschalten zeigt der NT „NT DUB MACHINE 0.2 b5“.
- CPU und Speicher von b5 noch nicht gemessen: Der NT antwortet nt_helper seit dem Neustart nicht (CPU „could not retrieve“, Speicher Zeitüberschreitung; die Preset-Anzeige kommt aus dem Zwischenspeicher). Dafür USB neu einstecken und in nt_helper neu verbinden.
- Offen: Manfreds Hörtest zum Clock-Ausfall; Kurztest mit 16 und 32 Sekunden auf leerem Preset.

Nachtrag 25.11.2026, Hörtest b5 bestanden:
- **Von Manfred am NT bestätigt:** Ohne Clock läuft das Echo weiter, das Display zeigt „EXT LOST“. Der Wunsch „Clock-Ausfall“ ist damit erledigt.
- Noch offen (nicht dringend): CPU und Speicher von b5 messen (NT muss dafür in nt_helper neu verbunden sein); Kurztest mit 16 und 32 Sekunden auf leerem Preset; späterer Punkt „ganz kurze Clock-Pause wird als langsames Tempo gelesen“.

Nachtrag 25.11.2026, Fassung b6: Schritt 3, Plate Reverb mit Wash (am Mac fertig, noch nicht auf dem NT):
- **Gebaut nach Manfreds freigegebenem Plan** (Entwurf vom `dsp-architect`, `docs/design/step3-reverb.md`). Seine Entscheidungen: Hall nur dunkel, zunächst vier Regler. Datei: `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b6/NT_Dub_Machine.o`, 26.676 Byte (b5: 18.892), sha256 `2985289d…`. Erste Displayzeile „NT DUB MACHINE 0.2 b6“.
- **Der Hall:** Platten-Hall hinter dem Echo, Eingang mono, Ausgang breit in Stereo. Immer dunkel: keine Höhen über etwa 9 kHz, Bässe unter 140 Hz bleiben draußen. Macht nach etwa 15 Millisekunden einen dichten Schleier, der Ausklang schwebt leicht.
- **Vier neue Regler, hinten angehängt (jetzt 41 + „Bypass“ = 42 am NT):** `SPACE` (Hallanteil, Seite Performance, Startwert 0 = Hall aus), `Reverb decay` (Länge; gemessen 1,6 / 4,7 / 14 / 60 Sekunden bei 0 / 30 / 60 / 100, Startwert 60), `Damping` (wie dunkel, Startwert 60), `Wash` (Hall zurück ins Echo, Startwert 0). Die letzten drei stehen auf der neuen Seite „Reverb“. Im Display steht „REV“, solange der Hall rechnet.
- **Alte Presets klingen exakt gleich:** Mit SPACE 0 und Wash 0 läuft der alte Rechenweg, der Vergleich mit 0.1.1 ergibt weiter 0 V Unterschied. Wird SPACE wieder auf 0 gedreht, blendet der Hall aus, wird geleert und schaltet ganz ab (kostet dann keine Rechenzeit); beim nächsten Aufdrehen startet er leer, ohne alten Hallrest.
- **Wash:** kann sich bei keiner Einstellung hochschaukeln (5 Minuten Stille je Einstellung und 20-Minuten-Dauertests). Dafür teilt er sich den Platz mit dem Feedback: Bei Wash 100 klingen Feedback 47 bis 90 gleich, bei Wash 50 der Bereich 72 bis 90. Zwischen Feedback 90 und 100 blendet Wash aus, beim Halten (über 100) ist er aus; Halten ist unverändert. In dieser sicheren Form ist Wash eher leise: ohne Hall verlängert er den Ausklang von etwa 1 auf 4 Sekunden, bei SPACE 60 geht er fast unter.
- **Rechenlast (Schätzung, am Mac hochgerechnet):** Hall kostet etwa 6,5 Punkte (6 bis 8), ganzes Plugin dann etwa 23 %. Manfreds Grenze für den Hall: 10 %. Erst der NT misst es wirklich. Unterwegs von geschätzt 10 auf 6,5 Punkte gedrückt (unter anderem ein unhörbar kleiner Ruhewert von 1e-18 V statt einer Prüfung bei jedem Schreiben; der Hall ruht deshalb nicht bei exakt null).
- **Speicher:** DRAM 8.537.168 Byte bei 16 Sekunden (89.168 mehr, Grenze 12 MB), SRAM der Dub Machine 976 statt 488 Byte.
- **Tests am Mac grün** (`sh Tests/run.sh`, neu `Tests/test_step3.cpp` vom `dsp-tester`): Ausklingzeiten, Dunkelheit, Dichte, Pegel, Grenzen, kein Aufschaukeln, kein Knacken beim Drehen und beim Ein-/Ausschalten, 32 bis 96 kHz, Zufalls-Dauertest. Objektprüfung bestanden, keine neuen Abhängigkeiten.
- **Fehler, die Tests und Prüfung gefunden haben, alle behoben und mit Test belegt:** (1) Der Hall schaltete nach SPACE > 0 nie mehr ganz ab und brachte beim Wiederaufdrehen den alten Ausklang zurück. (2) Winzige Restwerte im Denormal-Bereich am Hall-Ausgang bei kleinem SPACE und größeren Blöcken. (3) Bei einem sehr lauten Rechteck-Dauerton mit längstem Ausklang hielt der Hall das Signal für einen Defekt und leerte sich alle 30 Sekunden. (4) Rechenfehler beim Lesen mit unüblichen Abtastraten (z. B. 56 kHz; bei 32 bis 96 kHz nie aufgetreten). (5) Hartes Einsetzen des Halls beim Einschalten, jetzt weich.
- **Unabhängige Prüfung (`realtime-reviewer`):** kein Speicher-, Absturz- oder Preset-Risiko; Wash-Gesetz hält, was es verspricht.
- **Bekannte Eigenheiten:** Hall-Eingang ist mono (ein reines Seitensignal L = −R bekommt keinen Hall). Sehr helle Quellen können bei Damping 0 leise Spiegeltöne erzeugen (13 kHz erscheint bei 11 kHz, 14 dB leiser). Einzelne Dauertöne klingen bei sehr langem Ausklang je nach Tonhöhe unterschiedlich laut (typisch für eine Hallplatte). Der exakte Vergleich mit 0.1.1 läuft nur am Mac.
- **Zwei Geschmacksfragen offen, Hörbeispiele in `Tests/out/step3_*.wav`:** Wash sanft (gebaut) oder kräftig (5 bis 8 dB mehr, kann bei kurzem Echo und offenem Filter in einen lauten Dauerton laufen); bei SPACE 100 treten die Echos zurück (gebaut) oder bleiben gleich laut. Beides sind Schalter im Code, keine Regler.
- **Offen:** Manfreds Hörvergleich, sein Okay für den NT, dann CPU und Speicher am Gerät messen (SPACE 60 / Wash 50).

Nachtrag 25.11.2026, b6 liegt auf dem NT, Kurztest:
- **b6 ist installiert** (Freigabe von Manfred; Startwerte Wash sanft, Echos treten bei SPACE 100 zurück; beides entscheidet er beim Hörtest am NT): `NT_Dub_Machine.o`, 26.676 Byte, von nt_helper geprüft, Karte danach gelesen (26.676 Byte, vorher b5 mit 18.892), `NDb1` erkannt. Geladen war das leere Preset „Init“, vorher und nachher. Nichts gespeichert.
- Ein erster Versuch davor scheiterte, weil der NT nt_helper nicht antwortete; nach Manfreds Neustart von nt_helper und Claude ging es.
- **Kurztest 8, 16 und 32 Sekunden: alle bestanden** (Test-Slot auf dem leeren Preset, Standardwerte, also Hall aus): jeweils 42 Regler (41 + Bypass), Slot-CPU 16 % (bei 32 Sekunden 16 bis 17 %, Grenze 35 %), Kern 19 %. Test-Slot jedes Mal entfernt, Ausgangszustand bestätigt. Damit ist auch der seit b5 offene Kurztest mit 16 und 32 Sekunden erledigt.
- 42 Regler zeigen, dass im Test-Slot die neue Fassung gerechnet hat. Trotzdem gilt Manfreds Regel: **b6 zählt erst nach dem Aus- und Einschalten des NT als laufend**, die Werte oben sind bis dahin vorläufig.
- Offen: NT aus/an, „0.2 b6“ ablesen, „Dub Machine Test“ klingt wie vorher, CPU mit SPACE 60 / Wash 50, Speicher, Manfreds Hörtest (Wash sanft oder kräftig, Echos zurück oder gleich laut).

Nachtrag 25.11.2026, Manfreds Hörtest b6 am NT (nichts gespeichert):
- **Hall zu hell**, auch bei Damping 100. Wunsch: deutlich dunkler, Höhen eher bis 3 bis 5 kHz statt 9 kHz, Damping 100 wirklich dumpf.
- **SPACE 60 und Reverb decay 60 zu mächtig.** Gut: SPACE 35, Reverb decay 40, Feedback 55.
- **Wash sanft ist richtig** (bei 50 schön wolkig) und bleibt. **Bei SPACE 100 verschwimmen die Echos im Hall**, passt für Flächen und bleibt. Damit sind die zwei offenen Geschmacksfragen entschieden.
- **CPU am NT mit Hall** (SPACE 60 und 35, Wash 50): Slot 22 %, gesamt 24 % (Grenze 35 %). Der Hall kostet also etwa 6 Punkte, wie geschätzt.
- **Neue Regel von Manfred:** Plugins nur installieren, wenn am NT das leere Preset „Init“ geladen ist; danach kein Aus-/Einschalten, Preset einfach neu laden. Steht in `CLAUDE.md`.
- Daraus entsteht Fassung b7.

Nachtrag 25.11.2026, Fassung b7: Hall dunkler, neue Startwerte (am Mac fertig, noch nicht auf dem NT):
- **Anlass:** Manfreds Hörtest von b6 (Hall zu hell, auch bei Damping 100; Startwerte zu mächtig).
- **Ursache gefunden und gemessen:** b6 hatte nur sehr flache Höhenfilter. Bei einem dauernd klingenden Signal lagen die Höhen selbst bei Damping 100 nur wenig unter den Mitten (4 kHz −10 dB, 8 kHz −17 dB).
- **Neu: eine feste „Decke“ für die Höhen** vor dem Hall (steiler Filter, 24 dB pro Oktave), die Damping verschiebt: 5 kHz bei Damping 0, etwa 2,6 kHz bei 30, 1,4 kHz bei 60, 600 Hz bei 100. Der Filter im Hall selbst sitzt auf derselben Frequenz.
- **Gemessen (Dauerrauschen, bezogen auf 500 Hz):** Damping 0: 4 kHz −3 dB, 8 kHz −21 dB. Damping 30: 2 kHz −2, 4 kHz −15, 8 kHz −47 dB. Damping 60: 2 kHz −12, 4 kHz −38 dB. Damping 100: 1 kHz −14, 2 kHz −39, 4 kHz −65 dB, also wirklich dumpf.
- **Startwerte:** Reverb decay 40 statt 60 (Ausklang etwa 6,6 statt 14 Sekunden), Damping 30 statt 60 (wegen der neuen Skala; Höhen bis knapp 3 kHz). Feedback stand schon auf 55. **SPACE startet weiter bei 0** (Hall aus), siehe Frage an Manfred in `docs/STATUS.md`.
- **Unverändert:** Wash sanft, Echos treten bei SPACE 100 zurück, alle anderen Regler, Speicherbedarf des Halls. Mit SPACE 0 und Wash 0 klingt alles exakt wie 0.1.1 (Test T1: 0 V Unterschied).
- **Nebenwirkung:** Auch Wash ist dunkler, weil er aus dem Hall kommt. Bei gleichem SPACE ist der Hall etwas leiser, weil die Höhen fehlen.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b7/NT_Dub_Machine.o`, 26.888 Byte (b6: 26.676), sha256 `04557f41…`. Erste Displayzeile „NT DUB MACHINE 0.2 b7“. SRAM-Struktur 1.000 Byte (b6: 984).
- **Tests am Mac:** `sh Tests/run.sh` vollständig grün, Objektprüfung bestanden (keine neuen Importe). Neuer Test für die Höhen-Decke bei Dauersignal (R4). Hörbeispiele neu gerendert, neu dabei `Tests/out/step3_11_space_035_decay_040_feedback_055_*.wav` (Manfreds gute Einstellung mit Damping 0, 30, 60, 100 und mit Wash 50).
- **CPU:** am Mac hochgerechnet kostet der Hall jetzt etwa 7,1 statt 6,5 Punkte (der neue Filter etwa 0,6). Am NT gemessen waren es bei b6 etwa 6 Punkte (Slot 22 %); für b7 sind also etwa 22 bis 23 % zu erwarten. Schätzung, noch nicht gemessen.
- **Unabhängige Prüfung (`realtime-reviewer`):** kein schwerer Fehler; ein Test maß die Höhen-Abklingzeit nicht mehr sauber (behoben), dazu Kleinigkeiten (behoben). Danach alles noch einmal gebaut und getestet.
- **Offen:** Manfreds Antwort zum Startwert von SPACE, sein Okay für den NT (vorher „Init“ laden), dann Hörtest und CPU am Gerät.

Nachtrag 25.11.2026, b7 läuft auf dem NT (neue Arbeitsweise zum ersten Mal):
- **b7 ist installiert** (Okay von Manfred, SPACE-Startwert bleibt 0): `NT_Dub_Machine.o`, 26.888 Byte, von nt_helper geprüft, `NDb1` erkannt. Vorher war „Dub Machine Test“ geladen; Claude hat ein leeres Preset „Init“ angelegt, installiert und danach „Dub Machine Test“ über den Datei-Browser von nt_helper neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Dass b7 rechnet, ist belegt:** Der Test-Slot und das neu geladene Preset zeigen Reverb decay 40 und Damping 30 (b6 hatte 60 und 60). Die Versionszeile im Display konnte Claude nicht ablesen (der NT zeigt die Übersicht).
- **Kurztest 16 Sekunden bestanden:** 42 Regler, Slot 16 %, Kern 19 %.
- **Altes Preset lädt sauber:** SPACE 0, Wash 0, die zwei fehlenden Werte kommen als Startwerte (40 und 30). Damit ist auch geklärt: Fehlende Regler bekommen beim Laden ihren Startwert.
- **CPU am NT mit „Dub Machine Test“:** Hall aus: Slot 16 %, gesamt 18 %. Mit Hall (SPACE 35, Feedback 55): Slot 22 %, Kerne 23 % / 25 %, gesamt 24 % (Grenze 35 %). Gleich wie b6; der dunklere Filter kostet am Gerät nichts Messbares.
- Für den Hörtest stehen am NT jetzt (nicht gespeichert): SPACE 35, Reverb decay 40, Damping 30, Feedback 55 (im Preset 70).
- **Hörtest b7 (Manfred, geführt in Claude Code):** Damping 30 noch zu hell, Damping 60 passt (Höhen bis etwa 1,4 kHz), bei SPACE 35, Reverb decay 40, Feedback 55.
- Hörtest b7, weiter: Damping 100 passt als dunkelstes Ende (Höhen bis etwa 600 Hz).
- Hörtest b7, Ergebnis: helles Ende (Damping 0, Höhen bis etwa 5 kHz) bleibt. Der Regelbereich bleibt also, nur der Startwert ändert sich.

Nachtrag 25.11.2026, Fassung b8: Startwert Damping 60 (am Mac fertig, noch nicht auf dem NT):
- **Einzige Änderung gegenüber b7:** Damping startet bei 60 statt 30 (Höhen im Hall bis etwa 1,4 kHz). Das ist der Klang, der Manfred im Hörtest gepasst hat. Regelbereich (0 = 5 kHz, 100 = 600 Hz), Reverb decay 40 und SPACE 0 bleiben.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b8/NT_Dub_Machine.o`, 26.892 Byte, sha256 `46415132…`. Erste Displayzeile „NT DUB MACHINE 0.2 b8“.
- **Tests am Mac:** `sh Tests/run.sh` vollständig grün, Objektprüfung bestanden. Kein eigenes Review, weil nur ein Startwert und die Versionszeile geändert sind.
- **Offen:** Manfreds Okay für den NT.

Nachtrag 25.11.2026, b8 läuft auf dem NT:
- **b8 ist installiert** (Okay von Manfred): 26.892 Byte, von nt_helper geprüft, `NDb1` erkannt. Ablauf wie bei b7: leeres Preset angelegt, installiert, Kurztest, „Dub Machine Test“ über den Datei-Browser von nt_helper neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Dass b8 rechnet, ist belegt:** Das neu geladene Preset zeigt Damping 60 (b7: 30) und Reverb decay 40.
- **Kurztest 16 Sekunden bestanden:** 42 Regler, Slot 16 bis 17 %, Kern 19 %.
- **Gemessen mit „Dub Machine Test“ (Hall aus, wie gespeichert):** Slot 16 %, gesamt 18 %. **Speicher:** DRAM 8.537.184 Byte von 16.777.216 (berechnet 8.537.168; Grenze 12 MB), SRAM 4.592 Byte, DTC 96, ITC 0. Mit Hall nicht neu gemessen; b8 rechnet dasselbe wie b7 (dort Slot 22 %, gesamt 24 %).
- Das Preset steht wieder auf Manfreds gespeicherten Werten (Feedback 70, SPACE 0). **Schritt 3 (Hall) ist damit am Gerät abgeschlossen**, sofern Manfred nichts mehr auffällt.

Nachtrag 26.11.2026, Fassung b9: Speicherplätze „User 1“ bis „User 4“ (am Mac fertig, noch nicht auf dem NT):
- **Gebaut nach Manfreds freigegebenem Plan** (Entwurf vom `dsp-architect`, `docs/design/step6a-user-slots.md`). Seine Entscheidungen: Plätze im NT-Preset speichern, Speichern über den Regler „Save to“, LOOP wird mitgespeichert.
- **Geprüft:** Mit Firmware 1.19.0 kann ein Plugin keine eigene Datei auf die SD-Karte schreiben. In den Entwickler-Dateien von Expert Sleepers gibt es das seit 21.10.2026 für eine kommende Firmware. Der Bau ist so angelegt, dass die gemeinsame Datei später dazukommen kann.
- **Zwei neue Regler (43 insgesamt):** `SOUND` (Init, User 1 bis 4; Seite Performance) lädt einen Platz. `Save to` (–, User 1 bis 4; neue Seite „Presets“) speichert den aktuellen Klang; der NT fragt nach einer Bestätigung, danach springt der Regler zurück.
- **Ein Platz speichert 23 Klangregler** (Seiten Performance, Dub Delay, Reverb, Rhythm). Looper, Tempo/Clock und Verkabelung bleiben unberührt.
- **Unterschied zur gewünschten Lösung:** Jedes NT-Preset hat eigene vier Plätze, und ein gespeicherter Platz hält nur, wenn danach das NT-Preset gespeichert wird (Anzeige „SAVED U2 - SAVE PRESET“).
- **Beim Laden eines NT-Presets wird kein Platz von selbst geladen;** alte Presets starten mit SOUND = Init und klingen wie bisher. „Init“ anwählen setzt die Klangregler auf die Startwerte.
- **Ping pong blendet jetzt weich um** (vorher hartes Umschalten, hörbar als Knacken). Bei festem Ping pong klingt alles exakt wie vorher.
- **Bekannt, für Manfreds Ohren:** Ändert ein Platz die Delay-Länge stark (zum Beispiel 1/16 auf 1 bar) und steht der Filter auf Soft, gibt es beim Laden einen kurzen lauten „Zip“ (gemessen bis 2,5 V Sprung). Das macht das Delay seit 0.1.1 auch beim Drehen von Hand; nicht geändert. Hörbeispiele: `Tests/out/b9_recall_division*.wav`.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b9/NT_Dub_Machine.o`, 30.964 Byte (b8: 26.892), sha256 `0e40e2aa…`. Erste Displayzeile „NT DUB MACHINE 0.2 b9“. SRAM-Struktur etwa 1,6 KB (b8: 1,0 KB).
- **Tests am Mac:** `sh Tests/run.sh` grün, neu `Tests/test_slots.cpp` (Speichern, Laden, Preset-Daten, Störfälle, 10.000 Zufallsvorgänge). Vergleich mit 0.1.1 weiter 0 V. Objektprüfung bestanden; die neuen Funktionen des NT, die das Plugin braucht, sind dort ausdrücklich eingetragen.
- **Fehler, die Tests und Prüfung gefunden haben, alle behoben:** ein „Save to“-Wert aus einem geladenen Preset hätte einen Platz überschreiben können; Ping pong „aus“ startete mit einem kurzen Überblenden; Speichern mitten im Laden hätte eine Mischung gespeichert; das Laden eines Presets ist zusätzlich gegen gleichzeitiges Speichern abgesichert.
- **Unabhängige Prüfung (`realtime-reviewer`):** kein schwerer Fehler; drei Absicherungen und Kleinigkeiten eingebaut.
- **Nur am Gerät zu klären:** ob b9 auf 1.19.0 überhaupt lädt (neue Funktionen des NT), wie die Bestätigung aussieht, ob Laden und Anzeige am NT wie erwartet reagieren, Verhalten beim Laden eines gespeicherten Presets (dafür muss ein NEUES Test-Preset gespeichert werden: nur mit Manfreds ausdrücklichem Ja).

Nachtrag 26.11.2026, b9 läuft auf dem NT:
- **b9 ist installiert** (Okay von Manfred): 30.964 Byte, von nt_helper geprüft; leeres Preset „Init“ war geladen, danach „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **b9 lädt auf Firmware 1.19.0:** Kurztest 16 Sekunden bestanden, 44 Regler (43 + Bypass), Slot 16 bis 17 %. Die neuen Funktionen des NT sind also vorhanden.
- **Altes Preset lädt sauber:** SOUND = Init, Save to = –, Feedback weiter 70; kein Platz wurde von selbst geladen.
- **Speichern und Laden über nt_helper geprüft:** SPACE 35 und Feedback 55 eingestellt, „Save to“ = User 1: SOUND springt auf User 1, „Save to“ zurück auf –. SOUND = Init: Lowpass 4500, Highpass 100 (Startwerte). SOUND = User 1: Lowpass 2500, Highpass 200, Feedback 55 wieder da. Die Anzeige in nt_helper folgt. Über nt_helper war keine Bestätigung nötig.
- **CPU mit User 1 (Hall an):** Slot 22 %, gesamt 24 %, wie b8.
- Offen: Manfreds Test am Gerät (Bestätigung am NT, Displaytexte, „Zip“ bei Wechsel der Delay-Länge); ob die Plätze das Speichern und Laden eines NT-Presets überstehen (braucht sein Ja und ein neues Test-Preset).

Nachtrag 26.11.2026, Manfreds Test von b9 und Entscheidung:
- Am NT fragt „Save to“ nicht nach einer Bestätigung, es speichert sofort.
- **Manfred möchte nicht, dass im Plugin User-Presets gespeichert werden.** Seine Wahl: nur „Save to“ (und damit die User-Plätze) entfernen; SOUND bleibt als Platz für die späteren eingebauten Presets.

Nachtrag 26.11.2026, Fassung b10: User-Plätze wieder entfernt (am Mac fertig, noch nicht auf dem NT):
- **Entfernt:** Regler „Save to“, Seite „Presets“, die vier User-Plätze, das Mitspeichern im NT-Preset und alle dafür nötigen Funktionen des NT. Das Plugin speichert nichts Eigenes mehr; Klänge werden wie bisher als normales NT-Preset gesichert.
- **Bleibt:** `SOUND` auf der Seite Performance, vorerst nur mit dem Wert „Init“ und ohne Wirkung (42 Regler insgesamt). Er hält den Platz für die acht eingebauten Presets aus Schritt 6. Das weiche Umblenden von Ping pong bleibt ebenfalls.
- Sonst ist b10 der Stand von b8 (dunkler Hall). Mit festem Ping pong klingt alles exakt wie b8 und, bei den alten Reglern, wie 0.1.1.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b10/NT_Dub_Machine.o`, 27.216 Byte (b8: 26.892, b9: 30.964), sha256 `7e938e60…`. Erste Displayzeile „NT DUB MACHINE 0.2 b10“.
- **Tests am Mac:** `sh Tests/run.sh` grün. Die Tests zu den User-Plätzen sind gelöscht; neu `Tests/test_b10.cpp` (SOUND ändert nichts am Klang, Ping pong knackt nicht mehr, exakt gleich wie b8, Zufallsbedienung im Dauertest). Vergleich mit 0.1.1 jetzt mit Ping pong an und aus: 0 V. Objektprüfung bestanden, wieder mit der alten kurzen Liste von NT-Funktionen.
- Kein eigenes Review für b10: gegenüber dem geprüften b8 kommen nur das in b9 geprüfte Ping-pong-Umblenden und ein Regler ohne Wirkung dazu.
- **Weiter bekannt (seit 0.1.1, nicht geändert):** Springt die Delay-Länge stark (zum Beispiel 1/16 auf 1 bar, Filter Soft), gibt es einen kurzen lauten „Zip“. Hörbeispiele `Tests/out/b10_jump_division*.wav`. Wird für die eingebauten Presets in Schritt 6 wichtig.
- Der Entwurf der User-Plätze bleibt als Notiz erhalten (`docs/design/step6a-user-slots.md`, Code im Git-Verlauf, Commit 9c33c07), falls eine spätere Firmware eine gemeinsame Datei auf der Karte erlaubt.

Nachtrag 26.11.2026, b10 läuft auf dem NT:
- **b10 ist installiert** (Okay von Manfred): 27.216 Byte, von nt_helper geprüft; leeres Preset „Init“ war geladen, danach „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Kurztest 16 Sekunden bestanden:** 43 Regler (42 + Bypass), Slot 16 bis 17 %, Kern 19 %.
- **„Dub Machine Test“ lädt sauber:** 43 Regler, „Save to“ ist weg, SOUND = Init, alle übrigen Werte wie gespeichert (SPACE 0, Reverb decay 40, Damping 60). Hall aus: Slot 16 %, gesamt 18 %.
- Damit ist der Ausflug zu den User-Plätzen abgeschlossen. Nächster Schritt laut Bauplan: Schritt 4 EVOLVE.

Nachtrag 26.11.2026, Fassung b11: Schritt 4 EVOLVE (am Mac fertig, noch nicht auf dem NT):
- **Gebaut nach Manfreds freigegebenem Plan** (Entwurf vom `dsp-architect`, `docs/design/step4-evolve.md`). Seine Entscheidungen: nur der Klang, nicht der Looper; Startwert alle 8 Takte eine neue Richtung.
- **Neuer Regler `EVOLVE`** (Seite Performance, 0 = aus) und neue Seite „Evolve“: `Evolve rate` (4/8/16/32/64 Takte, Start 8), `Evolve tone`, `Evolve feedback`, `Evolve space`, `Evolve drift`, `Evolve width` (an/aus, alle an). 49 Regler insgesamt.
- **Was es tut:** Vier langsame Zufallskurven im Takt bewegen Klangfarbe des Echos (eher ins Dunkle), Echo gegen Hall (Feedback hoch, Hall kleiner, und umgekehrt), Leiern und Stereobreite. Nie: Echozeit, Sättigung, Hall-Länge, Damping, MIX, Wash, Looper, Rhythmus. Was auf 0 steht, bleibt 0.
- **Sicherheit:** Feedback nie über 95 % durch EVOLVE, „Halten“ bleibt unberührt; beim Halten steht auch die Klangfarbe still (sonst würde der gehaltene Akkord verklingen). Wash-Regel gilt weiter.
- **Bei EVOLVE 0 klingt alles exakt wie b10.** Alte Presets laden mit EVOLVE 0.
- **Anzeige:** „EVO“ oben rechts, solange EVOLVE an ist; es leuchtet heller und dunkler mit der Bewegung.
- **Nebenbei behoben (alter Fehler seit 0.1.1):** Die Klangfärbung des Bandechos konnte in der Stille winzige Restwerte hinterlassen, die den Prozessor belasten können; sie werden jetzt einmal pro Block gelöscht. Vergleich mit 0.1.1 weiter 0 V.
- **Fehler, die Tests und Prüfung gefunden haben, alle behoben:** Start nach dem Laden mit falscher Rate und Seed; möglicher Zahlenüberlauf bei absurden Rate-Werten; Sprung der Klangfarbe nach dem Halten; bei regelmäßigem Reset hätte sich die Bewegung immer gleich wiederholt.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b11/NT_Dub_Machine.o`, 30.568 Byte (b10: 27.216), sha256 `ec6ee1be…`. Erste Displayzeile „NT DUB MACHINE 0.2 b11“.
- **Tests am Mac:** `sh Tests/run.sh` grün, neu `Tests/test_step4.cpp` (exakt wie b10 bei EVOLVE 0, gleicher Seed gleiche Bewegung, Takt auch mit externer Clock, Grenzen, kein Hochschaukeln, kein Hall bei SPACE 0, keine Klicks, Dauertest). CPU geschätzt +0,1 bis 0,2 Punkte. Objektprüfung bestanden, keine neuen Funktionen des NT nötig.
- **Unabhängige Prüfung (`realtime-reviewer`):** kein schwerer Fehler; zwei Punkte behoben (siehe oben).
- Hörbeispiele: `Tests/out/step4_*.wav` (aus der Fassung vor den letzten Korrekturen; Klang gleich).

Nachtrag 26.11.2026, b11 läuft auf dem NT:
- **b11 ist installiert** (Okay von Manfred): 30.568 Byte, von nt_helper geprüft; vorher war „Dub Machine Test“ geladen, Claude hat ein leeres Preset angelegt, installiert und „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Kurztest 16 Sekunden bestanden:** 50 Regler (49 + Bypass), Slot 17 %, Kern bis 20 %.
- **Altes Preset lädt sauber:** EVOLVE 0, Evolve rate 8 bars, alle Ziele an, sonst wie gespeichert. Hall aus: Slot 17 %, gesamt 19 %.
- **Mit Manfreds Klang** (SPACE 35, Feedback 55, EVOLVE 0): Slot 23 %, gesamt 21,5 %.
- Hinweis für Claude: `edit_parameter` nimmt in dieser nt_helper-Sitzung die Regler nur beim Namen an (Nummern werden als Text gelesen).
- Hörtest b11: mit EVOLVE 0 klingt es wie vorher (Manfred). EVOLVE 50, Rate 4 Takte: Slot 23 %, gesamt 24,5 %.
- Hörtest b11: EVOLVE 50 bei Rate 4 Takte ist „gut, sanft“ (Manfred).
- Hörtest b11: EVOLVE 100 ist „passend“ (Manfred); die Bereiche bleiben.
- Hörtest b11: nur Klangfarbe (Evolve tone) gefällt (Manfred).
- Hörtest b11: nur Echo gegen Hall (Evolve feedback + space) gefällt (Manfred).
- Hörtest b11: Halten (Feedback 110) mit EVOLVE 100 hält (Manfred).
- Hörtest b11: mit SPACE 0 und EVOLVE 100 taucht kein Hall auf (Manfred); CPU danach Slot 17 %, gesamt 19 %.
- **Ergebnis des Hörtests b11:** EVOLVE 0 klingt wie vorher; EVOLVE 50 gut und sanft; EVOLVE 100 passend (Bereiche bleiben); Klangfarbe allein und Echo gegen Hall allein gefallen; Halten bleibt gehalten; kein Hall bei SPACE 0. CPU mit EVOLVE 100 und Hall: Slot 23 %, gesamt 24,5 % (wie ohne EVOLVE). **Schritt 4 (EVOLVE) ist damit am Gerät abgeschlossen.** Startwerte bleiben (EVOLVE 0, Rate 8 Takte, alle Ziele an).
- Die Regler am NT sind zurück auf den Werten des Presets (SPACE 0, Feedback 70, EVOLVE 0, Rate 8 Takte). Nichts gespeichert.
- Noch nicht geprüft: eine CV auf EVOLVE legen (Zuweisung des NT), die Displayanzeige „EVO“ in der Plugin-Ansicht.

Nachtrag 26.11.2026, Fassung b12: Schritt 5 THROW, Ducker, CV-Eingänge (am Mac fertig, noch nicht auf dem NT):
- **Gebaut nach Manfreds freigegebenem Plan** (Entwurf vom `dsp-architect`, `docs/design/step5-throw-duck.md`). Seine Entscheidungen: THROW schickt nur lauter ins Echo (Feedback bleibt), der Ducker drückt nur Echos und Hall weg, Freeze-CV friert ein, solange das Gate oben ist.
- **THROW** (Seite Performance, aus/an, plus Eingang `Throw CV`): Solange an, geht der Akkord lauter ins Echo (bei DUB DELAY 30 etwa +10 dB, bei 60 bis 100 etwa +6 dB; bei kleinem DUB DELAY entsprechend mehr). Weich ein und aus (3 ms / 60 ms). Bei DUB DELAY 0 passiert nichts. Kurz vor und beim Halten wird THROW schwächer.
- **Ducker** (neue Seite „Duck“: `Duck depth` 60 %, `Duck release` 150 ms; Eingang `Duck CV`): Ein Kick-Trigger oder die Kick selbst drückt Echos und Hall weg (2 ms), sie atmen zurück. Akkord, Loop und trockenes Signal bleiben ruhig. Rauschen unter 5 mV an einem offenen Eingang löst nichts aus.
- **Freeze CV** (Eingang): eingefroren, solange das Gate oben ist (zusammen mit dem Freeze-Regler). Kurze Aussetzer unter 3 ms lassen Freeze nicht los.
- **Anzeige:** „THROW“ und „DUCK“ unten rechts, „FREEZE“ auch beim Einfrieren per Gate.
- **Ohne Kabel und mit den Startwerten klingt alles exakt wie b11.** Alte Presets laden unverändert. 55 Regler.
- **Nebenbei behoben (alter Fehler seit 0.1.1):** Beendet Freeze eine laufende Aufnahme, gab es einen Knacks; jetzt wird weich übergeblendet. Das ist der einzige Fall, in dem b12 anders klingt als 0.1.1.
- **Fehler, die Tests und Prüfung gefunden haben, alle behoben:** THROW und Ducker rechneten auch im Ruhezustand (etwa 2 CPU-Punkte); THROW bei DUB DELAY 0 schrieb unhörbar ins Echo; ein kurzer Aussetzer am Freeze-Gate konnte einen Loop durch einen winzigen ersetzen.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b12/NT_Dub_Machine.o`, 32.660 Byte (b11: 30.568), sha256 `8becffa2…`. Erste Displayzeile „NT DUB MACHINE 0.2 b12“.
- **Tests am Mac:** `sh Tests/run.sh` grün, neu `Tests/test_step5.cpp`. CPU geschätzt: ohne Hall etwa 18 % (b11: 17 %), ungünstigster Fall mit Hall, EVOLVE, THROW und Ducker etwa 25 % (Grenze 35 %). Objektprüfung bestanden, keine neuen Funktionen des NT nötig.
- **Unabhängige Prüfung (`realtime-reviewer`):** kein schwerer Fehler; drei Punkte und Kleinigkeiten behoben.
- Hörbeispiele: `Tests/out/step5_*.wav`.

Nachtrag 26.11.2026, b12 läuft auf dem NT:
- **b12 ist installiert** (Okay von Manfred): 32.660 Byte, von nt_helper geprüft; leeres Preset angelegt, installiert, „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Kurztest 16 Sekunden bestanden:** 56 Regler (55 + Bypass), Slot 18 bis 19 %, Kern 21 %.
- **Altes Preset lädt sauber:** THROW Off, Duck depth 60, Duck release 150, alle drei CV-Eingänge None. Hall aus: Slot 19 %, gesamt 20 % (b11: 17 / 19 %).
- Für den Test gesetzt (nicht gespeichert): Feedback 55, DUB DELAY 30, Throw CV = Input 5.
- Test b12: THROW per Gate an Eingang 5 (DUB DELAY 30, Feedback 55) springt ins Echo, ohne Knacken (Manfred).
- Test b12: THROW dauerhaft per Regler bei DUB DELAY 60 / Feedback 75 ist angenehm (Manfred).
- Test b12: THROW-Gates beim Halten (Feedback 110, DUB DELAY 60) bauen sich auf und bleiben ruhig (Manfred).
- Test b12: nach dem Halten mit Würfen klingt es bei Feedback 55 ruhig aus (Manfred).
- Test b12: Ducker mit Kick-Trigger an Eingang 6 (Tiefe 60, Rückkehr 150 ms, SPACE 35) pumpt schön, Akkord bleibt ruhig (Manfred). CPU damit Slot 25 %, gesamt 24 %.
- Test b12: Duck release 80 ms gefällt Manfred besser als 150 ms (möglicher neuer Startwert).
- Test b12: Duck depth 100 gefällt Manfred besser als 60 (möglicher neuer Startwert, zusammen mit Rückkehr 80 ms).
- Test b12, Freeze-Gate: „FREEZE“ erschien nicht. Gegenprobe mit Duck CV auf Eingang 7: dort kommen nur kurze Impulse an (DUCK blitzt kurz auf), kein langes Gate. Freeze geht bei einem Impuls nur für wenige Millisekunden an (zu kurz für die Anzeige). Klärung mit Manfred läuft. Display zeigt dabei 48 BPM bei externer Clock.
- Test b12, Freeze-Gate, zweiter Versuch: weiter kein „FREEZE“. An Eingang 7 liegt ein Signal über 5 mV (Ducker reagiert dauerhaft), aber nie über 1 V (THROW auf Eingang 7 reagiert nicht, auf Eingang 5 ging er). Vermutlich zu niedriger Pegel am Pam's-Ausgang; Klärung mit Manfred.
- Test b12, Freeze-Gate: Manfred sieht an Eingang 7 weder FREEZE noch THROW (beide Schwelle 1 V); das Signal an Eingang 7 erreicht 1 V nicht. Gegenprobe mit Freeze CV auf Eingang 5 (dort lief THROW).
- Test b12: Freeze CV an Eingang 5 (Gate 2 Takte, 50 %): „FREEZE“ erscheint im Takt (Manfred). Das Problem an Eingang 7 lag am Signal dort (unter 1 V), nicht am Plugin.
- **Ergebnis des Tests b12:** THROW per Gate und per Regler ohne Knacken und angenehm; beim Halten baut es sich ruhig auf und klingt danach ruhig aus; Ducker pumpt schön, Akkord bleibt ruhig; Freeze-Gate folgt dem Gate. CPU mit Hall und Ducker: Slot 25 %, gesamt 24 bis 26,5 % (Grenze 35 %). Speicher: DRAM 8.537.184 Byte, SRAM 5.424 Byte. **Schritt 5 ist am Gerät abgeschlossen.**
- **Manfreds Vorlieben:** Duck depth 100 statt 60, Duck release 80 statt 150 ms (Vorschlag: neue Startwerte in b13).
- Die Regler am NT sind zurück auf den Werten des Presets (Feedback 70, DUB DELAY 45, SPACE 0, Duck 60/150, alle CV-Eingänge None). Nichts gespeichert. Am Gerät nicht geprüft: Aufnahme mit Freeze-Gate beenden; Overdub unter Freeze.

Nachtrag 26.11.2026, Fassung b13: neue Startwerte des Duckers (am Mac fertig, noch nicht auf dem NT):
- **Einzige Änderung gegenüber b12:** Duck depth startet bei 100 statt 60, Duck release bei 80 statt 150 ms. Das hat Manfred im Test von b12 besser gefallen.
- Ohne Kabel an Duck CV ändert das nichts am Klang; alte Presets bekommen die neuen Startwerte nur, wenn ihnen diese Regler fehlen.
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b13/NT_Dub_Machine.o`, 32.668 Byte, sha256 `d9316963…`. Erste Displayzeile „NT DUB MACHINE 0.2 b13“.
- **Tests am Mac:** `sh Tests/run.sh` grün, Objektprüfung bestanden. Kein eigenes Review (nur zwei Startwerte).

Nachtrag 26.11.2026, b13 läuft auf dem NT:
- **b13 ist installiert** (Okay von Manfred): 32.668 Byte, von nt_helper geprüft; leeres Preset angelegt, installiert, Kurztest, „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Kurztest 16 Sekunden bestanden:** 56 Regler, Slot 18 bis 19 %, Kern 22 %. Der Test-Slot zeigte die neuen Startwerte (Duck depth 100, Duck release 80): b13 rechnet.
- **„Dub Machine Test“** lädt mit Duck depth 100 / release 80 (das Preset kennt diese Regler noch nicht, also gelten die Startwerte), alle CV-Eingänge None. Hall aus: Slot 19 %, gesamt 21 %.

Nachtrag 27.11.2026, Fassung b14: Schritt 6 eingebaute Klänge (am Mac fertig, noch nicht auf dem NT):
- **Gebaut nach Manfreds freigegebenem Plan** (Entwurf vom `dsp-architect`, `docs/design/step6-sounds.md`). Seine Entscheidungen: Überblenden der Echo-Länge erst nur beim Klangwechsel; der Ducker gehört zum Klang; ein neues Test-Preset „DubSoundTst“ darf gespeichert werden.
- **SOUND mit acht Klängen:** Fog, Deep Water, Tape Echo, Cloud, Shimmer, Stutter, Clean, Init. Ein Klang setzt 30 Klangregler; Loop-Länge, Aufnahme, Tempo, Verkabelung, THROW, Seed und CV-Eingänge bleiben. Danach sind alle Regler frei; „*“ hinter dem Namen zeigt Änderungen. Beim Durchdrehen wird erst geladen, wenn SOUND 0,15 s steht. Beim Laden eines NT-Presets wird kein Klang von selbst geladen.
- **Kein „Zip“ mehr beim Klangwechsel:** Ändert ein Klang die Echo-Länge, werden zwei Lesestellen 60 ms überblendet (wie ein Tonkopf-Wechsel), auch beim Halten. Von Hand gedreht gleitet die Echo-Länge wie bisher (Vergleich beim Hörtest).
- **Anzeige:** erste Zeile Klangname, Versionsnummer kurz und blass rechts („0.2 b14“).
- **Mit SOUND auf Init und ohne Drehen klingt alles exakt wie b13.** Keine neuen Regler (55).
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b14/NT_Dub_Machine.o`, 35.000 Byte (b13: 32.668), sha256 `8803382c…`.
- **Tests am Mac:** `sh Tests/run.sh` grün, neu `Tests/test_step6.cpp`: alle 56 Wechsel sauber, Sprünge der Echo-Länge unter der Knack-Grenze (altes Gleiten bis 22-mal darüber), Halten stabil, jeder Klang klingt aus. CPU geschätzt höchstens etwa 28 % (Cloud, Grenze 35 %). Objektprüfung bestanden (wieder die drei NT-Funktionen zum Setzen von Reglern, wie in b9).
- **Unabhängige Prüfung (`realtime-reviewer`):** kein schwerer Fehler; Kleinigkeiten behoben (veraltete Echo-Länge nach dem Fenster, „*“ kurz nach dem Wechsel).
- **Bekannte Grenze:** Wird SOUND in einem laufenden Plugin von außen gesetzt (z. B. nt_helper schreibt ein Preset Regler für Regler zurück), wird der Klang geladen und überschreibt die übrigen Werte. Prüfen am Gerät mit „DubSoundTst“.
- Hörbeispiele: `Tests/out/sound_*.wav` (ein Klang je Datei), `Tests/out/step6_zip_*.wav` (Wechsel gegen altes Gleiten).

Nachtrag 27.11.2026, b14 läuft auf dem NT:
- **b14 ist installiert** (Okay von Manfred): 35.000 Byte (die frühere Angabe 34.932 stammte vom Bau vor den Review-Korrekturen), von nt_helper geprüft; leeres Preset war geladen, installiert, Kurztest, „Dub Machine Test“ über den Datei-Browser neu geladen. Kein Aus-/Einschalten, nichts gespeichert.
- **Kurztest 16 Sekunden bestanden:** 56 Regler, Slot 19 %, Kern 22 %.
- **„Dub Machine Test“ lädt mit SOUND = Init** und den gespeicherten Werten (Lowpass 2500, Highpass 200); Hall aus Slot 19 %, gesamt 20 %.
- **SOUND = Fog über nt_helper:** nach 0,15 s sind alle Werte da (z. B. Lowpass 4500, TONE −35, LP, SPACE 45, Wash 20, EVOLVE 50). Die Rückschreibung des Plugins funktioniert am Gerät. CPU mit Fog: Slot 27 %, gesamt bis 30 % (Grenze 35 %).
- Hörtest b14: Fog – Wechsel sauber, Klang passt (Manfred).
- Hörtest b14: Deep Water – Wechsel sauber (auch der Wechsel der Echo-Länge 1/8 punktiert → 1/4 punktiert), Klang passt (Manfred).
- Hörtest b14: Tape Echo – Wechsel sauber, Klang passt (Manfred).
- Hörtest b14: Cloud – Wechsel sauber (Echo-Länge 1/8 punktiert → 1/2), Klang passt (Manfred). CPU mit Cloud: Slot 27 %, gesamt 29 %.
- Hörtest b14: Shimmer – Wechsel sauber, Klang passt (Manfred).
- Hörtest b14: Stutter – Wechsel sauber (1/4 → 1/16), schnelle Echos passen (Manfred); ohne Loop gehört, REPEAT/CHAOS mit Loop noch nicht geprüft.
- Hörtest b14: Clean – Wechsel sauber, Klang passt (Manfred).
- Hörtest b14: Init – Wechsel sauber (Manfred). **Alle acht Klänge wechseln sauber und passen so, wie sie sind.**
- **Entscheidung Manfred:** Auch das Drehen der Echo-Länge von Hand soll sauber umblenden (kein Gleiten/„Zip“ mehr). Kommt in der nächsten Fassung (`Engine::crossfadeAllDivisionChanges = true`).
- Prüfung „Laden eines Presets mit SOUND ≠ Init“ auf Manfreds Wunsch ausgelassen. „Dub Machine Test“ wieder geladen (Feedback 70, Lowpass 2500 wie gespeichert); nichts von Hand gespeichert.
- **Wichtiger Befund:** Der nt_helper-Befehl `new` (neues leeres Preset) schreibt sofort eine Datei auf die Karte. So entstand `/presets/DubSoundTst.json` (725 Byte, Startwerte, noch vor Fog); `/presets/Init.json` trägt das Datum vom 26.11.2026 (Claudes `new`-Aufrufe mit dem Namen „Init“ bei den Installationen). „Dub Machine Test.json“ ist unverändert (25.11.2026). Künftig wird `new` wie Speichern behandelt; für die Installation wird das vorhandene „Init“ über den Datei-Browser geladen.

Nachtrag 27.11.2026, Fassung b15 (am Mac fertig, noch nicht auf dem NT):
- **Echo-Länge auch von Hand sauber umblenden** (Entscheidung von Manfred): Jede Änderung von Delay division blendet wie ein Tonkopf-Wechsel in 60 ms um, kein Gleiten und kein „Zip“ mehr. Tempo-Änderungen (BPM, externe Clock) gleiten weiter weich.
- **Start:** Beim Laden eines Presets steht die Echo-Länge sofort richtig (keine Überblendung vom leeren Zustand aus).
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b15/NT_Dub_Machine.o`, 35.100 Byte, sha256 `10102def…`. Objektprüfung bestanden.
- **Tests am Mac:** `sh Tests/run.sh` grün; neu in `Tests/test_step6.cpp`: T11 (Drehen von Hand blendet um, Tempo gleitet, schnelles Drehen bleibt sauber) und T12 (Start). Die alten Vergleichsaufnahmen laufen mit dem alten Verhalten und bleiben exakt gleich.
- **Unabhängige Prüfung:** kein Fehler. Hinweis für später: Nach „Clear“ gleitet die Echo-Länge wie schon immer kurz vom Anfang hoch (kurzer „Zip“, schon seit 0.1.1).

Nachtrag 27.11.2026, Fassung b16: Schritt 7 eigene Bedienoberfläche (am Mac fertig, noch nicht auf dem NT; Auftrag von Manfred: „Bitte baue alles fertig“):
- **Bedienung am NT, solange das Display der Dub Machine zu sehen ist:** Encoder links = SOUND, Encoder rechts = MIX, Poti links = TONE, Poti Mitte = FEEDBACK, Poti rechts = SPACE, Poti Mitte drücken = EVOLVE aus / langsam / schnell, Taste 1 halten = THROW, Taste 2 = FREEZE an/aus, Encoder links drücken = Klang neu laden.
- Die Potis springen nicht (sie übernehmen erst, wenn sie den aktuellen Wert erreichen); nach einem Klangwechsel übernehmen sie von den neuen Werten.
- **Neues Display (ganzer Bildschirm):** oben Klang, Tempo, Clock, Zustand (FREEZE, REC, LOOP …), Versionsnummer klein; in der Mitte laufen die Echos als Balken von links nach rechts und werden dunkler, der Hall als Nebel dahinter, EVOLVE als Linie; rechts kleine Hinweise (THROW, DUCK, EVO, RANDOM, LIM); unten TONE, FDBK, SPACE, MIX als Balken. Bei FREEZE steht das Bild still, bei THROW leuchten die Balken hell.
- **Kein „Zip“ mehr nach Clear:** die Echo-Länge steht nach Clear sofort richtig.
- **Klang unverändert:** Mit denselben Reglern klingt b16 Sample für Sample wie b15 (geprüft).
- **Datei:** `Plugin/NT_Dub_Machine.o` und feste Kopie `Build/b16/NT_Dub_Machine.o`, 38.188 Byte, sha256 `371a09b9…`. Objektprüfung bestanden (neu erlaubt: die offiziellen NT-Funktionen `NT_setParameterFromUi`, `NT_requestSetupUi`, `NT_drawShapeI`).
- **Tests am Mac:** `sh Tests/run.sh` grün; neu `Tests/test_step7.cpp` (U1–U15: alle Bedienelemente, Potis, Display, Clear, CPU, 5 Minuten Dauertest mit Feedback 110 %). CPU geschätzt 25–27 % mit SPACE 35 (Grenze 35 %).
- **Unabhängige Prüfung:** kein schwerer Fehler; behoben: THROW konnte hängen bleiben, wenn Taste 1 auf einem anderen Bildschirm losgelassen wird; Potis konnten nach einem Klangwechsel springen; kleinere Anzeige-Details.
- **Am Gerät zu prüfen:** ob das NT-Menü weiter erreichbar ist (Encoder rechts drücken, Tasten 3/4 bleiben beim NT), Schrittweite von MIX, Werte für EVOLVE langsam/schnell.
- Entwurf: `docs/design/step7-ui.md`.

Nachtrag 27.11.2026, Handbuch:
- Neues Handbuch auf Deutsch: `docs/HANDBUCH.md` (Schnellstart, Bedienung ab b16, Display, die acht Klänge, alle Regler je Seite, Tipps). README auf den Stand von b16 gebracht. Am Plugin nichts geändert.

## 0.3 (in Arbeit)

27.11.2026, Fassungen b17 und b18 (Grain-Teil; am Mac fertig, noch nicht auf dem NT):
- **Neu: Grains.** Kleine Klangstücke aus den Echos, neu gemischt (`Source/GrainCloud.*`, Entwurf `docs/design/step9-grains.md`). Kein zusätzlicher Speicher: Die Grains lesen aus der Echo-Leitung.
- **Neun neue Regler**, hinten angehängt (jetzt 64): GRAIN (Seite Performance, Start 0 = aus), auf der neuen Seite „Grain“: Grain mode (Mist, Shine, Pulse), Grain pitch (−12 bis +12), Grain size, Grain spray, Grain density, Grain reverse, Grain feed; auf der Seite Evolve: Evolve grains.
- **Mist:** verstreute Wolke. **Shine:** gleichmäßige Kopie in anderer Tonhöhe. **Pulse:** im Takt geschnittene Stücke, auch ohne Loop.
- **Grain feed** schickt Grains zurück ins Echo (mit Shine +12 steigt der Glanz). Er nimmt dem Echo nie Feedback weg, sondern gibt nach, wenn kein Platz mehr ist. Bei Feedback über 100 % ist er aus.
- **b18: Klänge mit Grains:** Cloud (Mist, GRAIN 50, Feedback 85 → 80), Shimmer (Shine +12, GRAIN 45, Feed 35, Feedback 70 → 65), Stutter (Pulse 1/16, GRAIN 55). Fog, Deep Water, Tape Echo, Clean und Init bleiben genau wie bisher.
- **Display:** rechts MIST, SHINE oder PULSE, in der Echo-Anzeige kleine Glitzerpunkte.
- **Alte Presets** laden mit GRAIN 0 und klingen Sample für Sample wie b16. Ein altes Preset mit Cloud, Shimmer oder Stutter zeigt einen `*`.
- Geprüft auf dem Mac: alle Tests grün (neu `Tests/test_grains.cpp`, eingefrorene Kopie `Tests/refb16/`), Objektprüfung bestanden, unabhängige Prüfung ohne schweren Fehler. Gefunden und behoben: Knacks bei Clear während Grains (jetzt 5 ms Ausblenden), schleichende Leseposition, Feed nahm dem Echo Feedback weg, Pegelschwankung bei Shine mit Spray.
- **Rechenlast (Schätzung):** Cloud 31 %, Shimmer 32 %, Stutter 29 % (Grenze 35 %). Dafür nehmen Mist und Pulse bei laufendem Hall höchstens zwei Stimmen. Am NT zu messen.
- Dateien: `Build/b17/NT_Dub_Machine.o` (44.108 Byte, Zwischenstand), `Build/b18/NT_Dub_Machine.o` (44.764 Byte, sha256 `38b2bb51…`). Display „0.3 b18“.

Nachtrag 27.11.2026, b18 auf dem NT (Okay von Manfred):
- Installiert auf leerem „Init“, Kurztest bestanden (65 Regler, Slot 19–20 %). „Dub Machine Test“ lädt sauber (Slot 22 %, gesamt 23,5 %). Display zeigt „0.3 b18“ (Manfred).
- Hörtest Bedienung (Manfred): Echo-Balken laufen; TONE, FEEDBACK, SPACE auf den Potis ohne Sprung; MIX 1 % pro Raste passt; FREEZE auf Taste 2 geht; EVOLVE-Umschalter und die Werte langsam/schnell passen; SOUND auf dem linken Encoder sauber, Neu-Laden geht; das NT-Menü bleibt erreichbar.
- **THROW auf Taste 1 wirkt (Anzeige „THROW“), ist aber zu schwach** („sehr leicht, minimal“). → stärker machen.
- Grains (Manfred): **Cloud gefällt, Shimmer gefällt, Stutter zu wenig** → mit GRAIN 85 und Grain density 90 „jetzt gut“.
- **CPU am NT:** Cloud Slot 31 %, gesamt 34,5 %; **Shimmer Slot 33 %, gesamt 36 %** (über der Grenze 35 %); Stutter Slot 29 %, gesamt 32,5 %; Stutter mit GRAIN 85/Density 90 Slot 31 %. Kerne bis 38 %. → Grains sparsamer machen.
- Zum Schluss „Dub Machine Test“ über den Datei-Browser neu geladen (GRAIN 0, Slot 20 %). Nichts gespeichert.

27.11.2026, Fassung b19 (am Mac fertig; noch nicht auf dem NT):
- **THROW kräftiger** (Manfred: b18 „sehr leicht, minimal“): Der Wurf ins Echo ist etwa 5 dB lauter als in b18 (bei DUB DELAY 45: +11,6 dB statt +6,8 dB). In der Nähe von „Halten“ (Feedback über 100 %) wie bisher sanft.
- **Stutter:** GRAIN 85, Grain density 90 (Manfred am Gerät).
- **Weniger Rechenlast:** Grains ohne Tonhöhe nach oben werden mit halber Rate gerechnet (Cloud etwa 1,5 Punkte weniger). Grains mit Tonhöhe nach oben (Shimmer) bleiben bei voller Rate, sonst entstünde ein leiser metallischer Beiklang (unabhängige Prüfung).
- **MIX groß im Display:** Beim Drehen am rechten Encoder steht zwei Sekunden lang „MIX 45%“ groß in der Mitte, weil die Hinweiszeile des NT die unteren Balken verdeckt (Manfred).
- Englisches Handbuch `docs/MANUAL.md`.

Nachtrag 27.11.2026, b19 auf dem NT (Okay von Manfred):
- Installiert auf leerem „Init“, Kurztest bestanden (65 Regler, Slot 19 %). Hörtest (Manfred): THROW jetzt deutlich, MIX-Anzeige gut lesbar, Stutter passt.
- CPU am NT: Stutter Slot 29 %, Cloud 32 %, **Shimmer 34 % (gesamt 36,5 %)**; Shimmer ohne Grains 28 %. Die Anzeige im Display ist nicht die Ursache (im NT-Menü gleich hoch). Manfred: „Günstiger machen“.

27.11.2026, Fassung b20 (am Mac fertig):
- Weniger Speicherzugriffe: Das Echo, die Grains und der Looper lesen und schreiben ein Stereo-Paar jetzt mit einem Zugriff statt zwei. Der Klang ist Sample für Sample gleich wie b19. Ob das am NT CPU spart, zeigt erst die Messung.
- **b20 am NT (Okay von Manfred):** installiert auf leerem „Init“, Kurztest bestanden (65 Regler, Slot 20 %). Messung Shimmer: mit Grains Slot 35–36 % (b19: 34 %), ohne Grains 28 % (wie b19). **Die Änderung spart nichts, eher im Gegenteil**; sie wird wieder zurückgenommen. Die Grain-Kosten (etwa 6–7 Punkte bei Shimmer) entsprechen dem Rechenaufwand selbst, nicht dem Speicher.

27.11.2026, Fassung b21 (am Mac fertig):
- Der Speicher-Umbau aus b20 ist zurückgenommen (er sparte nichts).
- **Grains werden in Paketen von 16 Samples gerechnet** statt Sample für Sample: Jede Stimme läuft in einer kurzen, schnellen Schleife. Alle Tonhöhen jetzt mit voller Rate (kein metallischer Beiklang möglich). Pulse-Stücke starten höchstens 0,33 ms nach dem Takt-Schlag.
- Unabhängige Prüfung ohne schweren Fehler; ein Hinweis (eine Stimme, die im selben Paket endet, gibt ihren Platz sofort frei) ist eingebaut. Alle Mac-Tests grün.
- **b21 am NT (Okay von Manfred):** installiert auf leerem „Init“, Kurztest bestanden (65 Regler, Slot 19–20 %). CPU: **Shimmer Slot 32 %, gesamt 34,5 %** (b20: 35–36 %), Cloud 32 % (gesamt 33,5 %), Stutter 30 % (gesamt 32 %). Damit bleiben alle Klänge unter 35 %.
- Hörtest b21 (Manfred): Shimmer klingt wie vorher. **Stutter mit Loop** (REPEAT 60, CHAOS 40, Pulse-Grains): gefällt; CPU mit Loop Slot 32 %, gesamt 34,5 %. **CV auf EVOLVE** (NT-Zuweisung, Eingang 5, 0–5 V = 0–100 %): Klang verändert sich sauber mit der Spannung. Danach „Dub Machine Test“ neu geladen (Zuweisung weg, Slot 19 %). Nichts gespeichert.

## 1.0 (27.11.2026)
- **Fassung 1.0** = b21 mit Display „1.0“. Klang und Bedienung unverändert.
- Entscheidungen von Manfred: Lizenz **MIT**, angeboten über die **NT Gallery**. Release-Arbeiten (README, LICENSE, Screenshots, Tag v1.0.0) erst bei „Release vorbereiten“ (`docs/PLAN_v1.0.md`).
- 28.11.2026: **1.0 auf dem NT** installiert (auf leerem „Init“), Kurztest bestanden (65 Regler, Slot 19–20 %), „Dub Machine Test“ neu geladen (Slot 22 %, gesamt 25 %). Nichts gespeichert.

28.11.2026, Release vorbereitet („Release vorbereiten“ von Manfred):
- README auf Englisch, LICENSE (MIT, mit Hinweis auf die Expert-Sleepers-API-Lizenz); die alte Datei „nur privat“ (LICENSE.md) entfernt.
- Screenshots der Anzeige in `docs/screens/` (acht Klänge, FREEZE, THROW; 256×64 und 2048×512). Am NT nur ausgelesen, danach „Dub Machine Test“ neu geladen, nichts gespeichert.
- Browser-Demo „NT Dub Machine Lab“ in `web/`: derselbe Plugin-Code als WebAssembly in einem AudioWorklet, mit Demo-Akkord, Datei-Upload, Klängen, Reglern, FREEZE/THROW, Pixel-Display und WAV-Export. Nicht veröffentlicht (GitHub Pages schaltet Manfred später selbst ein).
- Tag `v1.0.0` und Release mit `NT_Dub_Machine.o` im privaten Repo.


30.11.2026, Browser-Demo (Lab) mit BPM-Regler:
- Neu im Lab: BPM-Regler (40–240) mit Zahlenfeld und „Tap“ (Tempo eintippen). Das Tempo des Plugins (Echos, EVOLVE, LOOP) folgt; der Demo-Akkord wird im neuen Tempo neu gebaut und ohne Klicken übergeblendet. Hinweis für eigenes Audio: BPM passend einstellen.
- Start, Stopp und Tempowechsel der Quelle jetzt mit kurzen Blenden (klickfrei).
- Ko-fi-Hinweis in der Fußzeile, wie auf der Webseite.
- Übernommen aus Manfreds Webseiten-Fassung (auf neumenne.com/ntdubmachine/lab/ bereits live und dort getestet). `web/` stimmt jetzt Datei für Datei mit der Live-Fassung überein (index.html, app.js, chord.js, style.css). Plugin-Code und `dist/` unverändert; Rechner-Test `web/test/smoke.mjs` grün.
