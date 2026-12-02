# Leistung, Messwerte und Vergleichsplan

Stand: 01.12.2026

## 1. Was tatsächlich gemessen wurde

Ein eigener C++-Orientierungsbenchmark vergleicht zwei Darstellungen desselben kleinen gekoppelten Modells: 512 Ringnetze mit jeweils einem Token und einem parametrischen, nicht wachsenden L-Modul. Der alte Modulzustand beeinflusst das Feuern, die alte Tokenposition die nächste Modulproduktion. Beide Richtungen lesen den vorherigen Makroschritt.

Eine Variante durchsucht bei jedem Schritt alle Stellen. Die zweite speichert die aktive Stelle direkt. Beide werden im selben optimierten Programm ausgeführt; die vollständigen kanonischen Endzustände werden verglichen. Zusätzlich gibt es einen von Hand berechneten Ein-Schritt-Prüffall und 20 kleine Kombinationen aus Ringgröße und Schrittlänge.

Das ist ein Vergleich einer allgemeinen Suche mit einer für Ein-Token-Ringe spezialisierten Darstellung. Er ist kein vollständiger Dependency-Graph-Kernel und kein Nachweis für einen generellen Vorteil bei dichten, dynamischen oder stochastischen Netzen.

## 2. Lokales Ergebnis

CPU: Intel Xeon Platinum 8573C, x86_64. Compiler: GCC 14.2.0. Optionen: `-O3 -DNDEBUG -std=c++20`; ein Thread. Pro Zeile 512 Instanzen, 2.048 Makroschritte, sieben Wiederholungen, wechselnde Ausführungsreihenfolge. Gemessen wird nur die Entwicklungsschleife; Vorbereitung und abschließender Zustandsvergleich liegen außerhalb.

| Stellen je Netz | Vollständige Suche, Median | Aktive Stelle, Median | Verhältnis Suche / Index |
| --- | --- | --- | --- |
| 2 | 9,684 ms | 1,999 ms | 4,84 |
| 32 | 19,233 ms | 2,833 ms | 6,79 |
| 128 | 60,851 ms | 3,416 ms | 17,82 |

Rohdaten: `benchmarks/results/local-2026-11-26.csv`. Umgebung: die benachbarte JSON-Datei. Quellcode: `benchmarks/coupled_microbench.cpp`. Die Ergebnisse stammen aus einer geteilten Ausführungsumgebung ohne CPU-Pinning oder Frequenzkontrolle; sie sind Orientierungswerte.

Die Beobachtung unterstützt den Versuch, Strukturwissen und vorbereitete aktive Mengen zu nutzen. Sie entscheidet weder die Programmiersprache noch die Wahl einer externen Engine. Beim ersten Versuch wurden weder RabbitMQ noch lpfg, L-Py, PNlib, COSMOS, GreatSPN, libRoadRunner, C#, Rust oder GPU-Kernel vergleichend gemessen. Der spätere C#-Vergleich steht in Abschnitt 6. Wachstum, räumliche Diffusion, Ressourcenwettbewerb und echte Hybridnumerik sind im Mikrobenchmark nicht enthalten.

## 3. Priorität der Optimierungen

1. Modell vorbereiten und alle Laufzustände im Speicher halten.
2. Mengen, Kanten und Module kompakt ablegen; wiederholte Namenssuche und temporäre Objekte vermeiden.
3. Bei Änderungen nur abhängige Reaktionen und räumliche Bereiche aktualisieren.
4. Petri-Netze und L-System in Blöcken koppeln; Sprach- und Prozessgrenzen selten überschreiten.
5. Unabhängige Läufe parallel ausführen und danach Parallelität innerhalb eines Laufs messen.
6. Erst nach Profiling Codegenerierung, SIMD und GPU-Ausführung untersuchen.

Diese Reihenfolge ist ein Vorschlag aus der Architektur und dem begrenzten lokalen Versuch. Für ein konkretes Modell kann die Reihenfolge anders ausfallen.

## 4. Geplanter fairer Vergleich

| Versuch | Varianten | Wesentliche Messgröße |
| --- | --- | --- |
| Viele kleine Netze | Eigener C++-/C#-Kern; passender externer Adapter | Ereignisse je Sekunde und Gesamtzeit |
| L-System-Ableitung | Eigener Kern, lpfg, L-Py | Module je Sekunde einschließlich Regelaufrufen |
| Vollständige Rückkopplung | Kombinationen bei identischen Modellregeln | Simulierte Zeit pro realer Sekunde |
| Topologieänderung | Statisch, seltene und häufige Neubildung | Neuaufbaukosten, Speicher und Gesamtzeit |
| Ausgabe | Aus, Recorder, zusätzlich Liveanzeige | Zusatzkosten und Speichermaximum |
| Verteilung | Lokal; RabbitMQ-Jobverteilung; später Partitionen | Durchsatz, p50/p95/p99 und Skalierungseffizienz |
| Numerik | Gleiche Gleichungen und Zielgenauigkeit | Fehler und Laufzeit gemeinsam |

