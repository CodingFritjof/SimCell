# Architektur und Projektziel

Version 1.0 | 26.11.2026 | Status: Architekturvorschlag

Implementierungsstand 02.12.2026: Der lokale C++20-Kern, die Live-Anzeige und der
[Konzentrationskern v2](CONCENTRATION_KERNEL.md) sind umgesetzt. V2 ergänzt gemeinsame
Räume, konservative Felder, selektive Membranen und Konzentrationssensoren.
Verbindliche v1-Semantik steht in [NATIVE_KERNEL.md](NATIVE_KERNEL.md),
Abdeckung und verbleibendes Zielbild in [KERNEL_TICKET_COVERAGE.md](KERNEL_TICKET_COVERAGE.md).
Die zusätzliche lokale Live-Steuerung stellt [LIVE_CONTROL.md](LIVE_CONTROL.md) vor.

## 1. Ziel und Ausgangspunkt

SimCell setzt die Idee der Arbeit „Modelling spatial and regulatory aspects of intracellular processes - a hybrid approach“ fort. Lokale regulatorische Prozesse und räumliches Verhalten müssen sich gegenseitig beeinflussen. Eine erste Anwendung ist ein Regelkreis aus drei Kompartimenten mit Signalproduktion, Transport, Aufnahme und Rückkopplung.

Die vorhandenen Scans zeigen eine Kopplung von Cell Illustrator und L-Studio über einen PetriKernel mit Dateiaustausch und wiederholten Kernelstarts. Die neue Architektur hält Modelle und Zustand über den gesamten Lauf im Speicher. Die ursprünglichen Laufzeitmessungen sind historische Befunde und keine Messwerte der hier vorgeschlagenen Architektur. In den Scans fehlen die gedruckten Seiten 22, 23 und 26; die ursprüngliche Implementierung liegt nicht als Quellcode vor. [Q01]

Der Nutzer hat drei Anforderungen festgelegt: Der Kern hat Vorrang, das Web dient ausschließlich als Anzeige und RabbitMQ soll verteilte Kommunikation ermöglichen. Modellwahl und Steuerung erfolgen über eine eigenständige CLI/API beziehungsweise den Experimentmanager.

## 2. Aufbau innerhalb eines Workers

```mermaid
flowchart TD
    Input["Modell laden und vorbereiten"] --> Runtime["Native Runtime und Scheduler"]
    Runtime --> PN["Petri-Netz-Kernel"]
    Runtime --> LS["Parametrisches L-System"]
    PN <--> State["Zustand und Kopplung"]
    LS <--> State
    State <--> Spatial["Diffusion und Transport"]
    State --> Output["Messwerte und Zustandsbilder"]
```

Diese Kästen sind Module im selben Worker. Die Pfeile innerhalb der Simulation sind Funktionsaufrufe und Zugriffe auf vorbereitete Speicherbereiche. Die RabbitMQ-Verbindung liegt außerhalb dieser inneren Schleife.

| Modul | Verantwortung | Daten im zeitkritischen Teil |
| --- | --- | --- |
| ModelCompiler | Namen auf IDs abbilden, Netze und Regeln validieren, Abhängigkeiten vorbereiten | Unveränderliche Tabellen und optional generierter Code |
| Runtime/Scheduler | Simulationszeit, Ereignisse, Teilintervalle, reproduzierbare Zusammenführung | Ereigniswarteschlange, Arbeitslisten |
| PetriKernel | Markierungen, Freigaben, Feuervorgänge und Reaktionsraten | Zusammenhängende Mengenfelder, dünn besetzte Kanten |
| LSystemKernel | Regeln gegen alten Zustand auswerten und Nachfolger erzeugen | Typisierte Module, Parameter, Eingabe-/Ausgabepuffer |
| SpatialKernel | Positionen, Nachbarschaften, Transport und Grenzflächen | Positionsfelder, räumlicher Index |
| Coupler | Produktion, Aufnahme, Änderung von Regeln und Topologie abgleichen | IDs, Mengenübertragungen, Änderungslisten |
| Observer/Recorder | Messreihen und optionale Anzeigedaten ableiten | Begrenzter Ausgabepuffer; keine Blockade durch langsame Anzeige |

Die Struktur ist ein Entwurf. Sie verlangt weder Microservices pro Modul noch einen Thread pro Kompartiment.

## 3. Ausführungsformen

**Lokale Baseline:** Ein natives Kommandozeilenprogramm lädt ein Modell, simuliert und schreibt Messwerte. Es funktioniert ohne Browser, .NET oder Broker. Diese Form dient als Leistungs- und Korrektheitsreferenz.

**Verteilter Worker:** Ein dauerhafter Prozess verarbeitet vollständige Simulationsaufträge. Eine mögliche Hülle ist ein .NET-Worker mit RabbitMQ.Client. Er lädt die native Engine einmal und ruft sie über eine schmale C-ABI in Arbeitsblöcken auf. Die Hülle bleibt für Zustellung und Betrieb verantwortlich, die native Engine für die Simulation.

**Anzeige:** Ein separates Gateway liest Zustandsbilder und liefert sie an einen Webviewer. Babylon.js kann die 3D-Ansicht übernehmen. Der Viewer besitzt keinen maßgeblichen Simulationszustand und beeinflusst die Simulationszeit nicht. Die bisher vorgeschlagene serverseitige Webanwendung wird damit zu einer optionalen Beobachtungskomponente.

## 4. Sprache und Komponenten

