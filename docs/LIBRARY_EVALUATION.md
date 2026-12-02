# Bibliotheksprüfung: Petri-Netze und L-Systeme

Stand: 26.11.2026 | Zwei Recherche- und Prüfrunden

Implementierungsnachtrag 02.12.2026: Der [v2-Kern](CONCENTRATION_KERNEL.md) benutzt
für die festgelegte kleine PN-/L-/Feldsemantik eine eigene konservative C++-Implementierung.
[Analytische Prüfungen und lokale Messwerte](PERFORMANCE.md) begründen deren
prüfbaren Umfang, keine Überlegenheit gegenüber externen Engines. BioFVM und
Smoldyn bleiben [recherchierte Adapterkandidaten](SPATIAL_CONCENTRATIONS.md);
ein gleichwertiger externer Laufzeitvergleich gehört weiterhin zu #21.

## 1. Entscheidungsvorschlag

Für SimCell empfiehlt sich ein schmaler eigener Ausführungskern für die benötigten Petri-Netz- und L-System-Regeln, mit gemeinsamem Scheduler und Zustand. Numerische Solver werden eingebunden. Vor einer größeren Eigenentwicklung wird lpfg als vorhandener nativer L-System-Kandidat gegen diesen Ansatz geprüft.

Eigenentwicklung bedeutet hier: definierter kleiner Funktionsumfang, vorbereitete Modelle, klare Mengenübertragung und testbare Wechselwirkung. Ein allgemeines Petri-Netz-Werkzeug, ein vollständiger L+C-Compiler und ein eigener ODE-Solver gehören nicht zum ersten Projektumfang.

Ein belastbarer „schnellster Anbieter“ lässt sich aus den gefundenen Quellen nicht bestimmen. Unterschiedliche Netzsemantiken, Modellgrößen und Schnittstellen machen veröffentlichte Einzelmessungen nicht unmittelbar vergleichbar. Externe Engines wurden in dieser Sitzung nicht installiert oder gegeneinander gemessen.

## 2. Petri-Netz-Kandidaten

| Kandidat | Quellenbefund | Eignung für SimCell |
| --- | --- | --- |
| Eigener spezialisierter C++-Kernel | Entwurf mit vorbereiteten Abhängigkeiten und geteilter Kopplung | Bevorzugter erster Ausführungskandidat; Korrektheits- und Pflegeaufwand liegt im Projekt |
| PNlib | Modelica; diskrete, stochastische und kontinuierliche Elemente; BSD-3-Clause | Gute semantische Referenz und möglicher kompilierter Adapter; Einbettung und dynamische Topologie extra prüfen [Q05] |
| COSMOS | Stochastische Petri-Netze; erzeugt und kompiliert C++-Simulationscode; GPLv3 | Interessant für Codegenerierung und unabhängige Vergleichsläufe; kein belegter direkt passender biochemischer Hybrid-Kernel [Q06] |
| GreatSPN | GSPN und farbige Erweiterungen; GPLv2 | Referenz für unterstützte stochastische Netzklassen; laufende räumliche Kopplung braucht einen Adapter [Q07] |
| SNAKES / Neco | Flexible Python-Netzbibliothek; Neco kompiliert Netze in nativen Code | Geeignet für Modellprototypen und unterstützte Analysefälle; generische SNAKES-Ausführung priorisiert laut Projekt Generalität [Q04] |
| Snoopy / Spike | Offizielle Plattform beschreibt quantitative Netze und Simulation | Vergleichskandidat; freie Nutzung, Quelloffenheit, Lizenz und einbettbare API getrennt klären [Q13] |
| libRoadRunner | Native SBML-Engine mit C-/C++-/Python-Zugriff | Optional für biochemische Kinetik; eigene Petri-Netz-Semantik muss darauf abgebildet werden [Q08] |

PNlib ist besonders interessant, wenn umfassende hybride Semantik wichtiger wird als vollständig eigene Ausführungsdaten. Eine mögliche Kompilierung beziehungsweise FMI-Anbindung ist ein zu prüfender Integrationsweg, keine bereits nachgewiesene schnelle Lösung. Externe Solver werden dauerhaft geladen; dateibasierte Aufrufe pro Kompartiment und Schritt werden vermieden.

## 3. L-System-Kandidaten

| Kandidat | Quellenbefund | Eignung für SimCell |
| --- | --- | --- |
| lpfg / VLab | C++-/L+C-Umfeld; öffentliche Quellen; VLab-Repository GPLv3 | Wichtigster vorhandener nativer Prüfkandidat; Ableitung und Speicherzustand zugänglich machen [Q02] |
| OpenAlea L-Py | C++-Implementierung mit Python-Anbindung und Modellierungsumgebung | Gut für Modellentwicklung und Referenzmodelle; tatsächlicher Aufwand der Regeln muss gemessen werden [Q03] |
| Eigener parametrischer Kern | Beschränkte Regelklasse mit typisierten Modulen und Puffern | Bevorzugter kleiner Kern, falls lpfg-Einbettung zu aufwendig ist oder die gemeinsame Datenhaltung deutlich besser abschneidet |

