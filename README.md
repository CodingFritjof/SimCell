# SimCell

SimCell untersucht die Wechselwirkung zwischen intrazellulären Reaktionsnetzen und räumlicher Entwicklung. Petri-Netze steuern lokale Prozesse; ein parametrisches Lindenmayer-System beschreibt veränderliche Strukturen und deren Verhalten. Beide beeinflussen sich während derselben Simulation.

**Priorität: Simulationsleistung und überprüfbare Semantik. Die Weboberfläche ist eine optionale Anzeige.**

Stand: 01.12.2026. Der eigenständige **C++20-Simulationskern** führt zeitbehaftete diskrete Petri-Netze, parametrische L-Systeme und räumlichen Transport aus. Das Drei-Kompartimente-Beispiel zeigt die negative Rückkopplung A → B → C → A. Die Oberfläche steuert jetzt einen dauerhaft laufenden nativen Prozess und zeigt dessen Zustände. Die C#-Vergleichsgrundlage bleibt erhalten; RabbitMQ folgt als eigener Ausbau.

## Kern und Anzeige starten

Voraussetzungen: CMake ≥ 3.24, C++20-Compiler und Python 3. Beim ersten Build wird nlohmann/json 3.12.0 mit festgelegter SHA-256 geladen.

```sh
python3 tools/run_demo.py
```

Das baut den Kern und öffnet die lokale Oberfläche unter `http://127.0.0.1:8080`. **Start** startet die tatsächliche C++-Simulation; **Pause/Stop** halten sie an. Zurückspulen stellt den echten Kernzustand wieder her. **Neu** setzt Lauf und Historie zurück. Das Schließen des Browsers beendet den Kern nicht; Strg+C im Runner beendet Gateway und Kern. Unter Windows lautet der Python-Aufruf gegebenenfalls `python`.

Oben stehen drei **Beispielmodelle** zur Auswahl: einfach (3 Kompartimente), mittel (8) und komplex (16). Ein Klick auf ein Kompartiment in der Grafik oder Liste öffnet einen Dialog und pausiert den Kern. Aktuelle Mengen lassen sich ohne Neustart ändern; Anfangsmengen, Reaktionszeiten, Hemmschwellen, Positionen und Transportparameter setzen beim Übernehmen den Lauf zurück. [Beispiele, Bedienung und gemessene Grenzen](docs/EXPERIMENTS.md).

**Was passiert in dieser Simulation?** erklärt die Darstellung und zeigt Mengen,
Reaktionsstarts und Transportarten. Ein Klick auf einen Punkt zeigt seinen Stoff,
seine Menge, Herkunft/Ziel und 3D-Position. So lassen sich auch frei wandernde
Diffusionsmoleküle untersuchen. Die Info verändert den Kernzustand nicht.

Unter **Simulation bearbeiten** bleibt der JSON-Editor für zusätzliche Stoffe, Reaktionen und Kanten verfügbar. Die native Validierung prüft jede Modelländerung. [Steuerung, Zurückspulen und Komponenten bearbeiten](docs/LIVE_CONTROL.md) beschreibt auch neue Hemmkanten und Stoffe.

![Komplexes Beispielmodell in der nativen Live-Anzeige](docs/images/examples-complex-desktop.png)

Die bisherige Wiedergabe bleibt mit `python3 tools/run_demo.py --offline` erhalten. `--export-only` erzeugt einen abgeschlossenen Lauf und Checkpoint. JSON-Aufzeichnungen können auch während einer Live-Sitzung zur unabhängigen Ansicht importiert werden; **Zur Live-Simulation** verbindet die Anzeige wieder mit dem bestehenden Kern.

