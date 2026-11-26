# ADR-0001: Eigenständiger Kern und Verteilungsgrenzen

Datum: 26.11.2026

Status: Nutzeranforderungen dokumentiert; technische Umsetzung vorgeschlagen, endgültige Engine-Wahl nach Vergleich offen.

## Kontext

SimCell soll Petri-Netze und Lindenmayer-Systeme mit räumlicher Rückkopplung koppeln. Der Nutzer priorisiert Simulationsgeschwindigkeit, eine reine Webanzeige und RabbitMQ für verteilte Kommunikation.

## Vorschlag

1. Die Simulation läuft eigenständig und dauerhaft. Ein Browser ist keine Voraussetzung.
2. Eng gekoppelte Teile eines Laufs teilen Zustand und Simulationszeit innerhalb eines Workers.
3. RabbitMQ verbindet unabhängige Worker und externe Empfänger. Zunächst werden ganze Läufe verteilt.
4. Ein schmaler eigener C++20-Kern ist der erste Kandidat. lpfg und passende externe Reaktionsengines werden über dieselbe Vergleichsschnittstelle geprüft.
5. Kontinuierliche numerische Integration nutzt bewährte externe Solver.
6. Architekturannahmen, Quellbefunde und eigene Messwerte werden getrennt dokumentiert.

## Gründe

Direkte Datenübergabe begrenzt Konvertierungs- und Koordinationskosten. Gemeinsame Semantik ermöglicht überprüfbare Wechselwirkung. Vorhandene Bibliotheken können Entwicklungsarbeit sparen, müssen aber auf Eingriffe während des Laufs und vollständige Kopplung geprüft werden.

## Folgen

Ein eigener kleiner Kern braucht eigene Semantiktests. Die Wiederverwendung von VLab/L-Py hängt zusätzlich von Einbettbarkeit und konkreten Lizenzangaben ab. Partitionierung einer einzelnen Zelle benötigt ein eigenes Synchronisationsverfahren. Die Anzeige muss zeitlich und betrieblich unabhängig bleiben.

## Erneute Prüfung

Die Entscheidung wird nach dem vollständigen Drei-Kompartimente-Benchmark überprüft. Ein externer Kandidat wird bevorzugt, wenn er die Regeln erfüllt und insgesamt einen überzeugenden Vorteil bietet. Falls ein C#-Kern vergleichbar schnell und deutlich einfacher zu pflegen ist, wird er als Alternative berücksichtigt. Ein Wechsel wird als neue ADR dokumentiert.
