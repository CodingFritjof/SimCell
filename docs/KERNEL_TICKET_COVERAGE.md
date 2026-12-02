# Kern v1: Ticketabdeckung und Abnahme

Stand: 30.11.2026. [PR #27](https://github.com/CodingFritjof/SimCell/pull/27) schlägt
die erste Kernimplementierung gegen `integration/simulation-kernel-v1` vor. Dieser
Integrationsbranch wurde vom aktuellen `main` (`0db65e216a887aab84798e0bd70c35d7020f1c1e`)
erstellt. Die Tickets bleiben bis zur Prüfung offen; Teilumfänge werden nicht pauschal
als vollständige Erledigung des Zielbilds gewertet.

## Live-Ausbau am 01.12.2026

[PR #28](https://github.com/CodingFritjof/SimCell/pull/28) ergänzt #15/#20/#23 um einen
dauerhaften nativen Owner-Thread, lokale Start/Pause/Stop/Reset-Steuerung, echte
Rückspulung mit Checkpoints und Eingabejournal, Mengenänderung und Modell-JSON-Editor.
16 neue native Prozess-/Gatewayfälle und sieben neue Browserfälle prüfen diese
Erweiterung zusätzlich zu den bisherigen Tests. Die nachfolgenden Tabellen beschreiben
den ursprünglichen Umfang von #27; der aktuelle Live-Vertrag steht in [LIVE_CONTROL.md](LIVE_CONTROL.md).

Offen bleiben unter anderem dauerhaftes Sitzungsarchiv, RabbitMQ, entfernte
WebSocket-Abonnements, grafischer Netzeditor und dynamische ganze Netzinstanzen.

## Beispielmodelle und Bearbeitung am 01.12.2026

[PR #29](https://github.com/CodingFritjof/SimCell/pull/29) ergänzt #23/#24 um eine
Beispielauswahl, einen Kompartiment-Dialog und zwei begrenzte gemischte Belastungsmodelle.
Sechs neue native Prozess-/Gatewayfälle vergleichen vollständige Zustände und Bilanzen;
vier zusätzliche Node-Fälle prüfen die Parameterbearbeitung und fünf zusätzliche
Live-Browserfälle die tatsächliche native Übernahme auf Desktop/Mobilgeräten.
Messwerte und Grenzen stehen in [EXPERIMENTS.md](EXPERIMENTS.md). Die Lieferung
erweitert den Bedienumfang und die Messgrundlage, ohne die weiteren Ticketziele
pauschal als abgeschlossen zu bewerten.

## Hauptimplementierung

| Ticket | In diesem PR geliefert | Weiterer Umfang |
| --- | --- | --- |
| [I01 #14](https://github.com/CodingFritjof/SimCell/issues/14) | Versioniertes, streng validiertes JSON-Modell; Einheiten; stabile IDs; kanonische Modellkennung; unveränderliche Kanten-/Regel-/Abhängigkeitstabellen; getrennte Instanzzustände | Abnahme des diskreten v1-Formats; spätere Formaterweiterungen |
| [I02 #15](https://github.com/CodingFritjof/SimCell/issues/15) | Eigenständige Bibliothek/CLI; Create/Advance/Reset; Integer-Uhr; Reaktionswarteschlange; definierte Gleichzeitigkeit; atomare Eingangsbündel an Grenzen | Zeitgestempelte externe Befehlskanäle/C-ABI als späterer Ausbau |
| [I03 #16](https://github.com/CodingFritjof/SimCell/issues/16) | Gewichteter Verbrauch/Produktion, Lesen, Inhibieren, Priorität/ID-Konflikte, Verzögerungen/Cooldowns, vorbereitete Abhängigkeiten/aktiver Satz und Fullscan-Referenz | Kontinuierliche/stochastische Reaktionssolver gehören nicht zu diesem Profil |
| [I04 #17](https://github.com/CodingFritjof/SimCell/issues/17) | Kontextfreie parametrische Regeln, gemeinsame alte Generation, zweiter Ausgabepuffer, Prioritäten, variable Nachfolger, Löschung und stabile IDs an Barrieren | Tatsächlich parallele Ableitung, dynamisches Erzeugen/Entfernen kompletter Netzinstanzen und veränderliche Kompartimentgeometrie |
| [I05 #18](https://github.com/CodingFritjof/SimCell/issues/18) | Ausführbares A → B → C → A-Modell, Mengen-/Reaktions-/Transportpools, bilanzierte Quellen/Senken, beidseitige L-/PN-Freigaben und geprüfte erste Rückwirkung | Kalibrierung und Genauigkeitsstudien für biologische Anwendungen/andere Kopplungsintervalle |
| [I06 #19](https://github.com/CodingFritjof/SimCell/issues/19) | Gerichtete Wege/Geschwindigkeit, 3D-Brownian-Modell, reflektierender Quader, Kugelaufnahme an Tickgrenzen, definierte RNG-Streams und räumliches Beispiel | Allgemeiner Nachbarschaftsindex, bewegliche Ziele, kontinuierliche Grenzflächenereignisse und Absorptions-Konvergenzstudie |
| [I07 #20](https://github.com/CodingFritjof/SimCell/issues/20) | Laufmanifest, komplette Zustandsaufzeichnung, begrenzte Abtastzahl, vollständige versions-/modellgeprüfte Checkpoints, Prozessneustart/Fortsetzung | Streaming-Recorder mit transaktionaler Crash-Recovery, Checkpointmigration, verteilte Ergebnisablage |
| [I08 #21](https://github.com/CodingFritjof/SimCell/issues/21) | Keine Engine-Adapter in dieser Kernlieferung | lpfg/SBML/CVODE-Vergleich mit gleicher Modellsemantik |
| [I09 #22](https://github.com/CodingFritjof/SimCell/issues/22) | Keine Brokerabhängigkeit im lokalen Kern | RabbitMQ-Worker, Eigentümerschaft, Idempotenz/Fencing und Wiederholung |
| [I10 #23](https://github.com/CodingFritjof/SimCell/issues/23) | Reiner Observer einer nativen Aufzeichnung: Kompartimente/Teilchen, Mengen/Module, Messkurven, Wiedergabe, Einzelschritt, Zeitwahl, Import, responsive Darstellung | Live-Gateway, Abonnement, begrenzte Live-Puffer und Rückstau/Drop-Policy |
| [I11 #24](https://github.com/CodingFritjof/SimCell/issues/24) | Reproduzierbarer Referenz-/Index-Messlauf mit gleichen Endzustandskennungen; Rohdaten und Messgrenzen | Profilierung großer gemischter Modelle, Parallelisierung, externer Engine- und gleichwertiger Sprachvergleich |

## Testanforderungen

Die neuen Prüfungen verwenden den echten nativen Kern und echte CLI-Prozesse.
Es gibt keine grünen Platzhalter für noch nicht gelieferte Worker-/Solverfunktionen.

| Testticket | Umgesetzte Fälle | Noch offen |
| --- | --- | --- |
| T01–T04 #2–#5 | Bestehende 56 C#-Fälle und 13 unabhängige C++-Golden-Abgleiche bleiben unverändert; zusätzliche vollständige native Handzustände und Präfixvergleiche Fullscan/Indexed | Kein C#/C++-Vergleich unterschiedlicher Kernsemantiken; die alte Basic-Baseline bleibt ein eigener Vergleich |
| [T05 #6](https://github.com/CodingFritjof/SimCell/issues/6) | Advance(0), zerlegte Advances, Reset, verspätete Reaktionen, Cooldown-/Ankunftsgrenzen, kein Nullzeitfeuern, Uhrüberlauf | Allgemeine adaptive numerische Solver |
| [T06 #7](https://github.com/CodingFritjof/SimCell/issues/7) | Konkurrenz mit gewichteten Ressourcen, eingefrorene Lese-/Inhibitorkanten, PN↔L-Barriere, Mehrfachnachfolger, Quellen/Senken, explizite Stoffbilanz pro Spezies, Transport ohne Doppelzählung, Referenzfolge des Feedbacks | Allgemeine variable Netz-/Raumtopologie |
| [T07 #8](https://github.com/CodingFritjof/SimCell/issues/8) | Veröffentlichte PCG-Wörter, gleiche/verschiedene Seeds, pro Teilchen getrennte Streams, zusätzliche Teilchen beeinflussen vorhandene Streams nicht, komplette RNG-Fortsetzung | Counter-basierte parallele Streams und SSA-/stochastische Reaktionen |
| [T08 #9](https://github.com/CodingFritjof/SimCell/issues/9) | JSON-Roundtrip, echte Prozessfortsetzung, gleichzeitig laufende Reaktionen/Transporte, Module/Parameter/IDs/RNG, unpassendes Modell/Profil/Schema, manipulierte Felder und Kausalitätsprüfung; Fehler lassen Zielzustand unverändert | Versionsmigration und transaktionales Speichermedium |
| [T09 #10](https://github.com/CodingFritjof/SimCell/issues/10) | Vertauschte Definitionsreihenfolge, stabile Priorität/IDs, Geburt/Löschung ohne ID-Wiederverwendung, unabhängig geteilte Modelle, wiederholte Präfixgleichheit | Variation echter Threadzahlen/Partitionen und parallele Netzinstanzänderungen |
| [T10 #11](https://github.com/CodingFritjof/SimCell/issues/11) | Strikte Einheiten/Numerikvalidierung, analytischer gerichteter Ankunftstick, freie 3D-Diffusion gegen 6Dt, halbiertes dt mit gleicher Verteilung, mehrfache Wandreflexion und Bilanz | Absorptionszeiten-Konvergenz, ODE-Referenzen, allgemeine Grenzflächen |
| [T11 #12](https://github.com/CodingFritjof/SimCell/issues/12) | Headless/fein/grob aufgezeichnete Läufe haben denselben vollständigen Endzustand; Observer verändert Zustände nicht; Abspielen/Tempo erzeugen keine weiteren Netzwerkanfragen | RabbitMQ-Redelivery, Replay, Idempotenz/Fencing, langsame Live-Abonnenten |
| [T12 #13](https://github.com/CodingFritjof/SimCell/issues/13) | Manifest mit Modell/Revision/Compiler/System/Build/Zeit/Seed, überprüfte Handzustände mit Herkunft, Linux Debug/Release und Windows Release in CI | Freigabe weiterer Plattformen, kryptografische Artefaktnachweise und ggf. erweiterte Float-Profile |

## Ausführbare Prüfpfade der v1-Erstlieferung

| Pfad | Umfang |
| --- | --- |
| `tests/native/core_tests.cpp` | 29 benannte Semantik-/Numerikgruppen, auch bei `NDEBUG` aktiv |
| `tests/native/test_cli.py` | 6 Prozess-/Dateivertragstests; wird durch CTest aufgerufen, wenn Python gefunden wird |
| `tests/viewer/run-data.test.mjs` | 5 Datenvertragstests gegen die tatsächlich native Beispieldatei |
| `tests/viewer/test_browser.py` | 6 Browserfälle, Desktop/Mobil, sichtbare Werte und Wiedergabe/Import |
| `tests/SimCell.Basic.Tests` | 56 bestehende C#-Testfälle in eigenem Profil |
| `tools/verify_cpp_reference.py` | 13 unabhängige Basic-Golden-Zustände |

Lokal wurden zusätzlich AddressSanitizer und UndefinedBehaviorSanitizer gegen die
nativen Semantik- und CLI-Tests ausgeführt (LeakSanitizer in der eingeschränkten
Ausführungsumgebung deaktiviert). CI führt die Plattformmatrix und die Browserprüfung
aus. Laufzeitwerte sind ausdrücklich keine harten CI-Grenzen.

Das integerbasierte Regelkreismodell erwartet vollständige Gleichheit. Bei Diffusion
vergleichen Wiederholungs-/Fortsetzungstests innerhalb derselben Engineumgebung exakt;
statistische Tests verwenden feste, vorab angegebene Grenzen: 5 % für 8192 freie
Teilchen gegen 6Dt, 7 % für je 4096 Teilchen bei dt und dt/2. Die Box-Muller-Math-
Funktionen begründen kein universelles Bitgleichheitsversprechen über fremde Math-Runtimes.

## Konzentrationsausbau vom 02.12.2026

[Epic #31](https://github.com/CodingFritjof/SimCell/issues/31) ergänzt vier zuerst
angelegte Testtickets und neun Implementierungstickets. [PR #45](https://github.com/CodingFritjof/SimCell/pull/45)
liefert gemeinsame Stoffräume, Feldsolver, Membranen, PN-/L-Kopplung, Feld-Replay,
Bearbeitung und drei weitere Modelle. Die vollständige aktuelle Zuordnung von
#32–#44 zu Quellcode, Tests und Messungen steht in [CONCENTRATION_BACKLOG.md](CONCENTRATION_BACKLOG.md).
V1 und die Basic-Baseline bleiben erhalten. Externe Adapter aus #21 und der weitere
Umfang der ursprünglichen Tickets werden dadurch nicht pauschal geschlossen.
