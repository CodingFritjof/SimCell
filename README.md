# SimCell

SimCell untersucht die Wechselwirkung zwischen intrazellulären Reaktionsnetzen und räumlicher Entwicklung. Petri-Netze steuern lokale Prozesse; ein parametrisches Lindenmayer-System beschreibt veränderliche Strukturen und deren Verhalten. Beide beeinflussen sich während derselben Simulation.

**Priorität: Simulationsleistung und überprüfbare Semantik. Die Weboberfläche ist eine optionale Anzeige.**

Stand: 30.11.2026. Der erste eigenständige **C++20-Simulationskern** führt zeitbehaftete diskrete Petri-Netze, parametrische L-Systeme und räumlichen Transport aus. Das Drei-Kompartimente-Beispiel zeigt die negative Rückkopplung A → B → C → A. Eine kleine grafische Anzeige spielt die vom Kern berechneten Zustände ab. Die C#-Vergleichsgrundlage bleibt erhalten. RabbitMQ und ein Live-Gateway sind weitere Ausbauschritte.

## Kern und Anzeige starten

Voraussetzungen: CMake ≥ 3.24, C++20-Compiler und Python 3. Beim ersten Build wird nlohmann/json 3.12.0 mit festgelegter SHA-256 geladen.

```sh
python3 tools/run_demo.py
```

Das baut den Kern, simuliert 240 Ticks und öffnet die lokale Anzeige unter `http://127.0.0.1:8080`. Abspielen, Einzelschritt, Tempo und Zeitleiste steuern ausschließlich die Wiedergabe. Eigene native JSON-Aufzeichnungen lassen sich importieren. Unter Windows lautet der Python-Aufruf gegebenenfalls `python`.

![Native Aufzeichnung des Regelkreises bei Tick 38](docs/images/native-viewer-desktop.png)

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

Testanforderungen und Implementierungsaufgaben sind im [Epic #1](https://github.com/CodingFritjof/SimCell/issues/1) verknüpft. Die nativen Prüfungen sichern zusätzlich Schedulergrenzen, Kopplung, Zufallsströme, Checkpoints und Stoffbilanzen; Browsertests prüfen die reine Wiedergabe. RabbitMQ-Replays und parallele Topologieänderungen bleiben offen.

## Dokumentation pflegen

Fachliche Änderungen zuerst in den Markdown-Dateien dokumentieren und das Entscheidungsprotokoll aktualisieren. Anschließend mit `python3 tools/build_pdf.py` die PDF neu erzeugen; benötigt werden Python, ReportLab und DejaVu-Schriftarten (Standardpfad unter Linux; alternativ `SIMCELL_FONT_DIR`). Quellen, Messumgebung und Rohdaten bleiben versioniert. Planwerte werden ausdrücklich von Messwerten getrennt.
