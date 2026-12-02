# Kontinuierlicher nativer Lauf

Ergänzung 02.12.2026: Die [v2-Anleitung](CONCENTRATION_KERNEL.md) beschreibt
Felddosen (`domain`, `species`, `delta`, optionale Position), Feld-Checkpoints und
Bearbeitung von Räumen/Membranen. Die nachfolgenden v1-Steueroperationen gelten weiter.

Vertrag für den Ausbau von #15/#20/#23, 01.12.2026.

Der C++-Prozess besitzt Runtime, Simulationsuhr und Laufzustand. Ein lokales Python-
Gateway übersetzt HTTP-Befehle in das native JSON-Zeilenprotokoll und liefert die
letzten Zustandsbilder. Start startet den nativen Lauf. Pause friert ihn ein; Stop
beendet den aktuellen Laufmodus und erhält Zustand und Historie. Zurücksetzen stellt
den Anfangszustand her. Browserabfragen treiben keine Simulationsschritte an.

Zurückspulen pausiert und stellt den echten Kernzustand aus einem vollständigen
Checkpoint plus deterministischer Wiederholung wieder her. Laufzeit-Eingaben werden
mit Tick und Reihenfolge protokolliert. Fortsetzen ohne Änderung spielt auch diese
Eingaben erneut ab. Eine Änderung nach dem Zurückspulen verwirft die bisherige Zukunft
und eröffnet eine neue Fortsetzung. Die aufbewahrte
Historie wird nach Tickfenster und Speicherbudget begrenzt; ältere Zeitpunkte sind
ausdrücklich nicht mehr anwählbar. Exporte und Langzeit-Recording bleiben getrennt.

Mengen lassen sich im pausierten Zustand ändern. Das ist eine bilanzierte externe
Ein-/Ausgabe, keine unprotokollierte Manipulation. Der Modell-JSON-Editor nimmt ein
validiertes Modell an und setzt den Lauf zurück. Ungültige Eingaben verändern weder
Modell noch vorhandene Zukunft. Ein Kompartiment-Dialog ergänzt die Eingabemöglichkeiten;
ein grafischer Petri-Netz-Struktureditor ist ein weiterer Ausbau.

Beobachtungsbilder besitzen einen einzelnen überschreibbaren Ausgabeplatz; langsame
Leser erhalten aktuelle Bilder. Verlässliche Befehlsantworten laufen separat. Eine
blockierte Beobachtung darf den nativen Fortschritt nicht blockieren. Das Gateway
bindet nur an die lokale Loopback-Adresse und akzeptiert Steuerung über denselben
Ursprung. Kein Simulationsschritt läuft in Python oder JavaScript.

Abnahmefälle: eigenständiger Fortschritt ohne Browserabfrage, Start/Pause/Stop/Reset,
echte Rückspulung und gleiche Fortsetzung einschließlich Zufall/Transport, Eingabe-
Replay ohne doppelte Zugabe, neue Fortsetzung nach Bearbeitung, Modellvalidierung,
begrenzte Historie, langsamer Observer sowie End-to-End-Browsersteuerung.

## Starten und bedienen

```sh
python3 tools/run_demo.py
```

Voraussetzungen sind unverändert: CMake ≥ 3.24, C++20-Compiler und Python 3.
Das Gateway benötigt ausschließlich die Python-Standardbibliothek. Die CLI wird
einmal gebaut und als dauerhafter Kindprozess gestartet, zunächst bei Tick 0.

| Bedienelement | Wirkung im Kern |
| --- | --- |
| Start / Fortsetzen | Kontinuierlicher Fortschritt; Standardtempo eine Simulationssekunde pro realer Sekunde |
| Pause | Hält an einer nativen Tickgrenze; Fortsetzen erhält die bisherige Zukunft |
| Stop | Hält an und markiert den Lauf gestoppt; Zustand/Historie bleiben zur Untersuchung erhalten |
| Einzelschritt vorwärts | Genau ein weiterer Tick bei pausiertem/gestopptem Lauf |
| Zurück / Zeitleiste | Pausiert und stellt den angewählten Tick im Kern wieder her |
| Neu | Anfangszustand mit gleichem Seed, leere Historie und Eingabejournal |
| Tempo | Ändert nur das Verhältnis von Wandzeit zu Simulationszeit; die Modell-Tickdauer bleibt gleich |

