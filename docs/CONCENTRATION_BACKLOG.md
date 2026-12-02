# Konzentrationen v2: Tickets und Implementierungsvertrag

Stand: 02.12.2026. Epic [#31](https://github.com/CodingFritjof/SimCell/issues/31).
Grundlage ist der recherchierte Stand aus PR #30. Neue Branches:
`integration/concentrations-v2` und `feature/concentration-kernel-v2`.

| Zuerst angelegte Tests | Implementierung |
| --- | --- |
| T13 #32: Volumen, Einheiten, gemeinsame Pools, Schwellen | I12 #36: Modellcompiler; I13 #37: PN/L-Kopplung |
| T14 #33: exakte Bilanz und räumliche Genauigkeit | I14 #38: Finite Volumen und Membranen |
| T15 #34: vollständiger Zustand, Checkpoint und Rewind | I15 #39: Live-Eingaben und Replay |
| T16 #35: native Anzeige/Bearbeitung, Desktop/Mobil | I17 #41 und I18 #42: Anzeige und Eingabefelder |
| Alle Testanforderungen | I16 #40: Modelle; I19 #43: Messungen; I20 #44: Dokumentation |

## Vor der Implementierung festgelegter Vertrag

- v1 behält seine Semantik. `simcell.model.v2` ergänzt gemeinsame physikalische
  Domains und einen nativen Feldsolver; Python und Browser rechnen keine Simulation.
- Ein regelmäßiges 3D-Gitter partitioniert den Modellraum. Verschachtelte,
  gitterausgerichtete Quader erhalten jeden Voxel genau einmal. Unterräume werden
  vom zugänglichen Elternvolumen abgezogen. Geschwister dürfen sich nicht überlappen.
- Gemischte Domains besitzen einen gemeinsamen Zustandsknoten. Räumliche Domains
  besitzen einen Knoten pro Voxel. Mehrere Prozessorte lesen und beschreiben denselben
  Raum, ohne einen Sensor zu adressieren.
- Mengenauflösung: **10⁻⁶ Moleküle**, gespeichert als vorzeichenbehaftete Integer.
  Flüsse werden paarweise gebucht. Fraktionale numerische Flussreste werden vollständig
  gesichert. Diese Mengenauflösung ist keine Aussage über physikalische Genauigkeit.
- Finite-Volumen-Fluss: Leitwert × Konzentrationsdifferenz × dt. Innerhalb räumlicher
  Domains gilt D·A/dx, an Membranen P·A, am Außenrand Nullfluss. Ohne konfigurierte
  Permeabilität gibt es keinen passiven Austausch zwischen Domains.
- Der native Compiler berechnet eine stabile feste Unterteilung mit maximal 0,45
  aufsummiertem ausgehendem Flusskoeffizienten pro Knoten/Unterzeitschritt. Eine
  zusätzliche deterministische Entnahmebegrenzung verhindert negative Quanten.
- PN-/L-Sensoren lesen die alte Zustandsgrenze. Feldinputs reservieren Mengen atomar;
  Feldausgänge erscheinen nach der Reaktionsverzögerung. Neu produzierte Mengen
  diffundieren frühestens im nächsten Tick. Expliziter vesikulärer Transport bleibt
  als gerichteter PN-Transport möglich.
- Konzentrations-Untergrenzen sind inklusiv, Obergrenzen exklusiv. Lokaler Sensor
  und expliziter Domainmittelwert sind getrennte Referenzen. Hysterese wird durch
  verschiedene An-/Ausschwellen modelliert. Einheiten: molecule/um3 oder uM.
- Externe Felddosen sind bilanzierte Mengenänderungen am pausierten Tick. Zustand,
  Restflüsse und Membranflusszähler gehören in Checkpoints und Live-Historie.
- Grenzen: maximal 65536 Voxel, 524288 Knoten-Stoff-Einträge und 4096 Unterzeitschritte;
  Zahlen müssen im sicheren JSON-Integerbereich bleiben. Das sind Implementierungs-
  budgets, keine gemessenen Hardwarekapazitäten.

## Vorab festgelegte numerische Abnahme

Geschlossene Bilanz und Wiederholung gelten **exakt in Quanten**. Analytischer
Zwei-Raum-Austausch wird bei hinreichend kleinem dt mit maximal 1 % relativem Fehler
geprüft. Für ein eindimensionales Cosinus-Diffusionsprofil werden L2-Fehler und
Fehlerabnahme bei Gitter-/Zeitschrittverfeinerung getrennt geprüft; Ziel unter 2 %
bei der feinsten geprüften Auflösung. Konstante Konzentration bleibt bis zur
Mengenauflösung stationär. Alle Toleranzen werden mit den Prüffällen dokumentiert.

Vollständige Zustände müssen bei Schrittzerlegung, Referenz-/Indexpfad, Reset,
gleichbleibendem Ausführungsprofil und Prozess-/Live-Fortsetzung identisch sein.
Anzeigewerte werden gegen diese nativen Zustände geprüft. Unterschiedliche
Auflösungen sind Genauigkeitsvergleiche und erhalten keine falsche Gleichheitszusage.

Externe Solveradapter bleiben in #21. Das sekretorische Beispiel ist ein
Funktionsmodell und erhält keine behauptete biologische Kalibrierung.

## Gelieferter Umfang und Prüfnachweise

Umsetzung in [PR #45](https://github.com/CodingFritjof/SimCell/pull/45) auf
`feature/concentration-kernel-v2` gegen `integration/concentrations-v2`.
Der Integrationszweig beginnt am recherchierten Stand aus PR #30. Die Tickets
bleiben bis Review/Übernahme offen; die folgenden Belege beschreiben den gelieferten
Umfang und keine bereits erfolgte Zusammenführung.

| Ticket | Konkreter Beleg |
| --- | --- |
| [T13 #32](https://github.com/CodingFritjof/SimCell/issues/32) | [18 native Feldgruppen](../tests/native/field_tests.cpp): Volumenabzug, zwei Produzenten, uM, Quantenschwellen, Hysterese, alte PN/L-Barriere, ungültige Geometrie/Budgets; [vollständige Handzustände](../tests/reference/field-transport-hand.json) |
| [T14 #33](https://github.com/CodingFritjof/SimCell/issues/33) | [Feldtests](../tests/native/field_tests.cpp): exakte Bilanz/Nullfluss/Selektivität/aktiver Export; analytischer Zwei-Raum-Fall; getrennte Gitter-/Zeitschrittverfeinerung und Restflüsse; [numerische Rohwerte](../benchmarks/results/field-numerics-2026-12-02.json) |
| [T15 #34](https://github.com/CodingFritjof/SimCell/issues/34) | [Native Gruppen](../tests/native/field_tests.cpp) vergleichen Reset, zerlegte Schritte, kanonische Definitionen und Reference/Indexed vollständig; [6 Feldprozessfälle](../tests/native/test_field_process.py) prüfen Neustart mit Feld/PN/Paketen, Eingaben genau einmal, neue Zukunft und atomare Fehler |
| [T16 #35](https://github.com/CodingFritjof/SimCell/issues/35) | [Node-Feldvertrag](../tests/viewer/field-data.test.mjs), [Editorvertrag](../tests/viewer/model-editor.test.mjs), [19 Live-Browserfälle](../tests/viewer/test_live_browser.py), [8 Offline-Fälle](../tests/viewer/test_browser.py): native Werte, keine Steuerbefehle beim Anzeigen, echtes z-Pixel, Geometrie/Mischung/D/P/Schwellen und atomare Ablehnung |
| [I12 #36](https://github.com/CodingFritjof/SimCell/issues/36) | [field_model.cpp](../src/core/field_model.cpp), [model.cpp](../src/core/model.cpp): v2-Compiler, physikalische Domains, Knotenzuordnung, zugängliche Volumina und Budgets |
| [I13 #37](https://github.com/CodingFritjof/SimCell/issues/37) | [runtime.cpp](../src/core/runtime.cpp), [fields.cpp](../src/core/fields.cpp): lokale/gemittelte PN/L-Sensoren, atomare Feldinputs, verzögerte Outputs, bilanzierte Umwandlung und alte Zustandsgrenze |
| [I14 #38](https://github.com/CodingFritjof/SimCell/issues/38) | [fields.cpp](../src/core/fields.cpp): gepaarte Integerflüsse, Flussreste, stabile Unterteilung, Entnahmebegrenzer, selektive Membranen; T14 und vesikuläre Membrankette |
| [I15 #39](https://github.com/CodingFritjof/SimCell/issues/39) | [checkpoint.cpp](../src/core/checkpoint.cpp), [live.cpp](../src/core/live.cpp): vollständige Felder/Restflüsse/Nettozähler, quantisiertes Eingabejournal und echte Rückspulung; T15 |
| [I16 #40](https://github.com/CodingFritjof/SimCell/issues/40) | [Generator](../tools/generate_field_examples.py), [Katalog](../examples/catalog.json), [shared](../examples/shared.json), [spatial](../examples/spatial.json), [secretory](../examples/secretory.json); Prozessfall prüft Glukoseentnahme und erneute Freisetzung |
| [I17 #41](https://github.com/CodingFritjof/SimCell/issues/41) | [field-view.mjs](../src/viewer/field-view.mjs), [viewer.mjs](../src/viewer/viewer.mjs): native Farbkarte, Konturen, Schnitte, Werte/Schwellen, symbolischer Nettofluss, Konzentrations-/Exportverlauf; [Desktopbild](images/fields-shared-desktop.png) und [Mobilbild](images/fields-spatial-mobile.png) |
| [I18 #42](https://github.com/CodingFritjof/SimCell/issues/42) | [model-editor.mjs](../src/viewer/model-editor.mjs) und Dialog: aktuelle Konzentrationen ohne Reset, Anfangsmengen/Geometrie/Gitter/Schwellen/D/P mit validiertem Reset; native Browserabnahme |
| [I19 #43](https://github.com/CodingFritjof/SimCell/issues/43) | [Messskript](../benchmarks/field_benchmark.py), [9 Fälle mit Rohzeiten](../benchmarks/results/fields-2026-12-02.json), [Fehlerwerte](../benchmarks/results/field-numerics-2026-12-02.json), [Auswertung und Speicherumfang](PERFORMANCE.md) |
| [I20 #44](https://github.com/CodingFritjof/SimCell/issues/44) | [V2-Vertrag/Bedienung](CONCENTRATION_KERNEL.md), [aktualisierte Recherche](SPATIAL_CONCENTRATIONS.md), diese Abdeckung, README und [Viewer-Anleitung](../src/viewer/README.md) |

Prüfpfade: CTest mit sechs Suites; 19 Node-Verträge; 19 Live-/8 Offline-Browserfälle.
Lokal zusätzlich ASan/UBSan (LeakSanitizer umgebungsbedingt deaktiviert).
CI prüft Linux Debug/Release, Windows Release, Browser und die eigenständige
C#-Baseline/13 C++-Goldens. Laufzeitwerte sind keine CI-Schwellen.

Grenzen bleiben explizit: keine freie Membrangeometrie, dynamische Raumtopologie,
biologische Kalibrierung, SSA, verteilte Einzelzelle, GPU/OpenMP oder externer
Solveradapter. Diese Funktionen sind keine Voraussetzung für die hier festgelegten
kleinen v2-Abnahmen und werden nicht als implementiert ausgewiesen.
