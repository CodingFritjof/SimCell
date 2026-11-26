# Quellen und Prüfstand

Abruf- und Prüfdatum: 26.11.2026. Externe Eigenschaften wurden anhand von Primärquellen geprüft. Empfehlungen zur SimCell-Architektur sind eigene Schlussfolgerungen. Es liegt kein vollständiger externer Leistungsvergleich vor.

## Fachliche Ausgangsunterlagen

- **Q01:** Fritjof Heyde, „Modelling spatial and regulatory aspects of intracellular processes - a hybrid approach“, bereitgestellte Scans CellIl1.pdf und CellIl2.pdf. Gedruckte Seiten 4-21, 24-25, 27-34 einschließlich Deckblatt und Verzeichnissen; Seiten 22, 23 und 26 fehlen. Die Original-PDFs werden nicht automatisch in das Repository übernommen.

## Engines und Laufzeitkomponenten

- **Q02:** [VLab-Repository](https://github.com/AlgorithmicBotany/vlab), [offizielle Softwareseite](https://algorithmicbotany.org/virtual_laboratory/), [L+C-Beschreibung](https://algorithmicbotany.org/papers/l%2Bc.tcs2003.html). Geprüft: README, LICENSE, lpfg/lengine.h und lpfg/lpfg.pro. Revision: `a6a65f59186fc8a5374a09312c28d3747c332ed9`.
- **Q03:** [OpenAlea L-Py](https://github.com/openalea/lpy). Geprüft: README.rst, LICENSE.txt und src/cpp/lsystem.cpp. Revision: `7246140fdd949df3ecd11392219100a191def36c`. README nennt CeCILL; geprüfter C++-Dateikopf GPL-2.0-or-later; LICENSE.txt leer. Komponentenlizenz vor Übernahme klären.
- **Q04:** [SNAKES](https://snakes.ibisc.univ-evry.fr/), [offizieller Hinweis zu Neco und Ausführungseffizienz](https://snakes.ibisc.univ-evry.fr/articles/fast-analysis.html).
- **Q05:** [PNlib](https://github.com/AMIT-HSBI/PNlib), README und LICENSE. Revision: `8ed0c217a3ff2db4655d85b4e5446edfa0ecade0`.
- **Q06:** [COSMOS-Architektur](https://cosmos.lacl.fr/desc.html), [Quellen und Lizenz](https://cosmos.lacl.fr/gettingstart.html). Codegenerierung und kompilierte Simulation sind dokumentiert; ein SimCell-Adapter wurde nicht gebaut.
- **Q07:** [GreatSPN](https://github.com/greatspn/SOURCES), insbesondere README mit Netzklassen und GPLv2-Angabe.
- **Q08:** [libRoadRunner](https://www.libroadrunner.org/), [Quellrepository](https://github.com/sys-bio/roadrunner). SBML-Engine, C-/C++-/Python-Schnittstellen und CVODE-Nutzung.
- **Q09:** [SUNDIALS](https://github.com/LLNL/sundials), [CVODE-Dokumentation](https://sundials.readthedocs.io/en/latest/cvode/Introduction_link.html).
- **Q10:** [Random123](https://github.com/DEShawResearch/random123), counter-basierte Zufallszahlengeneratoren.
- **Q11:** [oneTBB](https://github.com/uxlfoundation/oneTBB), Aufgabenparallelität für C++.
- **Q12:** [Smoldyn-Beschreibung](https://www.smoldyn.org/about1.html), [Quellrepository](https://github.com/ssandrews/Smoldyn).
- **Q13:** [PetriNuts-Softwareübersicht](https://www-dssz.informatik.tu-cottbus.de/DSSZ/Software/software), [Snoopy](https://www-dssz.informatik.tu-cottbus.de/DSSZ/Software/Snoopy). Die Spike-Unterseite war während der vertieften Prüfung nicht zuverlässig erreichbar; Aussagen werden darauf nicht allein gestützt.

## RabbitMQ

- **Q14:** [Publish/Subscribe](https://www.rabbitmq.com/tutorials/tutorial-three-dotnet): Exchange und getrennte Abonnentenqueues.
- **Q15:** [Consumer Acknowledgements und Publisher Confirms](https://www.rabbitmq.com/docs/confirms): Bestätigung und Persistenz sind getrennt von der fachlichen Verarbeitung zu betrachten.
- **Q16:** [Queues](https://www.rabbitmq.com/docs/queues): Reihenfolge, mehrere Kanäle/Consumer und erneute Zustellung.
- **Q17:** [Quorum Queues](https://www.rabbitmq.com/docs/quorum-queues): Replikation, Konsens und Leistungseigenschaften.
- **Q18:** [Consumers](https://www.rabbitmq.com/docs/consumers): Zustell-Timeouts und langlebige Verarbeitung. [Offizieller .NET-Clientleitfaden](https://www.rabbitmq.com/client-libraries/dotnet-api-guide).

## Eigene Messungen

- **E01:** `benchmarks/coupled_microbench.cpp`, Rohdaten und Umgebungsdatei unter `benchmarks/results/`. Vollständiger Zustandsvergleich zweier Darstellungen eines kleinen gekoppelten Modells. Keine externen Engine- oder Broker-Messungen.
- **E02:** `prototypes/csharp-basic/Program.cs` und Vergleichsdaten `benchmarks/results/csharp-basic-2026-11-26.csv`, `cpp-for-csharp-2026-11-26.csv` samt Umgebungsdatei. Erfolgreicher Release-Build, interne Zustandsprüfungen und drei übereinstimmende C++-/C#-Prüfsummen. Eigene einfache Portierung, keine externe Engine.

## Pflege

Bei Umsetzung konkrete Abhängigkeiten auf freigegebene Versionen oder Revisionen festlegen. Rechercheangaben sind keine Zusage über künftige API-Kompatibilität. Neue Messwerte enthalten Quellrevision, Modell und Umgebung; frühere Rohdaten bleiben nachvollziehbar.
