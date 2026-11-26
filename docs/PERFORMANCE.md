# Leistung, Messwerte und Vergleichsplan

Stand: 26.11.2026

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

Die Beobachtung unterstützt den Versuch, Strukturwissen und vorbereitete aktive Mengen zu nutzen. Sie entscheidet weder die Programmiersprache noch die Wahl einer externen Engine. Es wurden weder RabbitMQ noch lpfg, L-Py, PNlib, COSMOS, GreatSPN, libRoadRunner, C#, Rust oder GPU-Kernel vergleichend gemessen. Wachstum, räumliche Diffusion, Ressourcenwettbewerb und echte Hybridnumerik sind im Mikrobenchmark nicht enthalten.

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