Ohne Anzeige bauen und prüfen:

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 2
ctest --test-dir build/native -C Release --output-on-failure
./build/native/simcell --model examples/feedback.json --ticks 100000
```

Bei Visual Studio liegt die Executable unter `build/native/Release/simcell.exe`. [Kernvertrag, Modellformat und CLI](docs/NATIVE_KERNEL.md), [Anzeige](src/viewer/README.md) und [Ticketabdeckung](docs/KERNEL_TICKET_COVERAGE.md) beschreiben den konkreten Umfang. Die Kompartimente sind in v1 statisch; neue L-Module erzeugen noch keine neuen Netzinstanzen.

## Architekturvorschlag

- Dauerhaft laufender, ohne Web ausführbarer Kern; bevorzugter erster Kandidat: C++20.
- Petri-Netze, L-System, räumlicher Transport und Kopplung arbeiten innerhalb eines Workers im gemeinsamen Speicher.
- RabbitMQ verteilt Simulationsaufträge, Steuerbefehle und Ergebnisbenachrichtigungen an unabhängige Worker und Abonnenten.
- Zunächst werden unabhängige Läufe auf mehrere Rechner verteilt. Eine einzelne eng gekoppelte Zelle wird erst nach Messungen partitioniert.
- Numerische Standardverfahren werden aus bewährten Bibliotheken eingebunden. Ein eigener Kern beschränkt sich auf die benötigte Modellsemantik und Kopplung.

Die Wahl von Sprache und externen Engines ist ein begründeter Vorschlag. Eine belastbare Rangfolge der Laufzeitgeschwindigkeit erfordert vergleichbare Messungen der vollständigen Modelle.

## Dokumentation

| Dokument | Inhalt |
| --- | --- |
| [Nativer Kern v1](docs/NATIVE_KERNEL.md) | Implementierte Zeitsemantik, Build, API, Modellformat und Checkpoints |
| [Live-Steuerung und Bearbeiten](docs/LIVE_CONTROL.md) | Kontinuierlicher C++-Prozess, echte Rückspulung, Mengenänderungen und Modell-Editor |
| [Beispielmodelle und Experimente](docs/EXPERIMENTS.md) | Drei Modellgrößen, Kompartiment-Dialog, Messwerte und konkrete Anzeigegrenzen |
| [Konzentrationen und Membranen](docs/SPATIAL_CONCENTRATIONS.md) | Recherche und Ausbauvorschlag: gemeinsame Stoffräume, Sensoren, Export und räumliche Felder |
| [Ticketabdeckung](docs/KERNEL_TICKET_COVERAGE.md) | Tests, gelieferte Teilumfänge und offene Erweiterungen |
| [Architektur](docs/ARCHITECTURE.md) | Komponenten, Prozessgrenzen und Ausbau |
| [Semantik und Wechselwirkung](docs/COUPLING.md) | Zeit, Zustände, Stoffbilanz und L-System-Regeln |
| [Bibliotheksprüfung](docs/LIBRARY_EVALUATION.md) | Eigenbau, vorhandene Engines und zweite Prüfrunde |
| [RabbitMQ](docs/RABBITMQ.md) | Routing, Verteilung, Reihenfolge und Wiederholung |
| [Leistung und Messungen](docs/PERFORMANCE.md) | Lokale Ergebnisse und offener Vergleichsplan |
| [Umsetzungsfolge](docs/ROADMAP.md) | Kleine, überprüfbare Meilensteine |
| [Quellen](docs/SOURCES.md) | Primärquellen und geprüfte Revisionen |
| [Entscheidungsprotokoll](docs/adr/0001-kernel-and-distribution.md) | Anforderungen, Vorschläge und Entscheidungsschwellen |
| [PDF-Erzeugung](tools/build_pdf.py) | Zusammenhängende Lesefassung aus den versionierten Markdown-Dateien |

## Orientierungsbenchmark ausführen

Der [kleine C#-Prototyp](prototypes/csharp-basic/README.md) verwendet dasselbe Modell wie der C++-Benchmark:

```sh
dotnet run --project prototypes/csharp-basic/SimCell.Basic.csproj -c Release
```

Die C++-Variante:

```sh
mkdir -p build
c++ -O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic benchmarks/coupled_microbench.cpp -o build/coupled_microbench
./build/coupled_microbench
```

Der Benchmark prüft zwei Implementierungen eines kleinen gekoppelten Ringnetz-/L-Modul-Modells auf identische Endzustände. Er vergleicht Datenrepräsentationen, keine externen Engines. Grenzen und Ergebnisse stehen in [PERFORMANCE.md](docs/PERFORMANCE.md).

## Reproduzierbarkeit prüfen

Die [Testgrundform](tests/README.md) verwendet dieselbe Berechnung wie der C#-Prototyp und feste vollständige Referenzzustände. SDK und Pakete sind nachvollziehbar festgelegt:

```sh
dotnet restore SimCell.slnx --locked-mode -m:1
dotnet test SimCell.slnx -c Release --no-restore -m:1
```

Testanforderungen und Implementierungsaufgaben sind im [Epic #1](https://github.com/CodingFritjof/SimCell/issues/1) verknüpft. Native Tests sichern Scheduler, Kopplung, Zufallsströme, Checkpoints, Stoffbilanzen, kontinuierliche Ausführung und Rückspulung. Browsertests prüfen Wiedergabe und echte native Steuerung einschließlich Modelländerung. RabbitMQ-Replays und parallele Topologieänderungen bleiben offen.

## Dokumentation pflegen

Fachliche Änderungen zuerst in den Markdown-Dateien dokumentieren und das Entscheidungsprotokoll aktualisieren. Anschließend mit `python3 tools/build_pdf.py` die PDF neu erzeugen; benötigt werden Python, ReportLab und DejaVu-Schriftarten (Standardpfad unter Linux; alternativ `SIMCELL_FONT_DIR`). Quellen, Messumgebung und Rohdaten bleiben versioniert. Planwerte werden ausdrücklich von Messwerten getrennt.
