# SimCell: Epic und umsetzbarer Backlog

Stand: 30.11.2026. Epic: [#1](https://github.com/CodingFritjof/SimCell/issues/1). Die Ticketbeschreibungen enthalten konkrete Fälle, Abnahmebedingungen und Abhängigkeiten. Die Testanforderungen wurden zuerst angelegt.

Die erste native Implementierung und Anzeige liegen in [PR #27](https://github.com/CodingFritjof/SimCell/pull/27)
gegen den neu von main angelegten Branch `integration/simulation-kernel-v1`.
[KERNEL_TICKET_COVERAGE.md](KERNEL_TICKET_COVERAGE.md) dokumentiert für jedes Kern-/Testticket
den tatsächlich gelieferten Umfang und die verbleibenden Erweiterungen.

## 1. Qualitätssicherung vor Implementierung

| Kennung | Ticket | Priorität |
| --- | --- | --- |
| T01 | [#2: Testprojekt, CI und Reproduzierbarkeitsvertrag aufbauen](https://github.com/CodingFritjof/SimCell/issues/2) | P0 |
| T02 | [#3: Handgerechnete Referenzfälle und vollständige Golden States sichern](https://github.com/CodingFritjof/SimCell/issues/3) | P0 |
| T03 | [#4: Wiederholungen, Neuinitialisierung und Zustandsisolation prüfen](https://github.com/CodingFritjof/SimCell/issues/4) | P0 |
| T04 | [#5: C# und C++ sowie Referenz- und Indexpfad schrittweise abgleichen](https://github.com/CodingFritjof/SimCell/issues/5) | P0 |
| T05 | [#6: Schrittzerlegung, Simulationszeit und Ereignisgrenzen absichern](https://github.com/CodingFritjof/SimCell/issues/6) | P0 |
| T06 | [#7: Bidirektionale Kopplung, Ressourcen und Mengenbilanzen testen](https://github.com/CodingFritjof/SimCell/issues/7) | P0 |
| T07 | [#8: Zufallsströme und stochastische Reproduzierbarkeit spezifizieren](https://github.com/CodingFritjof/SimCell/issues/8) | P1 |
| T08 | [#9: Checkpoints vollständig sichern und exakt fortsetzen](https://github.com/CodingFritjof/SimCell/issues/9) | P1 |
| T09 | [#10: Reihenfolge, Parallelität und Topologieänderungen deterministisch halten](https://github.com/CodingFritjof/SimCell/issues/10) | P1 |
| T10 | [#11: Numerische Genauigkeit, Einheiten und Diffusion prüfen](https://github.com/CodingFritjof/SimCell/issues/11) | P1 |
| T11 | [#12: RabbitMQ-Replays und Beobachter ohne Ergebnisänderung testen](https://github.com/CodingFritjof/SimCell/issues/12) | P1 |
| T12 | [#13: Plattformprofile, Laufmanifest und kontrollierte Baselineänderungen sichern](https://github.com/CodingFritjof/SimCell/issues/13) | P0 |

## 2. Hauptimplementierung

| Kennung | Ticket | Testanforderungen | Technische Vorgänger |
| --- | --- | --- | --- |
| I01 | [#14: Modellformat, Validierung und vorbereitete Ausführungsdaten](https://github.com/CodingFritjof/SimCell/issues/14) | [#3](https://github.com/CodingFritjof/SimCell/issues/3), [#4](https://github.com/CodingFritjof/SimCell/issues/4), [#10](https://github.com/CodingFritjof/SimCell/issues/10), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | Testgrundlage und Referenzfälle |
| I02 | [#15: Eigenständige Runtime mit Simulationszeit und Scheduler](https://github.com/CodingFritjof/SimCell/issues/15) | [#4](https://github.com/CodingFritjof/SimCell/issues/4), [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#10](https://github.com/CodingFritjof/SimCell/issues/10), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | [#14](https://github.com/CodingFritjof/SimCell/issues/14) |
| I03 | [#16: Diskreten Petri-Netz-Kernel mit Abhängigkeitslisten implementieren](https://github.com/CodingFritjof/SimCell/issues/16) | [#3](https://github.com/CodingFritjof/SimCell/issues/3), [#5](https://github.com/CodingFritjof/SimCell/issues/5), [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#7](https://github.com/CodingFritjof/SimCell/issues/7) | [#14](https://github.com/CodingFritjof/SimCell/issues/14), [#15](https://github.com/CodingFritjof/SimCell/issues/15) |
| I04 | [#17: Parametrischen L-System-Kernel mit paralleler Ableitungssemantik](https://github.com/CodingFritjof/SimCell/issues/17) | [#3](https://github.com/CodingFritjof/SimCell/issues/3), [#7](https://github.com/CodingFritjof/SimCell/issues/7), [#10](https://github.com/CodingFritjof/SimCell/issues/10) | [#14](https://github.com/CodingFritjof/SimCell/issues/14), [#15](https://github.com/CodingFritjof/SimCell/issues/15) |
| I05 | [#18: Bidirektionale Kopplung am Drei-Kompartimente-Regelkreis](https://github.com/CodingFritjof/SimCell/issues/18) | [#3](https://github.com/CodingFritjof/SimCell/issues/3), [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#7](https://github.com/CodingFritjof/SimCell/issues/7), [#11](https://github.com/CodingFritjof/SimCell/issues/11) | [#16](https://github.com/CodingFritjof/SimCell/issues/16), [#17](https://github.com/CodingFritjof/SimCell/issues/17) |
| I06 | [#19: Räumlichen Transport und Diffusion mit Grenzflächen ergänzen](https://github.com/CodingFritjof/SimCell/issues/19) | [#7](https://github.com/CodingFritjof/SimCell/issues/7), [#8](https://github.com/CodingFritjof/SimCell/issues/8), [#10](https://github.com/CodingFritjof/SimCell/issues/10), [#11](https://github.com/CodingFritjof/SimCell/issues/11) | [#15](https://github.com/CodingFritjof/SimCell/issues/15), [#18](https://github.com/CodingFritjof/SimCell/issues/18) |
| I07 | [#20: Recorder, Laufmanifest und vollständige Checkpoints](https://github.com/CodingFritjof/SimCell/issues/20) | [#4](https://github.com/CodingFritjof/SimCell/issues/4), [#9](https://github.com/CodingFritjof/SimCell/issues/9), [#12](https://github.com/CodingFritjof/SimCell/issues/12), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | [#15](https://github.com/CodingFritjof/SimCell/issues/15), [#18](https://github.com/CodingFritjof/SimCell/issues/18), [#19](https://github.com/CodingFritjof/SimCell/issues/19) |
| I08 | [#21: Externe Engine-Adapter und numerische Solver fair vergleichen](https://github.com/CodingFritjof/SimCell/issues/21) | [#3](https://github.com/CodingFritjof/SimCell/issues/3), [#5](https://github.com/CodingFritjof/SimCell/issues/5), [#7](https://github.com/CodingFritjof/SimCell/issues/7), [#11](https://github.com/CodingFritjof/SimCell/issues/11), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | [#18](https://github.com/CodingFritjof/SimCell/issues/18) |
| I09 | [#22: RabbitMQ-Worker für unabhängige Simulationsläufe](https://github.com/CodingFritjof/SimCell/issues/22) | [#4](https://github.com/CodingFritjof/SimCell/issues/4), [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#9](https://github.com/CodingFritjof/SimCell/issues/9), [#12](https://github.com/CodingFritjof/SimCell/issues/12), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | [#20](https://github.com/CodingFritjof/SimCell/issues/20) |
| I10 | [#23: Webanzeige als unabhängigen Beobachter anbinden](https://github.com/CodingFritjof/SimCell/issues/23) | [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#12](https://github.com/CodingFritjof/SimCell/issues/12) | [#20](https://github.com/CodingFritjof/SimCell/issues/20), [#22](https://github.com/CodingFritjof/SimCell/issues/22) |
| I11 | [#24: Leistungsprofil, Parallelisierung und Entscheidung über den endgültigen Kern](https://github.com/CodingFritjof/SimCell/issues/24) | [#5](https://github.com/CodingFritjof/SimCell/issues/5), [#6](https://github.com/CodingFritjof/SimCell/issues/6), [#10](https://github.com/CodingFritjof/SimCell/issues/10), [#11](https://github.com/CodingFritjof/SimCell/issues/11), [#13](https://github.com/CodingFritjof/SimCell/issues/13) | [#18](https://github.com/CodingFritjof/SimCell/issues/18), [#19](https://github.com/CodingFritjof/SimCell/issues/19), [#21](https://github.com/CodingFritjof/SimCell/issues/21) |

## 3. Erste überprüfbare Lieferung

Ein separater PR baut das Testprojekt für den vorhandenen C#-Prototyp auf. Die erste Lieferung prüft vollständige Golden States, Handfälle, wiederholte Läufe, Zustandsisolation, FullScan/Indexed-Vergleiche, Basic-Schrittzerlegung und die alte-Zustand-Regel. Eine unabhängige C++-Referenz und eine CI-Matrix ergänzen die Prüfung.

RNG, echte Hybridnumerik, Schedulergrenzen, allgemeine Stoffbilanzen, Checkpointdateien, parallele Topologieänderungen und RabbitMQ-Integration bleiben offene Anforderungen. Der spätere Test-README ordnet jede vorhandene Prüfung den Testtickets zu und benennt die Lücken.

## 4. Vorgehen bei jedem Ausbau

1. Relevante Testfälle und deren erwartete Ergebnisse aus dem Testticket konkretisieren.
2. Referenz- beziehungsweise Handfall vor einer Optimierung festhalten.
3. Implementierung und Tests in kleinen, nachvollziehbaren Commits sichern.
4. Pull Request gegen main mit Ticketbezug und tatsächlicher Validierung erstellen.
5. Erst nach Abnahme den entsprechenden Umfang als erledigt markieren.

Die Grundform legt die endgültige Sprache und Engine nicht fest. Der eigenständige Kern, RabbitMQ außerhalb der lokalen Rechenschleife und die reine Webanzeige bleiben die Architekturleitlinien.
