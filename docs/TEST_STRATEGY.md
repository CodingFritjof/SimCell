# Teststrategie und Reproduzierbarkeitsvertrag

## Nativer Kern v1

Stand 30.11.2026: Die ausführbaren nativen Tests und Observerprüfungen ergänzen die
nachfolgende Basic-Strategie. Verbindliche Zeit-/Zustandssemantik:
[NATIVE_KERNEL.md](NATIVE_KERNEL.md). Konkrete Testfälle, Ticketzuordnung und offene
Anforderungen: [KERNEL_TICKET_COVERAGE.md](KERNEL_TICKET_COVERAGE.md).

Die native vollständige Handreferenz wird unabhängig aus zwei Tokens, einem
gewichteten Übergang und Verzögerung 2 hergeleitet. Referenz- und Indexpfad werden
präfixweise verglichen. Browserausgabe, Abtastrate und Checkpointfortsetzung dürfen
den kausalen Zustand nicht ändern. Stochastische Referenzen ergänzen identische
Wiederholungen durch analytische Verteilungsprüfungen.


Stand: 30.11.2026. Epic: [#1](https://github.com/CodingFritjof/SimCell/issues/1).

Die Testanforderungen wurden vor der Hauptimplementierung als eigene Tickets angelegt. Grundlage sind ARCHITECTURE.md, COUPLING.md und ROADMAP.md. Der vorhandene C#-Prototyp ist zunächst das prüfbare Vergleichsmodell, kein fertiger biologischer Simulator.

## Was „gleiches Ergebnis“ bedeutet

| Profil | Vergleich | Voraussetzungen |
| --- | --- | --- |
| Basic-Ganzzahlmodell | Jede Position, Modulart und jeder Modulparameter stimmen exakt überein | Dieselben Anfangsparameter und dieselbe Version der Regeln; definierter unsigned-Überlauf |
| Deterministischer numerischer Solver | Exaktheit nur innerhalb eines ausdrücklich freigegebenen Profils; sonst begründete absolute/relative Grenzen | Modell, Solver, Präzision, Toleranzen, Integrations- und Reduktionsreihenfolge dokumentiert |
| Stochastischer Lauf | Derselbe Strom reproduziert den Pfad innerhalb seines Profils | RNG-Algorithmus und Version, Seed/Schlüssel, Stream und Zähler festgelegt |
| Verschiedene stochastische Solver | Vorab festgelegte statistische Zielgrößen und Fehlergrenzen | Einzelpfade müssen nicht identisch sein; Tests benötigen ausreichend Stichproben |

Laufzeit, Wanduhren, Ausgabepfade und CI-Zeitstempel sind keine fachlichen Vergleichsfelder. Ein gleicher Seed allein ist keine Zusage über beliebige Runtime-/Solverversionen. Numerische Toleranzen werden vor einer Messung begründet und bei Abweichungen nicht automatisch erweitert.

## Prüfungen vor der Hauptimplementierung

| Ticket | Prüfbereich | Erste Grundform / späterer Ausbau |
| --- | --- | --- |
| [T01 / #2](https://github.com/CodingFritjof/SimCell/issues/2) | Testprojekt und CI | Echte .NET-Tests, Debug/Release, Linux/Windows |
| [T02 / #3](https://github.com/CodingFritjof/SimCell/issues/3) | Handfälle und Golden States | Vollständige kleine Zustände, dokumentierte Herkunft |
| [T03 / #4](https://github.com/CodingFritjof/SimCell/issues/4) | Wiederholung und Isolation | Wiederholte Läufe und frische, getrennte Zustände |
| [T04 / #5](https://github.com/CodingFritjof/SimCell/issues/5) | Implementierungsvergleich | FullScan/Indexed pro Grenze; unabhängige C++-Referenz |
| [T05 / #6](https://github.com/CodingFritjof/SimCell/issues/6) | Zeit und Schrittzerlegung | Basic-Blöcke zuerst; Schedulergrenzen später |
| [T06 / #7](https://github.com/CodingFritjof/SimCell/issues/7) | Kopplung und Bilanz | Alte-Zustand-Regel zuerst; Stofftransport/Konflikte später |
| [T07 / #8](https://github.com/CodingFritjof/SimCell/issues/8) | Zufallsströme | Erst mit echtem RNG und stochastischem Modell ausführbar |
| [T08 / #9](https://github.com/CodingFritjof/SimCell/issues/9) | Checkpoints | Vollständige Zeit-, Ereignis-, Transport- und RNG-Zustände |
| [T09 / #10](https://github.com/CodingFritjof/SimCell/issues/10) | Parallelität und Topologie | Stabile IDs, Konfliktregeln und deterministische Zusammenführung |
| [T10 / #11](https://github.com/CodingFritjof/SimCell/issues/11) | Numerik und Diffusion | Analytische Fälle, Konvergenz, Einheiten und gültige Mengen |
| [T11 / #12](https://github.com/CodingFritjof/SimCell/issues/12) | Nachrichten und Beobachter | Replays, Dubletten, Besitzer-Epochen und langsame Viewer |
| [T12 / #13](https://github.com/CodingFritjof/SimCell/issues/13) | Profile und Baselinepflege | Freigabematrix und Änderungsregeln zuerst; vollständiges Laufmanifest später |

Offene Fähigkeiten erhalten keine leeren, übersprungenen oder bedingungslos grünen Tests. Die Grundform weist ausdrücklich aus, welche Teilanforderungen umgesetzt sind. Tickets bleiben bis zur tatsächlichen Abnahme offen; ein PR-Verweis ist kein erledigter Hauptkern.

## Unabhängige Erwartungen

Ein Test, der nur zwei optimierte Funktionen vergleicht, kann einen gemeinsamen Fehler übersehen. Deshalb werden Handfälle und fest gespeicherte vollständige Zustände ergänzt. Kleine Referenzzustände stammen zusätzlich aus der bestehenden C++-Implementierung mit festgehaltener Quellrevision. Die drei bekannten großen Prüfsummen bleiben ein ergänzender Regressionstest.

Ein handgerechneter Fall ist ein einzelnes Netz mit zwei Stellen. Zustand ist `(Position, Modulart, Alter)`. Das Anfangstoken steht auf Stelle 1:

| Schritte | Erwarteter Zustand |
| --- | --- |
| 0 | (1, 0, 0) |
| 1 | (1, 0, 2) |
| 2 | (0, 0, 4) |
| 3 | (0, 1, 5) |
| 4 | (1, 0, 6) |
| 5 | (0, 0, 8) |

Der Übergang feuert genau dann, wenn `(Alter + Modulart) % 4 != 0`. Das neue Modul liest die alte Tokenposition. Bei alter Position 0 wechselt seine Art; sein Alter wächst um `1 + (alte Position & 1)`. Dadurch erkennen die Handfälle auch ein versehentlich vorgezogenes Update der Rückkopplung.

## Baselines pflegen

Fixtures sind schreibgeschützte Eingaben der Tests. Ein Testlauf schreibt niemals neue Erwartungen. Jede beabsichtigte Änderung benötigt eine normale PR-Änderung mit Modell-/Regeländerung, Herkunft und neuem Hand- oder Referenznachweis. Paketauflösung wird über Lockfiles dokumentiert; SDK, Runtime und Betriebssystem stehen im Prüflauf. Der erste Plattformvertrag betrifft das Ganzzahlmodell, keine ungeprüfte Bitidentität künftiger Gleitkomma-Solver.

Bei einem Fehler werden Fall, Schritt und Zustandsfeld verglichen. Prüfsummen sind eine schnelle Zusatzprüfung, kein Ersatz für diesen Vergleich. Ein gezielt verfälschter Parameter muss mindestens einen unabhängigen Referenztest scheitern lassen.
