# Tests für SimCell

## Konzentrationskern v2 seit 02.12.2026

Die [zuerst angelegten Testtickets T13–T16](../docs/CONCENTRATION_BACKLOG.md) werden
durch 18 native Feldgruppen, 6 Feldprozessfälle und die erweiterten Node-/Browser-
verträge geprüft. `ctest --test-dir build/native --output-on-failure` enthält alle
nativen Gruppen und Prozesse. `node --test tests/viewer/*.test.mjs` prüft 19 Verträge;
die Browserprüfung enthält 19 Live- und 8 Offline-Fälle. Numerische Toleranzen,
vollständige Handreferenz, Quantenauflösung und gemessene Fehler stehen im
[v2-Vertrag](../docs/CONCENTRATION_KERNEL.md). Die nachfolgenden Abschnitte halten
die bisherige v1-/Basic-Abdeckung fest; diese Tests bleiben erhalten.

## Live-Steuerung seit 01.12.2026

CTest führt zusätzlich 16 echte native Prozess-/Gatewayfälle aus (`native_live`).
Sie sichern autonome Ausführung, Start/Pause/Stop/Reset, Rückspulung, Eingabe-Replay,
Modellvalidierung, begrenzte Historie und blockierte Observerausgabe. Sieben
End-to-End-Browserfälle steuern den echten Kern über die Oberfläche:

```sh
python3 tests/viewer/test_live_browser.py build/native/simcell
```

Siehe [LIVE_CONTROL.md](../docs/LIVE_CONTROL.md). Die vorherigen Fälle bleiben gültig.

## Native Kern- und Observerprüfungen

Die bestehende Basic-Testgrundlage unten bleibt erhalten. Der neue C++20-Kern besitzt
zusätzliche Tests für seine eigene Zeit-/Kopplungssemantik:

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Release
cmake --build build/native --config Release --parallel 2
ctest --test-dir build/native -C Release --output-on-failure
node --test tests/viewer/run-data.test.mjs
```

29 native Prüfgruppen, 6 CLI-Vertragstests, 5 Observer-Datenfälle und 6 echte
Browserprüfungen sind in [KERNEL_TICKET_COVERAGE.md](../docs/KERNEL_TICKET_COVERAGE.md)
den Tickets #6–#13 zugeordnet. Browseranleitung: [Viewer](../src/viewer/README.md).
Die vollständigen handgerechneten nativen Zustände stehen unter
`native/fixtures/delayed-transfer-v1.json`; Änderungen werden im PR geprüft und nicht
automatisch aus einem neuen Lauf übernommen.


## Bestehende Basic-Testgrundlage

Epic: [#1](https://github.com/CodingFritjof/SimCell/issues/1). Die Testanforderungen wurden vor diesem Projekt angelegt; die vollständige Strategie steht im [Dokumentations-PR #25](https://github.com/CodingFritjof/SimCell/pull/25).

## Ausführen

Benötigt wird das in global.json festgelegte .NET SDK 10.0.404. Die Tests verwenden xUnit.net v3 und testen direkt BasicSimulation, also denselben Code wie die Konsolenanwendung.

```sh
dotnet restore SimCell.slnx --locked-mode -m:1
dotnet test SimCell.slnx -c Release --no-restore -m:1
dotnet test SimCell.slnx -c Debug --no-restore -m:1
```

Unter Linux kann zusätzlich die unabhängige C++-Referenz geprüft werden:

```sh
python3 tools/verify_cpp_reference.py
```

Dieses Skript benötigt Python 3 und einen C++20-Compiler. Es schreibt keine Fixtures. Die GitHub-Actions-Matrix führt die C#-Tests unter Linux (Debug/Release) und Windows (Release) aus und prüft C++ zusätzlich unter Linux.

## Tatsächlich geprüfter Umfang

| Tickets | Vorhandene Prüfung |
| --- | --- |
| [T01 / #2](https://github.com/CodingFritjof/SimCell/issues/2) | Eigenständiges Testprojekt, Lösung, Paket-Lockfile, SDK-Profil und CI |
| [T02 / #3](https://github.com/CodingFritjof/SimCell/issues/3) | Sechs handgerechnete Schrittgrenzen; 13 feste vollständige Golden Cases; unsigned-Überlauf |
| [T03 / #4](https://github.com/CodingFritjof/SimCell/issues/4) | 100 Wiederholungen pro Ringgröße, verschachtelte Läufe, unabhängige Arrays und Neuinitialisierung |
| [T04 / #5](https://github.com/CodingFritjof/SimCell/issues/5) | FullScan/Indexed an jeder geprüften Grenze; vollständige C++-Goldens; drei große Prüfsummen |
| [T05 / #6](https://github.com/CodingFritjof/SimCell/issues/6) | Teilumfang: gleiche Zustände bei verschiedenen Schrittblöcken und Null-Schritt-Aufrufen |
| [T06 / #7](https://github.com/CodingFritjof/SimCell/issues/7) | Teilumfang: beide Regeln lesen den alten Zustand; gezielte Gegenfälle für vorzeitige Rückwirkung |
| [T12 / #13](https://github.com/CodingFritjof/SimCell/issues/13) | Teilumfang: CI-Profile, Kulturunabhängigkeit und kontrollierte Baselinepflege |

Nicht implementiert und deshalb weiterhin offen sind allgemeine Scheduler-/Zeitgrenzen, Ressourcenwettbewerb, chemische Stoffbilanzen, stochastische Modelle, Checkpointdateien, parallele Topologieänderungen, numerische Solver und RabbitMQ-/Viewer-Integrationen (#6 bis #13). Es gibt dafür keine übersprungenen Platzhaltertests.

## Vergleichsregeln und Referenzen

Verglichen werden Position, Modulart und Alter jeder Instanz. Laufzeitmesswerte sind ausgeschlossen. Die Fixture basic-ring-v1.json enthält Modellversion, konkrete Referenzrevision und SHA-256 der unveränderten C++-Quelle. Ihr Stand wurde mit C++ erzeugt und gegen die sechs Handfälle geprüft. Beide C#-Pfade lesen die festen Erwartungen; sie erzeugen sie nicht selbst.

Eine beabsichtigte Regeländerung benötigt einen normalen PR mit neu begründeten Erwartungen und Herkunft. Goldens und Paket-Lockfile werden nicht stillschweigend während eines Tests aktualisiert. Für andere SDK-/Runtimeprofile und künftige Fließkomma-Solver wird erst nach gezielter Prüfung eine Zusage gemacht.

Die Tests sind bewusst auf das aktuelle kleine Ganzzahlmodell begrenzt. Sie legen die endgültige Sprache oder Bibliothek des späteren Simulationskerns nicht fest.

## Validierung der ersten Grundform

Unter Linux wurden 56 Tests in Debug und Release ohne Fehler oder übersprungene Fälle ausgeführt. Die unabhängige C++-Prüfung bestätigt alle 13 Golden Cases. Eine vorübergehend absichtlich verfälschte Altersregel wurde von den Handfällen erkannt; anschließend wurde die Originalregel wiederhergestellt und erneut geprüft. Windows wird durch die CI-Matrix geprüft; ein lokaler Linux-Lauf ersetzt diese Prüfung nicht.
