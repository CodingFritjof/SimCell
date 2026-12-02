# Umsetzungsfolge

Stand: 02.12.2026. Der ursprüngliche Meilensteinplan folgt unten. Geliefert sind
der eigenständige C++-Kern, Referenzmodelle, Checkpoints, Live-Steuerung/Zurückspulen
und die 2D-Anzeige. [PR #45](https://github.com/CodingFritjof/SimCell/pull/45)
ergänzt gemeinsame Pools, räumliche Felder, Membranen und das sekretorische
Funktionsmodell. [Aktueller Vertrag](CONCENTRATION_KERNEL.md) und
[Ticketnachweise](CONCENTRATION_BACKLOG.md).

Externe Adaptervergleiche (#21), RabbitMQ-Worker (#22), freie 3D-Geometrie und
größere Streaming-Ergebnisse bleiben weitere Arbeit. Die früher als spätere
Erweiterungen genannten Checkpoints und die steuernde Oberfläche sind bereits da.

## Meilenstein 1: Semantik und Referenzmodell

Drei Kompartimente A, B und C: A sendet ein Signal an B; B beeinflusst C; C wirkt auf A zurück. Produktion, Abbau, Transport und Verzögerungen werden explizit angegeben. Ein zweites Szenario ersetzt gerichteten Transport durch Diffusion.

Ergebnis: Kleine versionierte Modellbeschreibung, erwartete Zustände für einfache Fälle und messbare Zielgrößen wie Antwortzeit und Produktmenge. Der vorhandene Orientierungsbenchmark wird nicht als dieses biologische Modell ausgegeben.

## Meilenstein 2: Eigenständiger Kern

Eine native CLI führt das Referenzmodell ohne Anzeige und Broker aus. Petri-Netz- und parametrischer L-System-Kern teilen Scheduler, IDs und Mengenübertragung. Ein Recorder schreibt die festgelegten Messwerte.

Abnahme: Rückwirkung in beiden Richtungen, Mengenbilanz und Zeitschritttests bestehen. Lauf und Ergebnis sind aus Modell und Laufmanifest reproduzierbar. Keine Prozessstarts oder Dateiaustausche innerhalb der Kopplungsschleife.

## Meilenstein 3: Externe Kandidaten vergleichen

lpfg auf Headless-Ausführung und Zustandszugriff prüfen. Für die festgelegte Petri-Netz-Klasse einen passenden externen Kandidaten auswählen. Falls der Umfang kontinuierlich wird, CVODE oder libRoadRunner einbeziehen. Dieselben Fälle mit eigener Engine und Kandidaten ausführen.

Abnahme: Vergleichbare Semantik oder klar dokumentierte Ausschlüsse; Adapteraufwand und Gesamtzeit getrennt messen. Erst dann die dauerhafte Komponentenwahl bestätigen.

## Meilenstein 4: RabbitMQ-Worker

Aufträge verteilen, Laufbesitz, Wiederholung und Ergebnisreferenzen implementieren. Worker halten die Engine geladen. Unabhängige Parameterläufe und Replikate auf mehrere Prozesse beziehungsweise Rechner verteilen.

Abnahme: Unterbrechung und erneute Zustellung erzeugen kein doppelt verbindliches Ergebnis. Lange Jobs und Acknowledgement-Timeouts sind berücksichtigt. Messungen zeigen den Durchsatz gegenüber lokaler Ausführung.

## Meilenstein 5: Webanzeige

3D-Zellansicht und Messkurven aus Zustandsbildern. Kernparameter kommen zunächst aus CLI/Modell. Eine spätere steuernde Oberfläche ist eine gesonderte Produktentscheidung.

Abnahme: Viewer kann sich verbinden, trennen und langsam werden, ohne das numerische Ergebnis zu verändern. Sein Leistungsaufwand ist separat messbar.

## Späterer Ausbau

Kontextabhängige L-Systeme, kontinuierlich-stochastische Hybridmodelle, komplexere Geometrie, Checkpoints, GPU-Kernel und räumliche Partitionierung werden jeweils als eigene Erweiterung geprüft. Für jeden Ausbau werden Nutzen, Semantik und Leistung vorab definiert.

Offene fachliche Entscheidungen: gewünschte biologische Modellklasse, typische Anzahl von Kompartimenten und Molekülen, Genauigkeitsanforderung und vorhandene Zielhardware. Sie blockieren die initiale Dokumentation und den kleinen Referenzkern nicht, bestimmen aber spätere Leistungsziele.