Das Schließen eines Browserfensters beendet keine Simulation. Ein erneut geöffnetes
Fenster unter derselben Adresse beobachtet denselben laufenden Kern. Strg+C im
Runner beendet Gateway und nativen Prozess. Ohne Gateway kann der native Prozess
über sein Zeilenprotokoll oder die bestehende Batch-CLI verwendet werden.

Der bisherige Dateimodus bleibt verfügbar:

```sh
python3 tools/run_demo.py --offline --ticks 240
python3 tools/run_demo.py --export-only --ticks 240
```

`--ticks` und `--sample-every` gehören zu diesen Exportmodi. Der Live-Modus besitzt
keine vorher festgelegte Endzeit. Ein importierter Lauf ersetzt nur die Anzeige;
der bestehende Kern läuft unverändert weiter. Mit **Zur Live-Simulation** kann man
zu ihm zurückkehren.

## Beispiel: Inhibitor zugeben

Der direkte Weg: **Kompartiment A anklicken**. Ein laufender Kern pausiert automatisch.
Unter **Aktuelle freie Mengen** beispielsweise `A.inhibitor` auf `5` setzen und
übernehmen. Das ist die absolute freie Menge, keine Zugabe von fünf Molekülen.
Dialog schließen und **Fortsetzen** wählen. Über die folgenden bisherigen Felder
lassen sich alternativ relative Mengenänderungen eingeben:

1. **Pause** drücken und **Simulation bearbeiten** aufklappen.
2. Mengenpool **A.inhibitor**, Änderung **5**, **Menge übernehmen** wählen.
3. **Einzelschritt** oder **Fortsetzen** drücken.

Die Zugabe wird als externe Quelle bilanziert, der Zeittick bleibt dabei unverändert.
Die vorhandene L-Regel `A.close` liest die neue Menge und schließt A an der nächsten
Barriere. Schon gestartete Reaktionen und Transporte werden dadurch nicht rückwirkend
entfernt. Negative Deltas entnehmen freie Moleküle; eine übergroße Entnahme wird
atomar abgelehnt.

Nach dem Zurückspulen gibt es zwei Fälle: Ohne neue Eingabe wird dieselbe Fortsetzung
einschließlich früherer Dosen wiederholt. Mit einer neuen Dosis wird die frühere Zukunft
verworfen. Eine ungültige Dosis lässt die bisherige Zukunft vollständig erhalten.

## Komponenten bearbeiten

Der neue [Kompartiment-Dialog](EXPERIMENTS.md) bearbeitet bestehende Anfangsmengen,
Reaktionsverzögerungen/-abstände, PN-/L-Aktivierungs- und Hemmschwellen, Positionen,
Volumenmetadaten und ausgehende Geschwindigkeiten/Diffusionsparameter.
**Parameter übernehmen · Lauf zurücksetzen** startet mit den geänderten Anfangsmengen
bei Tick 0. Die bisherigen aktuellen Mengen werden dabei nicht als Anfangsmengen
übernommen. Die Dropdown-Auswahl stellt die ursprünglichen Beispiele wieder her.

Die Ausgangsdefinition liegt weiterhin in [examples/feedback.json](../examples/feedback.json).
Unter **Simulation bearbeiten → Netze und L-Regeln bearbeiten (JSON)** kann sie nun
auch in der Oberfläche geändert werden. **Modell übernehmen und Lauf zurücksetzen**
übergibt den Text an den C++-Compiler; erst ein gültiges Modell ersetzt den Lauf.
Doppelte JSON-Schlüssel, unbekannte Felder und fehlende Referenzen werden abgelehnt.