Vor einem Vergleich werden Modellfälle und gewünschte Messgrößen festgelegt. Installation, unterstützte Semantik und Eingriffsschnittstellen sind Zulassungskriterien. Eine ungeeignete Engine wird als nicht vergleichbar markiert und erhält keinen künstlichen Geschwindigkeitsrang.

## 5. Messprotokoll

Versionen, Modellhash und Hardware aufzeichnen. Release-Builds mit identischer mathematischer Präzision nutzen, Aufwärmphase ausweisen und mehrere Wiederholungen durchführen. Bei .NET werden JIT/AOT-Modus und Aufwärmverhalten explizit festgehalten. Modellkompilierung und Ladezeit werden separat und zusätzlich als Gesamtzeit berichtet.

Bei gleicher deterministischer Semantik Zustände und Ereignisse vergleichen. Bei verschiedenen stochastischen Algorithmen werden Verteilungen und Zielgrößen mit vorab definierten Fehlertoleranzen geprüft; identische Einzelpfade sind dann kein allgemeines Kriterium. Solverprofile mit anderer Genauigkeit werden nicht als bloß schnellere Implementierung ausgegeben.

RabbitMQ-Messungen variieren Nachrichtengröße, Batching, Bestätigungen, Queue-Typ, Replikation und Zahl der Abonnenten. Für Rückkopplungen zählt die Ende-zu-Ende-Verzögerung einschließlich Wartezeit. Eine hohe Nachrichtenrate allein entscheidet nicht über den schnellsten Simulator.

Ein Kandidat wird bevorzugt, wenn er die Modellsemantik erfüllt und auf den vereinbarten repräsentativen Fällen einen reproduzierbaren Gesamtvorteil bei vertretbarer Einbettung zeigt. Eine feste Prozenthürde wird erst mit den Zielmodellen festgelegt.

## 6. Nachtrag: kleinster C#-Vergleichsprototyp

Am 26.11.2026 wurde ein direkter C#-Port des eingeschränkten Testmodells ergänzt: `prototypes/csharp-basic/Program.cs` und eine .NET-10-Projektdatei, ohne zusätzliche Pakete. Beide Suchvarianten sind enthalten. Ein allgemeiner Petri-Netz-/L-System-Kern wird damit nicht beansprucht.

Release-Build: erfolgreich, keine Warnungen oder Fehler. Die 20 kleinen Grenzfälle, der von Hand berechnete Prüffall und vollständige Zustandsvergleiche zwischen den C#-Varianten liefen durch. Die drei großen Prüfsummen stimmen mit den C++-Ausgaben überein.

Die C++-Variante wurde für diesen Vergleich neu gebaut und unmittelbar vor C# auf derselben Maschine ausgeführt. Je Größe gelten wieder 512 Instanzen, 2.048 Schritte, sieben Wiederholungen und Medianzeiten der Entwicklungsschleife. CPU: Intel Xeon Platinum 8573C. C++: GCC 14.2.0, `-O3 -DNDEBUG -std=c++20`. C#: SDK 10.0.404, Runtime 10.0.15, Release-JIT mit abgeschalteter TieredCompilation und Aufwärmläufen.

| Stellen je Netz | C++ vollständige Suche | C# vollständige Suche | C++ aktive Stelle | C# aktive Stelle |
| --- | --- | --- | --- | --- |
| 2 | 9,005 ms | 5,936 ms | 2,012 ms | 4,438 ms |
| 32 | 21,116 ms | 61,278 ms | 3,202 ms | 6,148 ms |
| 128 | 61,932 ms | 277,268 ms | 3,651 ms | 6,737 ms |

Bei direkt gespeicherter aktiver Stelle liegt C# in diesem Versuch etwa um Faktor 1,85 bis 2,21 hinter C++. Bei der vollständigen Suche ist C# im kleinsten Fall schneller und in den größeren Fällen langsamer. Das Ergebnis beschreibt die konkrete einfache Portierung und dieses Modell, keine allgemeine Sprachrangfolge. C# wurde nicht durch NativeAOT, gezieltes SIMD oder weitere Datenoptimierungen angepasst.

Beide Programme wurden als getrennte Prozesse nacheinander in einer geteilten Umgebung gemessen. CPU-Pinning und Frequenzkontrolle fehlen. Start, Kompilierung, Vorbereitung und abschließende Vergleiche sind nicht Teil der Zeitmessung. Die Daten ergänzen den ersten C++-Versuch; sie ersetzen dessen Rohdaten nicht.