C++20 ist der bevorzugte erste native Kandidat: lpfg ist in diesem Umfeld verfügbar, numerische C/C++-Bibliotheken lassen sich direkt einbinden und beide eigenen Kernel können dieselben Daten nutzen. Das ist eine Integrationsentscheidung mit guten Optimierungsmöglichkeiten, kein Beleg, dass C++ jedes C#- oder Rust-Programm schlägt. [Q02, Q08, Q09]

| Bereich | Vorschlag | Zeitpunkt |
| --- | --- | --- |
| Native Engine | C++20, CMake | Erste ausführbare Engine |
| Numerische Integration | SUNDIALS/CVODE | Bei kontinuierlichen Reaktionen; kein eigener steifer ODE-Solver |
| SBML-Reaktionsmodelle | libRoadRunner als optionaler Adapter | Wenn vorhandene SBML-Modelle benötigt werden |
| Aufgabenparallelität | Zuerst einfache unabhängige Worker; optional oneTBB im Kern | Nach Messung der seriellen Baseline |
| Zufallsströme | Counter-basierter Generator, etwa Random123 | Für reproduzierbare parallele stochastische Läufe |
| Verteilte Hülle | .NET Worker, RabbitMQ.Client | Nach lokalem Drei-Kompartimente-Modell |
| Native Schnittstelle | C-ABI, C# per P/Invoke, gebündelte Arrays | Nur an der Worker-Grenze |
| Beobachtung | Gateway, optional SignalR/WebSocket und Babylon.js | Nachdem Kern und Recorder funktionieren |
| Messung und Tests | Reproduzierbare CLI-Szenarien, Compiler-Sanitizer; später Google Benchmark | Ab Beginn; Bibliotheksvergleich als eigenes Experiment |

Die genannten Pakete sind Vorschläge, keine bereits installierten Abhängigkeiten. SUNDIALS, libRoadRunner, Random123 und oneTBB sind durch Primärquellen belegt. [Q08-Q11] Ein C#-Kern bleibt ein sinnvoller Gegenkandidat, insbesondere für viele kleine Netze; er muss mit derselben Semantik und denselben Ausgaben gemessen werden. Rust ist ebenfalls technisch geeignet, hat hier aber bisher keinen gemessenen Vorteil.

## 5. Daten und Schnittstellen

Modellbeschreibung, vorbereitete Ausführungsdaten und veränderlicher Zustand werden getrennt. Ein Modell kann von vielen Läufen geteilt werden, deren Zustände und Zufallsströme getrennt bleiben. Indizes und kompakte Arrays vermeiden Namensauflösung und Objektgraphen pro Reaktionsschritt. Für Positionen und Mengen werden nach Messung geeignete Arraystrukturen gewählt; `double` ist zunächst der Standard für kontinuierliche Größen.

Eine native Schnittstelle sollte auf wenige Operationen begrenzt bleiben: Modell vorbereiten, Lauf erzeugen, bis zu einer Zeitgrenze voranschreiten, gebündelte Befehle anwenden, Messwerte entnehmen, Zustand sichern und Lauf freigeben. Eine ABI-Version und explizite Speicherbesitzregeln gehören dazu. Pro Molekül oder L-Symbol wird keine Interop-Methode aufgerufen.

Praktische Verzeichnisstruktur für die spätere Implementierung:

```text
src/core/           native Runtime, Zustand und Scheduler
src/petri/          Petri-Netz-Kernel und vorbereitete Modelle
src/lsystem/        Regeln, Module und parallele Ableitung
src/spatial/        Transport, Diffusion und Geometrie
src/coupling/       Mengenübertragung und Topologieänderungen
src/cli/            eigenständige Ausführung und Experimente
src/worker/         optionale .NET-/RabbitMQ-Hülle
src/viewer/         optionale Webanzeige
tests/             Semantik, Referenzmodelle und Numerik
benchmarks/        reproduzierbare Leistungsversuche
```

## 6. Skalierung

Der erste verteilte Ansatz verteilt Parameterkombinationen, Zufallsreplikate und voneinander unabhängige Zellen auf Worker. Jede eng gekoppelte Simulation bleibt lokal. Das vergrößert den Experimentdurchsatz, ohne innerhalb eines Laufs fortlaufend auf entfernte Teilmodelle zu warten.

Eine einzelne Zelle über mehrere Rechner zu verteilen ist eine zusätzliche Forschungsaufgabe: Räumliche Partitionen benötigen zeitgestempelte Grenzereignisse und ein Verfahren für kausale Synchronisation. RabbitMQ transportiert diese Daten, definiert aber keine verteilte Simulationszeit. Erst ein gemessener Vorteil rechtfertigt diesen Ausbau. Details stehen in COUPLING.md und RABBITMQ.md.

## 7. Nachvollziehbarkeit

Jeder Lauf protokolliert Modellhash, Engine-Revision, Solver samt Toleranzen, Zufallsschlüssel, Simulationszeiten, Präzisionsmodus und Ausgabeprofil. Ein Checkpoint enthält zusätzlich Ereigniswarteschlange, geplante Transporte, L-System-Zustand und Zufallszähler. Nur Mengen und Positionen zu speichern genügt nicht für eine korrekte Fortsetzung.

Deterministische Ereignisreihenfolge und kontrollierte Reduktionsreihenfolgen werden spezifiziert. Bitidentische Ergebnisse über verschiedene CPUs, Compiler und Solverversionen werden zunächst nicht zugesichert; dafür braucht es ein eigenes Reproduzierbarkeitsprofil.
