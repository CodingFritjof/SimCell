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
