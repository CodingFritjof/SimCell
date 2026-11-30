# ADR-0002: Reproduzierbarkeit zuerst spezifizieren und prüfen

Datum: 30.11.2026. Status: Vorschlag zur Review. Epic: #1.

## Kontext

Die Architektur sieht gekoppelte Petri-Netze, L-Systeme, Transport und spätere verteilte Ausführung vor. Gleichheit kann je nach Modell ein exakter Zustand, ein tolerierter numerischer Fehler oder eine statistische Zielgröße sein. Ein großer Teil dieser Fähigkeiten existiert noch nicht.

## Entscheidungsvorschlag

- Testanforderungen werden als eigene Tickets vor den zugeordneten Implementierungen geführt.
- Der Ganzzahl-Prototyp erhält vollständige, feste Referenzzustände zusätzlich zu seinen bisherigen Prüfsummen.
- Eine testbare Modell-Schnittstelle trennt die Berechnung vom Konsolen-Benchmark; echte Tests rufen Produktionscode auf.
- Keine automatische Erneuerung von Goldens; Änderungen an Erwartungen bleiben überprüfbare PR-Änderungen mit Herkunft.
- Debug/Release sowie freigegebene Betriebssysteme werden gegen dieselben Basic-Erwartungen geprüft.
- Künftige RNG-, Solver-, Checkpoint-, Parallelitäts- und Zustellverträge werden ausdrücklich umgesetzt und erhalten keine grünen Platzhalter.
- Laufzeitmessungen bleiben außerhalb der fachlichen Gleichheitsprüfung.

## Folgen

Die erste Testgrundform sichert die bestehende Baseline und bildet noch keinen vollständigen biologischen Simulator ab. Jeder weitere Implementierungsschritt muss seine offenen Testanforderungen erfüllen. Profilgrenzen und die Bedeutung von exakter beziehungsweise tolerierter Gleichheit werden in TEST_STRATEGY.md dokumentiert.