| Änderung | Stelle im Modell |
| --- | --- |
| Anfangsmenge | `places`: Eintrag `A.inhibitor`, Feld `initial`, beispielsweise 5 |
| Reaktionen/Gewichte/Verzögerungen | `transitions`, `inputs`, `outputs`, `delay_ticks`, `period_ticks` |
| Direkte Hemmung einer Reaktion | `inhibitors` im betreffenden Übergang |
| Petri-Netz → L-System | `rules.reads` und `rules.inhibitors` |
| L-System → Petri-Netz | `transitions.requires_symbol` |
| Raum/Transport | `compartments.position`, `routes` |

Um `A.emit` direkt zu hemmen, dieses Feld zu seinem bestehenden Übergangsobjekt hinzufügen:

```json
"inhibitors": [{"place":"A.inhibitor","weight":1}]
```

Dann ist `A.emit` gesperrt, sobald die alte Markierung mindestens ein Inhibitor-Molekül
enthält. Die Kante verbraucht nichts. Das ergänzt die vorhandene L-System-Freigabe.

Für einen zusätzlichen Hemmstoff `drug`: `drug` in `species` aufnehmen, in `places`
einen Pool `{ "id":"A.drug", "compartment":"A", "species":"drug", "initial":0 }`
anlegen und im gewünschten Übergang eine Inhibitorkante auf `A.drug` ergänzen.
Nach dem Übernehmen erscheint der neue Pool in der Mengenauswahl.

**Aktives Modell herunterladen** speichert die validierte Definition als JSON.
Die ursprüngliche Datei im Repository wird durch eine Oberflächenänderung nicht
automatisch überschrieben. **Checkpoint herunterladen** speichert den aktuellen
vollständigen Runtime-Zustand für die bestehende CLI-Fortsetzung. Noch bevorstehende
Eingaben der Live-Historie und die gesamte Live-Sitzung sind darin nicht enthalten;
dafür wäre ein eigenes dauerhaftes Sitzungsarchiv nötig.

## Historie und Geschwindigkeit

Standard: 4096 Ticks Verlauf, ein vollständiger Checkpoint je 128 Ticks, Speicherziel
64 MiB serialisierte Checkpoint-/Eingabedaten. Die JSON-Objekte und der Allocator
benötigen zusätzlichen RAM; dies ist kein RSS-Limit. Bei `tick_seconds=0.25` entspricht
das Tickfenster ungefähr 17 Minuten Rückspulung.
Ein vor dem Fensterrand liegender Ankercheckpoint ermöglicht die exakte Wiederholung;
die tatsächlich verfügbare Untergrenze steht in der Oberfläche. Das Speicherziel kann
das Fenster verkürzen. Mindestens ein vollständiger Checkpoint bleibt erhalten, auch
wenn ein sehr großes Modell allein das Speicherziel übersteigt. Das Budget ist somit
ein Ziel für die optionale Historie, kein Limit der gesamten nativen Runtime.

```sh
python3 tools/run_demo.py --history-ticks 8192 --checkpoint-every 128 --history-mb 128
```

Die laufende Historie liegt im Arbeitsspeicher; sie ersetzt kein wissenschaftliches
Langzeit-Recording. Rückspulung und Fortsetzung gelten innerhalb des aufgezeichneten
Engineprofils. Periodische Checkpoints und Beobachtungsbilder haben messbaren Aufwand;
die unveränderte Batch-CLI bleibt der Ausführungspfad ohne Live-Historie.

Das native Ausgabe-Momentbild ist auf einen überschreibbaren Platz begrenzt, mit
höchstens 10 Bildern pro Sekunde. Das Gateway behält das aktuellste Bild; die Oberfläche
fragt es etwa fünfmal pro Sekunde ab und hält höchstens 1201 Bilder beziehungsweise
200000 Teilchen-/Moduleinträge. Angezeigte Lücken sind fehlende Observerbilder, keine
fehlenden Kernschritte. Die reine Abfrage erzeugt keinen Simulationsfortschritt.
Langsame stdout-Leser blockieren ausschließlich den Ausgabethread. Befehlsantworten
besitzen eine separate, auf acht Einträge begrenzte Warteschlange.