Rohdaten: `benchmarks/results/cpp-for-csharp-2026-11-26.csv`, `benchmarks/results/csharp-basic-2026-11-26.csv`. SDK, Runtime, Quellhashes und Messbedingungen: `benchmarks/results/csharp-basic-2026-11-26.environment.json`. Die bisherigen Aussagen über noch nicht gemessene externe Engines bleiben bestehen.

## Nativer Kern v1: vorbereitete Abhängigkeiten (30.11.2026)

Die ausführbare Engine erlaubt `--mode reference` (alle Freigaben pro Tick) und
`--mode indexed` (Abhängigkeiten und aktiver Übergangssatz). Beide verwenden dieselbe
Reihenfolge und identische fachliche Semantik. Der Benchmark prüft vor und nach jedem
Messlauf die Kennung des **vollständigen kausalen Endzustands** auf Gleichheit.
Die Semantiktests vergleichen außerdem vollständige Präfixzustände.

```sh
python3 benchmarks/native_benchmark.py --engine build/native/simcell --ticks 100000 --dormant 1000 --repetitions 5
```

100000 Ticks je Fall, ein Aufwärmlauf pro Pfad, fünf gemessene Wiederholungen mit
wechselnder Reihenfolge. GCC 14.2.0, Release (`-O3 -DNDEBUG`, ohne Fast-Math,
`-ffp-contract=off`), x86_64, glibc 2.41. Gemessen wird die serielle `advance`-Zeit;
Modellvorbereitung, Start, Zustandsserialisierung und Ergebnisdateien sind ausgeschlossen.
Die JSON-Rohdaten enthalten zusätzlich Prozesszeiten, Engine-Revision, Modellkennung,
Benchmark-Quellhash und alle Wiederholungen.

| Modell | Referenz, Median | Index, Median | Referenz / Index | Freigabeprüfungen Referenz / Index |
| --- | --- | --- | --- | --- |
| Gekoppelter Drei-Kompartimente-Regelkreis | 12,246 ms | 10,660 ms | 1,15 | 400000 / 142001 |
| Ein umlaufendes Token, 1000 dauerhaft inaktive Übergänge | 234,363 ms | 5,944 ms | 39,43 | 100200000 / 201000 |

Der große Vorteil entsteht beim dünn aktiven Modell durch vermiedene Freigabeprüfungen.
Das kleine gekoppelte Modell verbringt mehr Zeit mit Ereignissen, L-Regeln und Transport;
dort ist der Unterschied kleiner und wegen der kurzen absoluten Zeiten schwankungsanfällig.
Die geteilte Ausführungsumgebung hat keine Frequenzkontrolle oder CPU-Pinning.
Die Werte sind Orientierung und kein produktionsfähiges Durchsatzversprechen.

Rohdaten: [native-v1-2026-11-30.json](../benchmarks/results/native-v1-2026-11-30.json).
Diese Messung vergleicht zwei native Ausführungspfade. Die vollständige Engine hat
eine andere Semantik als der alte Basic-Mikrobenchmark; aus diesen Zahlen folgt daher
kein neuer C#/C++-Vergleich und kein Geschwindigkeitsnachweis gegenüber externen Engines.

## Gemischte Beispielmodelle (01.12.2026)

Die [neuen Experimente](EXPERIMENTS.md) enthalten 8 Kompartimente mit 48 Reaktionen
und 16 Kompartimente mit 192 Reaktionen, einschließlich räumlicher Diffusion und
wechselseitiger PN-/L-Freigaben. Der komplexe Fall erzeugt und löscht zusätzlich
L-Module. Endliche Stoffvorräte begrenzen die unveränderten Modelle.

5000 Ticks, ein Aufwärmlauf und fünf Messläufe im nativen Indexpfad, Seed 42,
GCC 14.2.0 Release, ein Simulationsthread: Median der reinen Kernzeit
**11,051 ms** für Mittel und **2,525 s** für Komplex. Prozessmediane einschließlich
Vorbereitung/Abschluss: **13,569 ms** und **2,562 s**. Die komplexe Berechnung
umfasst 147522 Reaktionsstarts und 32827326 Teilchenfortschritte. Modell-/Binary-/
Skripthashes, Engine-Revision und Rohzeiten stehen in
[examples-2026-12-01.json](../benchmarks/results/examples-2026-12-01.json).

Ein separater Exportlauf mit 21 Zustandsbildern des komplexen Modells benötigte
4,059 s Prozesszeit und erzeugte 52,0 MB JSON. Deshalb Ausgabe und Kern getrennt
messen und für den kleinen Datei-Viewer deutlich seltener abtasten. Dies ist ein
einmaliger Exportvergleich in einer geteilten Umgebung, keine Kapazitätsgrenze oder
harte Live-Durchsatzzusage. Vollständige Endzustandskennungen waren innerhalb jedes
Modells über alle Wiederholungen und die geänderte Beobachtung identisch.

