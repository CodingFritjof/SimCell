# Nativer Simulationskern v1

Seit 02.12.2026 ergänzt der [Konzentrationskern v2](CONCENTRATION_KERNEL.md)
diese unverändert gültige v1-Semantik um gemeinsame Stoffräume und Membranen.

Stand: 01.12.2026. Implementierungsstand und verbindliche Semantik für #14–#20;
Anzeige zu #23. Konkrete Abdeckung und Lücken: [KERNEL_TICKET_COVERAGE.md](KERNEL_TICKET_COVERAGE.md).

Ergänzung: Ein persistenter C++-Dienst mit Start/Pause/Stop, echter Rückspulung und
Modell-/Mengenänderung ist über die Oberfläche erreichbar. [LIVE_CONTROL.md](LIVE_CONTROL.md)
beschreibt Semantik, Bedienung und Protokoll; die nachfolgende Runtime-Semantik bleibt erhalten.

## Ausführungsprofil

`discrete-ticks-v1`: nichtnegative ganzzahlige Molekülzahlen, feste ganzzahlige Ticks,
explizite Reaktionsverzögerungen und gerichteter Transport. Ein Tick entspricht
`tick_seconds` Sekunden. Verzögerung und Feuerabstand sind mindestens ein Tick.
Keine Nullzeitschleifen, kein kontinuierlicher oder SSA-Reaktionssolver.

Alle Definitionen werden beim Laden nach stabilen IDs sortiert. Übergänge werden
nach Priorität (kleinste Zahl zuerst), dann ID ausgewertet. Geteilte, unveränderliche
Modelltabellen und getrennte Laufzustände erlauben unabhängige Wiederholungen.

## Zeitgrenze t → t+1

1. Petri-Freigaben und L-Produktionen lesen Markierung und Module bei t.
2. Übergänge reservieren Ressourcen in stabiler Reihenfolge. Lese-/Inhibitorkanten
   lesen weiterhin den alten Zustand; Verbrauch darf verfügbare Mengen nicht überschreiten.
3. Reaktionen werden mit Fälligkeit t + Verzögerung eingereiht.
4. Bereits reisende Teilchen bewegen sich bis t+1. Ankünfte und fällige Reaktionen
   werden an dieser Grenze übernommen. Neue Produkte können frühestens im nächsten
   Intervall weitere Reaktionen auslösen.
5. Die neue L-Generation wird sichtbar. Bei mehreren Nachfolgern behält der erste
   die Eltern-ID, weitere erhalten monoton neue IDs. Entfernte IDs werden nicht wiederverwendet.

Eine Ableitung kann mehrere oder keine Nachfolger erzeugen. `age` und `value`
sind ganzzahlige Parameter; Regeln haben explizite Prioritäten und Mengenbedingungen.
Kompartimente bleiben in v1 statisch. Neue L-Module erzeugen noch keine neuen Netze.

## Mengen und Raum

Freie, reagierende und reisende Mengen sind getrennte Pools. Je Spezies gilt:

`frei + reagierend + unterwegs = initial + produziert + externe Eingänge − verbraucht − externe Ausgänge`.

Reaktionsquellen und Senken sind explizit bilanziert. Transport erzeugt oder vernichtet
keine Moleküle. Reaktionsprodukte mit Route beginnen erst nach Reaktionsabschluss
zu reisen. Gerichtete Reisezeit ist `max(1, ceil(Weg / Geschwindigkeit / tick_seconds))`.

Optionales Profil `brownian-pcg32-v1` ergänzt unabhängige 3D-Schritte mit
`sigma = sqrt(2 D dt)`, PCG32 pro stabiler Teilchen-ID und Box-Muller-Normalzahlen.
Es verwendet reflektierende Quadergrenzen und Aufnahme am Kugelziel an Tickgrenzen.
Diese endliche Abtastung ist keine exakte kontinuierliche Absorptionssimulation.
Zufallsergebnisse sind innerhalb des aufgezeichneten Compiler-/Plattformprofils exakt
wiederholbar; `log`, `cos`, `sqrt` erlauben kein allgemeines Bitgleichheitsversprechen.

## Lieferumfang und Abgrenzung