Eine reine Turtle-Grafikbibliothek reicht nicht: SimCell braucht Zugriff auf Modulparameter, stabile IDs, Regeln und Ergebnisse jeder relevanten Ableitung. Externe L-Systeme sind grundsätzlich mit einem eigenen Petri-Kern kombinierbar, sofern beide über einen Adapter denselben zeitlichen Kopplungsvertrag erfüllen. Es muss nicht dieselbe Bibliothek beide Formalismen implementieren.

## 4. Zweite Prüfrunde: Quellstruktur und Integrationsgrenzen

Die erste Runde suchte vorhandene Werkzeuge und Leistungsansätze. Die zweite Runde prüfte offizielle Repositories, konkrete Quelldateien, Lizenzangaben und den Bezug zur laufenden Kopplung. Ergebnis:

**lpfg:** `LEngine` stellt Ableitungsmethoden bereit; die untersuchte Projektdatei baut jedoch eine Anwendung mit Qt/OpenGL. Daraus folgt ein konkreter Integrationsversuch: Ableitung ohne Darstellung ausführen und benötigte Datenzugriffe isolieren. Ein direkt nutzbarer kleiner Headless-SDK wurde damit noch nicht nachgewiesen. Ein vollständiger Fork der Umgebung wäre ein größerer Aufwand.

**L-Py:** `src/cpp/lsystem.cpp` bestätigt einen nativen Anteil, Python-Integration und bedingte Parallelisierungsabschnitte. Eine pauschale Einstufung als langsamer Python-Interpreter wäre falsch. Zugleich unterscheiden sich Lizenzangaben: README nennt CeCILL, der geprüfte C++-Dateikopf GPL-2.0-or-later; die geprüfte LICENSE.txt ist leer. Vor Codeübernahme muss die konkrete Komponentenzuordnung geklärt werden. Dieser Befund ist keine abschließende rechtliche Bewertung.

**PNlib/COSMOS:** Beide bringen passende Teilaspekte mit, aber weder eine Modelica-Bibliothek noch ein Codegenerator ist automatisch ein zustandslos austauschbarer Solver für jede Petri-Netz-Klasse. Fähigkeiten, Zustandszugriff und Eingriff während eines Laufs sind Teil der Adapterprüfung.

**Snoopy/Spike:** Die offizielle Plattform nennt Nutzungsbedingungen für nichtkommerzielle Verwendung. Daraus lässt sich keine uneingeschränkte Open-Source-Lizenz für jeden Bestandteil ableiten. Bis zur Klärung sind sie Referenzwerkzeuge und keine eingeplante eingebettete Abhängigkeit.

Revisionen und konkret geprüfte Dateien stehen in SOURCES.md. Untersucht wurden Dokumentation und ausgewählte Quellstellen, kein vollständiges Code-Audit.

## 5. Was die Integrationsprüfung messen muss

- Modell einmal laden; fortgesetzte Ableitung und Zustandsänderung ohne Prozessneustart.
- Viele kleine Netzinstanzen und eine wachsende L-Modulmenge unter realer Rückkopplung.
- Ein- und Ausgabe als gebündelte Zahlenfelder; Aufwand des Adapters separat ausweisen.
- Kleine, mittlere und große Modelle; unveränderte sowie häufig wechselnde Topologie.
- Dieselbe Semantik, Präzision, Ausgabe und statistische Zielgenauigkeit.

Die endgültige Wahl erfolgt anhand der vollständigen Laufzeit einschließlich Kopplung. Eine Engine mit schneller Einzelableitung kann durch Konvertierung oder viele Grenzaufrufe insgesamt langsamer sein.

## 6. Konkrete Empfehlung

Zuerst ein eigenes kleines Referenzmodell und die gemeinsame Laufzeit definieren. Danach lpfg und einen ausgewählten externen Reaktionskandidaten über dieselbe Versuchsschnittstelle anbinden. Bestehende Komponenten werden übernommen, wenn sie die Semantik erfüllen und den Gesamtaufwand rechtfertigen. Für kontinuierliche/stark unterschiedlich schnelle Reaktionen wird ein bewährter numerischer Solver wie CVODE eingebunden. [Q09]

Arbeitsentscheidung: eigener Kopplungs- und Ausführungskern, externe Numerik, lpfg als vorrangiger Wiederverwendungskandidat. Die schnellste vollständige Kombination bleibt bis zum passenden Vergleich offen.