## Konzentrationskern v2 (02.12.2026)

```sh
python3 benchmarks/field_benchmark.py --engine build/native/simcell --ticks 1000 --repetitions 5
```

Ein Aufwärmlauf und fünf Messläufe je Modell, Seed 42, ein nativer Simulationsthread,
GCC 14.2.0 Release (`-O3 -DNDEBUG`, `-ffp-contract=off`), x86_64/glibc 2.41 auf
einem geteilten AMD-EPYC-9V45-Host. Kein CPU-Pinning oder Frequenzmanagement.
Die Rohdaten dokumentieren die tatsächlich gebaute Revision
`6e127b0141e3b879e53ebef36e54ec7befe2b4d9` und Binary-/Modell-/Skripthashes.

| Fall | Knoten / Stoffe | 1000 Ticks Kernzeit, Median | Prozesszeit, Median |
| --- | --- | --- | --- |
| Gemeinsamer Produktions-/Exportregler | 2 / 1 | 0,059 ms | 1,924 ms |
| Räumliches Cytosol mit selektiver Membran | 161 / 2 | 14,166 ms | 15,762 ms |
| Sekretorischer Weg mit Paketen | 5 / 3 | 0,372 ms | 2,211 ms |
| Gemischter Pool, 64 × 64 × 1 Anzeigevoxel | 1 / 2 | 0,016 ms | 2,118 ms |
| Räumlich 16 × 16 × 1 | 256 / 2 | 4,227 ms | 5,743 ms |
| Räumlich 32 × 32 × 1 | 1024 / 2 | 17,386 ms | 19,470 ms |
| Räumlich 64 × 64 × 1 | 4096 / 2 | 74,757 ms | 80,673 ms |
| Räumlich 16 × 16 × 16 | 4096 / 2 | 103,763 ms | 112,487 ms |
| Räumlich 32 × 32 × 32 | 32768 / 2 | 884,088 ms | 936,685 ms |

Die Skalierungsfälle halten Voxelabstand 1 µm und Tickdauer 0,02 s fest; sie
vergrößern den physikalischen Raum. Sie sind **keine Gitterkonvergenzmessung bei
gleicher Geometrie**. Beide Stoffe besitzen aktive Diffusionskoeffizienten; ein
Anfangsimpuls und ein gleichförmiger zweiter Stoff testen auch stationäre Arbeit.
Gemischt und räumlich sind unterschiedliche physikalische Annahmen, kein fairer
Enginevergleich. Bei gemischten Pools entfällt die innere Diffusionsrechnung.
Die sehr kurzen Zeiten unter 1 ms sind besonders schwankungsanfällig.

Die Kernzeit misst ausschließlich `advance`. Prozesszeit enthält zusätzlich Laden,
Modellvorbereitung, Invarianten, Zustandskennung und JSON-Zusammenfassung. Alle
Wiederholungen und ein separater Exportlauf besitzen je Modell dieselbe vollständige
Endzustandskennung; jeder exportierte Zustand besteht die unabhängige exakte
Quantenbilanz pro Stoff.

Der größte Fall führt 190464000 Flussupdates aus. Seine Zahlenarrays benötigen
2,048 MB für kausale Feldmengen/Flussreste/Zähler plus 0,524 MB Solver-Arbeitsarrays.
Diese berechneten **Nutzdatenumfänge sind kein gemessenes RSS** und schließen Modell-
geometrie, Container/Allocator, PN-Zustand, Historie und Browser aus. Ein vollständiger
Checkpoint als JSON hat 4,139 MB. Ein separater Export mit fünf Bildern erzeugte
25,401 MB und benötigte 1,147 s Prozesszeit. Er überschreitet damit bereits das
20-MB-Importlimit des kleinen Viewers. Seltenere Ausgabe, kleinere Felder oder ein
späteres binäres Streaming sind nötig, bevor große Ergebnisse komfortabel live werden.

Das zeigt die erwartete Abhängigkeit von Kanten × Stoffen × Unterzeitschritten;
eine Erhöhung von D bzw. Verkleinerung der Voxel kann zusätzliche Unterzeitschritte
erzwingen. Die lokalen Werte sind keine Hardwarekapazitätsgrenze und keine Aussage
über BioFVM, Smoldyn, MCell oder VCell. Deren Adapter/gleiche Vergleichsmodelle bleiben #21.

Numerische Fehler werden getrennt in den [analytischen Feldprüfungen](CONCENTRATION_KERNEL.md)
berichtet: exakte Bilanz, endliche Mengenauflösung und physikalische Näherung haben
verschiedene Abnahmekriterien. Rohdaten:
[fields-2026-12-02.json](../benchmarks/results/fields-2026-12-02.json).