## Protokoll und Zuständigkeit

```sh
./build/native/simcell --model examples/feedback.json --serve
```

Solange stdin offen bleibt, kann eine Steuerung NDJSON-Zeilen senden:

```json
{"id":1,"op":"start"}
{"id":2,"op":"pause"}
{"id":3,"op":"seek","tick":8}
{"id":4,"op":"inputs","inputs":[{"place":"A.inhibitor","delta":5}]}
{"id":5,"op":"start"}
{"id":6,"op":"shutdown"}
```

Weitere Operationen: `status`, `stop`, `reset`, `step` (optional `ticks`), `speed`,
`checkpoint`, `model` (entweder `model` als Objekt oder `model_text` als unveränderter
Editor-Text). Antworten tragen dieselbe ID und `ok`; spontane Bilder haben den Typ
`snapshot`. Eine monoton wachsende `serial` verhindert veraltete Anzeigen. Eine neue
Gateway-Instanz besitzt eine neue `instance_id`. stdin-EOF fährt den Dienst herunter.
Der Prozess ist zunächst `ready`, ohne Fortschritt bis `start`.

| Teil | Zuständigkeit |
| --- | --- |
| `LiveSession` / nativer Owner-Thread | Runtime, Uhr, Schrittfolge, Laufstatus, Checkpoints, Journal und Wiederholung |
| Nativer Ein-/Ausgabethread | Begrenzte Befehls-/Observerkommunikation; kein Zugriff auf den Runtime-Zustand |
| `tools/live_gateway.py` | Prozess starten, Befehle weiterreichen, Antworten zuordnen und letzten Zustand liefern |
| Browser | Zustände projizieren, Steuerelemente und Modelltext; keine fachliche Simulation |

`GET /api/state` liest nur den Gateway-Cache. `POST /api/command` reicht einen Befehl
ohne vom Client vergebene ID an den Kern. Mutationen benötigen `application/json`,
sind auf 2 MiB begrenzt und werden für fremde Origins/Hosts abgelehnt. Anbindung:
`127.0.0.1`; dies ist ein lokaler Entwicklungsdienst, kein öffentliches Hosting.
Bei einem Timeout werden Befehle nicht automatisch erneut gesendet, da sie bereits
ausgeführt worden sein können. Der aktuelle Zustand bleibt über die Statusanzeige prüfbar.

`GET /api/examples` liefert den versionierten Katalog mit Definitionsgrößen;
`GET /api/examples/simple`, `/medium`, `/complex` liefern ausschließlich bekannte
Modelldefinitionen. Diese GET-Abfragen verändern den nativen Lauf nicht. Ein Modell
wird erst durch den bestehenden nativen `model`-Befehl übernommen und validiert.

## Verifikation und weitere Arbeit

`tests/native/test_live.py`: 16 Prozess-/Gatewayfälle, einschließlich echter blockierter
stdout-Ausgabe, Eingabe-Replay, fehlerhafter Eingaben, Speicherdruck und freier Diffusion.
`tests/viewer/test_live_browser.py`: zwölf End-to-End-Fälle für native Steuerung,
Rückspulung, Inhibitor-Zugabe, Editor/Downloads, Browserneuverbindung, Offlineansicht
und Mobilansicht sowie Beispielauswahl und Kompartiment-Bearbeitung. Sechs weitere
native Beispielprüfungen decken komplexe Wiederholung, Referenzpfad, Stoffbilanz,
Checkpoint-Fortsetzung, Zurückspulen und den Katalog ab. Die bisherigen Native-/C#-/Wiedergabetests bleiben erhalten.

Offen bleiben insbesondere dauerhaftes Sitzungsarchiv/Crash-Recovery, RabbitMQ,
WebSocket-Abonnements für entfernte Clients, ein grafischer Petri-Netz-Editor und
dynamisches Erzeugen vollständiger Netzinstanzen. Diese Lieferung verändert keine
kontinuierlichen Solverprofile und verspricht keine harte Echtzeit-Wandzeit.
