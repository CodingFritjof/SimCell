# RabbitMQ und verteilte Ausführung

Stand: 26.11.2026 | Kommunikationsentwurf

## 1. Rolle

RabbitMQ soll Simulationsaufträge verteilen, Worker entkoppeln und mehreren Abonnenten Status- und Ergebnisnachrichten zustellen. Diese Aufgaben werden von der Kommunikation zwischen Petri-Netz, L-System und Transport innerhalb eines Workers getrennt.

Für die zeitkritische lokale Kopplung vermeiden direkte Aufrufe Serialisierung und Brokerkommunikation. Dies ist eine Architekturbegründung; ein RabbitMQ-Latenzbenchmark wurde hier nicht durchgeführt. Hoher Nachrichtendurchsatz und geringe Verzögerung einer seriellen Rückkopplung sind verschiedene Messgrößen.

## 2. Topologie

```mermaid
flowchart TD
    Submit["CLI oder Experimentmanager"] --> Jobs["RabbitMQ: Aufträge"]
    Jobs --> Pool["Worker-Pool"]
    Pool --> Native["Lokaler gekoppelter Kern"]
    Native --> Events["RabbitMQ: Status und Ergebnisse"]
    Events --> Recorder["Ergebnisschreiber"]
    Events --> Gateway["Anzeige-Gateway"]
    Gateway --> Browser["Webanzeige"]
```

| Datenart | Empfohlene Zustellung | Verarbeitung |
| --- | --- | --- |
| Neuer Lauf | Dauerhafte Jobqueue; Worker konkurrieren um Aufträge | Ein Worker ist Besitzer eines Laufversuchs |
| Steuerbefehl | An den Besitzer des Laufs geroutet | An definierter Simulationsgrenze übernehmen |
| Fertiges Ergebnis | Dauerhafte Ereignisqueue pro zuverlässigem Empfänger | Referenz auf dauerhaft gespeichertes Ergebnis |
| Live-Zustandsbild | Eigene begrenzte Queue je Anzeige-Abonnent | Veraltete Bilder verwerfen, neuestes Bild anzeigen |
| Molekültransfer im lokalen Kern | Gemeinsamer Speicher | Bestandteil der Simulationssemantik |

Für Broadcast erhält jeder Abonnent eine eigene gebundene Queue; mehrere Consumer derselben Queue teilen die Arbeit untereinander. Ein Exchange allein speichert keine Nachrichten für später fehlende Queues. [Q14]

Vorgeschlagene Namen sind `simcell.jobs`, `simcell.control` und `simcell.events`. Routing-Keys enthalten etwa Worker-ID oder Lauf-ID. Dies sind Entwurfsnamen, keine bereits eingerichteten Ressourcen.

## 3. Zuverlässigkeit und Reihenfolge

Für wichtige Aufträge kommen dauerhafte Queues, persistente Nachrichten, Publisher Confirms und manuelle Consumer-Bestätigungen in Betracht. Bestätigungen des Brokers ersetzen keine abgeschlossene Simulation. Wiederholte Zustellung wird durch IDs und idempotente Verarbeitung berücksichtigt. [Q15]

Jede Nachricht erhält mindestens Schema-Version, Message-ID, Run-ID, Attempt-ID und Typ. Simulationsbezogene Ereignisse enthalten zusätzlich Simulationszeit, Schritt/Sequenz und Besitzer-Epoche. Der Empfänger erkennt doppelte Nachrichten und verwirft Ausgaben veralteter Versuche. Ein Claim/Fencing-Mechanismus verhindert, dass nach Wiederverbindung zwei Besitzer gleichzeitig ein Ergebnis verbindlich schreiben.

Mehrere Kanäle, konkurrierende Consumer und erneute Zustellung können die beobachtete Reihenfolge beeinflussen. Die Reihenfolge kausaler Simulationsereignisse wird daher explizit vom Laufbesitzer festgelegt. [Q16]

Quorum Queues sind ein Kandidat für replizierte wichtige Aufträge. Replikation und Bestätigung bringen zusätzliche Koordination mit sich; ihre Geschwindigkeit muss mit der vorgesehenen Konfiguration gemessen werden. Eine einzelne lokale Brokerinstanz bietet keine Ausfallsicherheit mehrerer Rechner. [Q17]

## 4. Lange Läufe und Checkpoints

Ein Job kann länger laufen als ein konfiguriertes Consumer-Acknowledgement-Timeout. Zwei Betriebsarten sind möglich: Entweder bleibt der Auftrag bis zur Ergebnis-/Checkpoint-Sicherung unbestätigt und das Timeout wird dazu passend eingerichtet; oder der Worker bestätigt nach dauerhaftem Claim und ein separater Lease-/Recovery-Mechanismus stellt die Wiederaufnahme sicher. Die zweite Variante erfordert zusätzliche dauerhafte Zustandsverwaltung. [Q18]

Für den ersten Worker ist die erste Variante einfacher, solange Laufdauer und Brokerkonfiguration begrenzt und geprüft sind. Ein Heartbeat allein verlängert nicht automatisch jedes Zustell-Timeout. Bei Wiederholung kann der Lauf von einem vollständigen Checkpoint fortgesetzt oder von vorn begonnen werden.

## 5. Grenzen für laufende Rückkopplung

Netzwerkankunft und Simulationszeit werden unterschieden. Ein zeitgestempelter Befehl wird an einer zulässigen Grenze angewendet; verspätete Befehle erhalten eine definierte Ablehnung oder eine protokollierte spätere Wirksamkeit. Die Engine wartet nicht auf den Browser.

Eine über mehrere Rechner partitionierte Zelle braucht ein zusätzliches Verfahren, etwa konservative Zeitfenster mit Barrieren und gegebenenfalls Lookahead. Nachrichten müssen Grenzübertritte kausal korrekt abbilden. Ein Broker schafft diese Semantik nicht von selbst. Partitionierung wird erst verfolgt, wenn Rechenzeit pro Fenster den gemessenen Kommunikations- und Warteaufwand deutlich übersteigt.

Für grobe Abschätzungen gilt pro synchronisiertem Fenster: `Gesamtzeit ≈ langsamste lokale Rechenzeit + Austausch + Synchronisationswartezeit`. Die Bestandteile werden auf dem Zielsystem gemessen; es wird kein allgemeiner Millisekundenwert vorausgesetzt.

## 6. Anzeigen und Überlast

Livebilder erhalten ein begrenztes Budget und eine begrenzte Warteschlange. Eine langsame Anzeige darf Bilder verlieren. Wissenschaftliche Ergebnisdaten und erforderliche Checkpoints werden über einen getrennten zuverlässigen Pfad gesichert. Bei überlasteter Ergebnisablage wird der Lauf kontrolliert gedrosselt oder angehalten, statt Ergebnisverlust stillschweigend zu akzeptieren.

Große Datenblöcke liegen vorzugsweise als Ergebnisdateien vor; Broker-Nachrichten transportieren Referenzen, Prüfsummen und Metadaten. Das konkrete Dateiformat wird mit dem Recorder-Prototyp gewählt.