Dieser Branch baut den lokalen, seriellen Kern, vollständige Fortsetzung und eine
Anzeige nativer Läufe. Das lokale Live-Gateway besitzt begrenzte Ausgabepuffer (#23).
RabbitMQ-Worker (#22), entfernte Live-Abonnements,
allgemeine dynamische Netzinstanzen (#17), räumlicher Nachbarschaftsindex (#19),
externe Solver (#21) und parallele Ausführung (#24) bleiben getrennte Ausbauschritte.
Die Anzeige spielt ausschließlich native Zustandsbilder ab.

## Bauen und starten

CMake ≥ 3.24, C++20-Compiler (lokal GCC 14.2; CI auch MSVC) und Python 3 für Demo/CLI-Tests.
Nur externe Build-Abhängigkeit ist **nlohmann/json 3.12.0**, MIT, mit SHA-256 im
CMake-Download. JSON wird beim Vorbereiten und Aufzeichnen verwendet, nicht pro Tick.
PCG-Algorithmus und Lizenz stehen unter [third_party](../third_party/NOTICE.md).

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 2
ctest --test-dir build/native -C Release --output-on-failure
./build/native/simcell --model examples/feedback.json --ticks 240 --output build/run.json --checkpoint build/state.json
./build/native/simcell --model examples/feedback.json --resume build/state.json --ticks 120 --output build/continued.json
python3 tools/run_demo.py
```

Visual Studio: Executable `build/native/Release/simcell.exe`, Tests mit `-C Release`.
Die Demo findet das passende Programm automatisch. `--no-open` unterdrückt das
Öffnen des Browsers, `--port` ändert den lokalen Port, `--export-only` erzeugt nur
Dateien unter `build/demo`. `--model examples/diffusion.json` zeigt das räumliche
Zufallsmodell. Ein bereits vorhandener Build lässt sich mit `--skip-build` verwenden.
Die erste Installation benötigt Internet; spätere Builds können den CMake-Cache
oder `FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON` verwenden.

Ohne `--output` simuliert die CLI ohne Zustandsbilder und schreibt nur Manifest und
Messwerte. `--sample-every N` reduziert die Aufzeichnung; Anfang und Ende bleiben
enthalten. Standardgrenze: 1201 Zustände, mit `--max-frames` bis 100000. Überlange
Aufzeichnungen werden vor dem Lauf abgelehnt. Kernzeit wird ohne Modellvorbereitung,
Snapshot-Serialisierung und Dateiausgabe gemessen.

## Modellformat

Die versionierten Beispiele [feedback.json](../examples/feedback.json) und
[diffusion.json](../examples/diffusion.json) sind direkt ausführbar. Unbekannte Felder,
doppelte JSON-Schlüssel, doppelte IDs, fehlende Referenzen, gebrochene Ganzzahlen,
negative Mengen und nichtpositive Verzögerungen werden vor dem Lauf abgelehnt.

| Bereich | Felder / Bedeutung |
| --- | --- |
| Kopf | `schema: simcell.model.v1`, `name`, `units: {time:s, length:um, amount:molecule}`, `tick_seconds` |
| Raum | `space.min/max`: drei Koordinaten; reflektierender Quader für Diffusion |
| Kompartimente | `id`, `position`, `volume_um3 > 0`; Volumen ist in diesem diskreten Profil Metadatum, kein Reaktionsratenfaktor |
| Typen | `species` und `symbols`: eindeutige String-IDs |
| Mengenpools | `places`: `id`, `compartment`, `species`, `initial` (Standard 0) |
| Übergänge | `id`, `compartment`, `delay_ticks ≥ 1`, `period_ticks ≥ 1` (Standard 1), `priority` (Standard 0) |
| Kanten | `inputs`, `outputs`, `reads`, `inhibitors`: jeweils `{place, weight > 0}`; `outputs` optional mit `route` |
| Freigabe | `requires_symbol` prüft, ob im Kompartiment ein solches L-Modul vorhanden ist |
| Routen | `source`, `target`, `kind: directed` mit `speed_um_s` oder `kind: diffusion` mit `diffusion_um2_s`, `capture_radius_um` |
| Module | `id > 0`, `compartment`, `symbol`, `value` (signierte Ganzzahl), `age` (nichtnegative Ganzzahl) |
| L-Regeln | `id`, `symbol`, optional `compartment`, `priority`, `min/max_age`, `min/max_value`, `reads`, `inhibitors`, `successors` |
| Nachfolger | `symbol`; `value` fest oder `value_delta` (Standard 0), `age` fest oder `age_delta` (Standard 1) |
| Grenzen | `rewrite_interval ≥ 1` (Standard 1); `limits.modules/particles` mit höchstens je 1000000 |

Eine Lesekante verlangt mindestens ihr Gewicht; eine Inhibitorkante verlangt strikt
weniger. Jede Transition feuert höchstens einmal pro Tick, wenn ihr Feuerabstand
erreicht ist. Es dürfen mehrere verzögerte Vorgänge derselben Transition unterwegs
sein. Verbrauchs- und Lesekanten sind lokal; nichtlokale Produkte benötigen eine Route.
Wiederholte Kanten derselben Art zum selben Place werden abgelehnt; Gewichte vorher
zusammenfassen. Übergänge ohne Verbrauch sind explizite Quellen, ohne Produktion Senken.

L-Produktionen sind kontextfrei und deterministisch. Die erste passende Regel gemäß
Priorität/ID gewinnt; bei keiner passenden Regel bleibt das Modul unverändert.
`age` ist ein expliziter Regelparameter, keine automatisch fortschreitende biologische
Uhr: Er wird nur durch einen Nachfolger gesetzt oder erhöht. Eine Generationsbarriere
liegt bei jedem Vielfachen von `rewrite_interval`. Neue Module übernehmen zunächst
das Kompartiment des Elternmoduls.

Ganzzahlen (auch IDs/Ticks/Seed) liegen in `[-(2^53−1), 2^53−1]`, Mengen/IDs/Ticks
im nichtnegativen Teilbereich. Namen werden einmalig auf Indizes abgebildet; Places
liegen in kompakten Mengenfeldern, Ereignisse in einer nach Fälligkeit/ID geordneten
Warteschlange. Der Indexpfad hält einen aktiven Übergangssatz und prüft nur schmutzige
Freigaben neu. `--mode reference` prüft alle Freigaben an jeder Grenze; beide Pfade
verwenden dieselbe definierte Feuerreihenfolge.

## API und vollständiger Zustand

`simcell_core` ist eine C++20-Bibliothek. `Model::compile(parse_document(text))`
liefert ein geteiltes `shared_ptr<const Model>`; jeder `Runtime` besitzt eigene
Mengen, Module, Ereignisse, Transporte und Zufallszustände. `advance(n)` führt n
weitere Ticks aus, `advance(0)` ist unverändert. `reset()` stellt denselben Seed
und Anfangszustand wieder her. `apply_inputs(vector<Input>)` übernimmt ein Bündel
von Place-Deltas atomar an der aktuellen Grenze und bilanziert externe Ein-/Ausgänge.
Die CLI liest ein solches Bündel mit `--inputs BATCH.json`:

```json
[{"place":"A.inhibitor","delta":2}]
```

`state()` erzeugt eine vollständige kausale Momentaufnahme. Darin stehen Markierung,
reagierende Mengen, Produktions-/Verbrauchs-/Eingangsledger, Module samt Parametern,
nächste IDs, Feuerzählungen, Cooldowns, alle ausstehenden Reaktionen sowie Teilchen
mit Route, Ziel, Menge, Zeitdaten, Position und beiden PCG-Wörtern. PCG-Wörter sind
16-stellige Hex-Strings, damit auch JSON-Observer keine 64-Bit-Zustände runden.
Diagnostische Arbeitszähler sind kein kausaler Zustand; sie beginnen nach Restore neu.

`checkpoint()` kapselt diesen Zustand mit Schema, vollständigem kanonischem Modell,
Modellkennung, Engineprofil und Seed. `restore()` prüft alles an einer neuen Instanz,
einschließlich Bilanzen, Ereigniszeiten, IDs und RNG-Streams, und ersetzt den Lauf erst
nach Erfolg. Ein ungültiger Checkpoint verändert den bisherigen Lauf nicht.
Der Seed stammt bei `--resume` aus dem Checkpoint; zusätzliches `--seed` wird abgelehnt.
Ein Restore zwischen unterschiedlichen Versionen, Revisionen oder Buildprofilen wird
in v1 bewusst abgelehnt. Es gibt noch keine automatische Checkpointmigration.

Modell- und Zustandskennungen sowie Checksumme sind **FNV-1a64**, keine kryptografische
Signatur. Das Modell selbst wird zusätzlich vollständig verglichen. Definitionslisten
und Kanten werden kanonisch sortiert; ausgelassene und ausdrücklich angegebene Defaults
müssen noch nicht dieselbe Modellkennung ergeben. Zeit-/Zufallseinstellungen und Engine,
Revision, Compiler, System, Architektur und Math-Runtime stehen im Manifest. CMake/Runner
ermitteln die Git-Revision; `+dirty` kennzeichnet lokale Änderungen, `unversioned` ein
Quellpaket ohne Git. Ein explizites `-DSIMCELL_REVISION=...` überschreibt die Ermittlung.

Ein erschöpftes Ressourcen-/Zählerbudget stoppt den Lauf mit Fehler. Nach einem solchen
Lauffehler sind weitere Advances und Checkpoints gesperrt; `reset()` oder ein gültiger
Restore sind erforderlich. Die CLI liefert Exitcode 2 und keinen Erfolgsdatensatz.
Im Batch-Modus erfolgt die Ausgabe nach Abschluss. Der Live-Modus besitzt begrenzte
Snapshot-Puffer, siehe [LIVE_CONTROL.md](LIVE_CONTROL.md). Transaktionale Langzeit-Recorder
mit Crash-Recovery bleiben weitere Arbeit aus #20/#23.

## Referenzfolge des Regelkreises

Bei `tick_seconds=0.25` und den versionierten Modellparametern kommt das erste Signal
bei B an Tick **8**, das erste Protein bei C an Tick **18** und der erste Inhibitor
zurück bei A an Tick **28** an. A wird an Tick **29** geschlossen. Die L-System-
Freigaben und verzögerten Reaktionen erklären die zusätzlichen Grenzen. Die folgenden
Oszillationen sind ein kleines konstruiertes Funktionsmodell, keine kalibrierte Biochemie.

Tests vergleichen diese Folge, komplette handgerechnete Zustände, jeden Referenz-/Index-
Präfix, Wiederholungen, Schrittzerlegung und Fortsetzung mit laufenden Ereignissen.
Die freie Diffusion wird statistisch gegen `6Dt` und bei halbiertem dt geprüft; die
Aufnahme am Ziel benötigt für wissenschaftliche Anwendungen eigene Genauigkeitsstudien.
