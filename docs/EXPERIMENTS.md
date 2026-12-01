# Beispielmodelle und Kompartiment-Bearbeitung

Stand: 01.12.2026. Ziel: kleine Eingabefelder und nachvollziehbare Belastungsfälle.

## Drei Modellgrößen

| Auswahl | Kompartimente | Mengenpools | Reaktionen | Wege / davon Diffusion | L-Module am Anfang | L-Regeln | Anfangsmoleküle |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Einfach · Regelkreis | 3 | 3 | 4 | 3 / 0 | 3 | 6 | 0, mit Quelle/Senke |
| Mittel · Signalnetz | 8 | 32 | 48 | 24 / 4 | 16 | 32 | 814 |
| Komplex · Belastungsnetz | 16 | 96 | 192 | 48 / 10 | 48 | 128 | 8912 |

**Einfach** ist das unveränderte [Drei-Kompartimente-Beispiel](../examples/feedback.json):
A sendet Signal nach B, B erzeugt Protein für C, C sendet einen Inhibitor zurück.
Die L-Regeln hemmen und öffnen A. Tickdauer: 0,25 s.

**Mittel** koppelt acht Signal-/Hemmkreise. Eine endliche Vorstufe wird in Signal
umgewandelt; Signale lösen rückwärts laufende Hemmung aus. Abbau und Recycling
führen Reststoffe zurück. Abkürzungen transportieren Signal gerichtet oder durch
3D-Diffusion. Je Kompartiment steuern ein Regler und ein Sensor die Reaktionsfreigabe.
Verschiedene Verzögerungen, Abstände und Schwellen erzeugen Konkurrenz und Rückkopplung.
Tickdauer: 0,1 s. Definition: [medium.json](../examples/medium.json).

**Komplex** verwendet ein 4×4-Raster, größere Ressourcenpools, Proteinbildung und
-export, Inhibitorexport sowie einen Energiezyklus. Protein aktiviert die Erzeugung
von L-Knospen; diese schalten ihrerseits eine Petri-Netz-Reaktion frei und werden
altersabhängig gelöscht. Ein Stamm bleibt bestehen. Zehn Diffusionswege verursachen
viele gleichzeitig aktive Teilchen und belasten die räumliche Berechnung.
Tickdauer: 0,1 s. Definition: [complex.json](../examples/complex.json).

Die größeren Beispiele sind synthetische Funktions-/Lastmodelle, keine kalibrierten
biologischen Modelle. Jede ihrer Reaktionen hat gleich viele Eingangs- und
Ausgangsmoleküle. Im unveränderten Modell bleibt die Gesamtmenge aus freien,
reagierenden und reisenden Molekülen deshalb bei 814 bzw. 8912. Auch Diffusion
kann damit keinen unbegrenzt wachsenden Teilchenbestand erzeugen. Eigene Dosen oder
geänderte Anfangsmengen verändern diese Schranke. Verfügbare Mengen können durch
lange Diffusionswege zeitweise gebunden sein; es gibt keine garantierte Oszillation.

Der versionierte [Katalog](../examples/catalog.json) wird von Anzeige und Runner
verwendet. [generate_examples.py](../tools/generate_examples.py) erzeugt ausschließlich
Modelldefinitionen; die Simulation bleibt im C++-Kern. `--check` prüft die gespeicherten
Definitionen. Zufallsseed und Engineprofil stehen im nativen Manifest.

## Auswählen und bearbeiten

```sh
python3 tools/run_demo.py
# Alternativ direkt mit dem mittleren Modell starten:
python3 tools/run_demo.py --example medium
```

Oben **Einfach**, **Mittel** oder **Komplex** wählen, danach **Start** drücken.
Ein Modellwechsel pausiert den Kern und setzt den Lauf nach nativer Validierung
zurück. **Beispiel neu laden** stellt die Originaldefinition desselben Beispiels
wieder her. Geänderte Modellparameter erscheinen als **Eigene Einstellungen**.
Mengenänderungen gehören zum Laufzustand und ändern die Modellkennung nicht.

Ein Klick auf einen Kreis oder auf seinen Listeneintrag öffnet den Dialog. Ein
laufender Kern wird zuvor an einer Tickgrenze pausiert. Die Liste funktioniert auch
mit Tastatur. Schließen lässt den Kern angehalten; danach **Fortsetzen** wählen.

| Eingabefelder | Wirkung beim Übernehmen |
| --- | --- |
| Aktuelle freie Mengen | Absolute Molekülzahlen, als bilanzierte native Ein-/Ausgabe; Zeit und laufende Reaktionen/Transporte bleiben erhalten |
| Anfangsmengen | Werte für den nächsten Modellanfang; übernehmen setzt den gesamten Lauf zurück |
| Reaktionszeiten | Verzögerung und Mindestabstand in ganzen Ticks; Modellreset |
| Aktivierung und Hemmung | Gewichte bestehender Lese-/Inhibitorkanten an Reaktionen und lokalen L-Regeln; Modellreset |
| Position und Volumen | Position x/y/z und Volumen; Modellreset. Volumen ist derzeit Metadatum, kein Reaktionsratenfaktor |
| Ausgehender Transport | Geschwindigkeit bzw. Diffusionskoeffizient und Zielradius; Modellreset |

„Mindestens“ ist eine Lese-Schwelle, die ab dieser Menge erfüllt ist. „Unter“ ist
eine Inhibitorkante, die ab dieser Menge sperrt. Beide verbrauchen keine Moleküle.
Der Raum bleibt durch `space` begrenzt. Die Grafik projiziert x/y; der Kern verwendet
für Transport und Diffusion auch z. Neue Stoffe, Reaktionen, Kanten und L-Produktionen
werden weiterhin unter **Simulation bearbeiten → Netze und L-Regeln bearbeiten (JSON)**
ergänzt. Ein vollständiger grafischer Netzeditor gehört nicht zu diesem Umfang.

Zum Behalten unter **Simulation bearbeiten** das **aktive Modell herunterladen**.
Das speichert Anfangsmengen/Parameter, keine Laufzeitdosen. Ein Checkpoint enthält
zusätzlich den aktuellen vollständigen Kernzustand. Die ursprünglichen Dateien im
Repository werden von der Oberfläche nicht überschrieben.

Ansichten: [komplexes Modell auf dem Desktop](images/examples-complex-desktop.png),
[Kompartiment-Dialog auf einem schmalen Bildschirm](images/examples-editor-mobile.png).

## Ein kurzer Versuch

1. **Mittel** auswählen und einige Sekunden laufen lassen.
2. **N01** anklicken. Den aktuellen Inhibitor beispielsweise auf **20** setzen,
   übernehmen und schließen. Einzelschritt oder Fortsetzen zeigt die Hemmung.
3. N01 erneut öffnen. Unter **Aktivierung und Hemmung** die Schwelle von
   `N01.close` und unter **Reaktionszeiten** den Abstand von `N01.emit` ändern.
4. **Parameter übernehmen · Lauf zurücksetzen** wählen und den neuen Verlauf starten.
5. Modell herunterladen oder über das Dropdown das Original wieder laden.

Nicht übernommene Eingaben werden beim Schließen verworfen. Vor Übernahme wird der
aktuelle native Zustand erneut abgefragt; ein inzwischen geänderter Zustand verlangt
ein erneutes Öffnen des Dialogs. Nach Zurückspulen entsteht durch eine Mengenänderung
eine neue Fortsetzung. Details: [Live-Steuerung](LIVE_CONTROL.md).

## Die einzelnen Punkte verstehen

Die aufklappbare **Simulationserklärung** unter der Steuerung zeigt Molekülzahlen
je Stoff, Reaktionsstarts, noch offene Reaktionen und die Transportarten. Über
**Was sind die Punkte?** ist sie auch direkt unter der Raumgrafik erreichbar.
Punkt anklicken oder in der nach Stoff/Transport filterbaren Paketliste auswählen:
Der Inspektor zeigt ID, Menge, Herkunft und Ziel, 3D-Position, Reisealter und
Ankunfts-/Diffusionsparameter. Ein weißer Ring markiert das gewählte Paket.

Der frei wandernde Punkt gehört bei Diffusion weiterhin einem festen Ziel. Er
bewegt sich durch den globalen 3D-Quader und wird erst im Zielradius aufgenommen.
Die aktuelle Ansicht projiziert nur x/y. Es gibt bisher keine Membran um eine
Gruppe und keine gemeinsame Konzentration. Die geplante Erweiterung und vorhandene
Vergleichswerkzeuge beschreibt [SPATIAL_CONCENTRATIONS.md](SPATIAL_CONCENTRATIONS.md).

Die Info liest Zustände, ohne den Kern zu steuern. Die Liste zeigt höchstens
25 passende Pakete, die Grafik 2000; Bilanz/Gesamtzahlen berücksichtigen alle.
Für die Untersuchung eines festen Zustands zuerst pausieren.
[Bildschirmansicht mit ausgewähltem Transportpaket](images/simulation-info-desktop.png).

## Messung vom 01.12.2026

Release, GCC 14.2.0, x86_64, glibc 2.41, ein nativer Simulationsthread in einer
geteilten Umgebung ohne CPU-Pinning/Frequenzkontrolle. Engine-Revision
`24359580d1a7eb4d3597b7072cc7d1ef7113487f`. Je Modell 5000 Ticks, Seed 42, ein
Aufwärmlauf und fünf gemessene Läufe im Indexpfad. Reine `advance`-Zeit schließt
Start, Modellvorbereitung, Zustandshash und JSON-Ausgabe aus. Prozesszeit enthält
diese Schritte. Modell-/Binary-/Skripthashes und alle Rohzeiten stehen in
[examples-2026-12-01.json](../benchmarks/results/examples-2026-12-01.json).

| Modell | Kernzeit, Median | Prozesszeit, Median | Ticks/s im Kern | Reaktionsstarts | Teilchenfortschritte |
| --- | --- | --- | --- | --- | --- |
| Einfach | 0,286 ms | 1,741 ms | 17,46 Mio. | 2200 | 11550 |
| Mittel | 11,051 ms | 13,569 ms | 452441 | 32496 | 325384 |
| Komplex | 2,525 s | 2,562 s | 1980 | 147522 | 32827326 |

Die komplexe Berechnung entwickelt 500 simulierte Sekunden in etwa 2,52 Sekunden
reiner Kernzeit. Das ist keine Zusage für Live-Betrieb oder andere Rechner. Im
mittleren Fall schwankte die Kernzeit zwischen 8,30 und 12,56 ms, im komplexen
zwischen 2,482 und 2,562 s. Die Beispiele führen unterschiedliche Arbeit aus;
ihre Tickraten sind kein Sprach-/Enginevergleich. Bei allen Wiederholungen und beim
separaten Export stimmte die vollständige Endzustandskennung je Modell überein.

Ein separater Lauf exportiert 21 Zustandsbilder, alle 250 Ticks. Im komplexen Fall
waren es **52,0 MB** und **4,059 s Prozesszeit**, gegenüber **2,562 s** Median ohne
Zustandsbilder. Das ist ein einzelner Exportlauf, kein wiederholter Ausgabebenchmark.
Die größten abgetasteten Populationen betrugen 125/8029 Teilchen und 16/57 Module
für Mittel/Komplex. Das sind Stichprobenmaxima, keine exakten Spitzen über alle Ticks.
Die abgetastete Gesamtmenge blieb bei 814/8912. Der rohe Export liegt wegen des
20-MB-Limits außerhalb des kleinen Datei-Viewers; er wird für diese Messung nur
temporär erzeugt und anschließend entfernt.

Messung auf dem eigenen Rechner wiederholen:

```sh
python3 benchmarks/example_models.py --engine build/native/simcell --ticks 5000 --repetitions 5
# Ausschließlich Kern berechnen, ohne Anzeige oder Zustandsbilder:
./build/native/simcell --model examples/complex.json --ticks 50000 --seed 42
# Einen dünner abgetasteten Lauf für die Anzeige exportieren:
python3 tools/run_demo.py --example complex --export-only --ticks 5000 --sample-every 1000
```

Unter Windows `build/native/Release/simcell.exe` verwenden. Der Benchmark arbeitet
mit Python-Standardbibliothek und startet die tatsächliche native CLI. Der
1000-Tick-Export erzeugt wesentlich weniger Zustandsbilder; bei eigenen höheren
Mengen/anderen Modellen muss die Dateigröße erneut geprüft werden.

## Konkrete Grenzen und nächster Messschritt

Die bisherige Anzeige erlaubt maximal **16 Kompartimente**, 256 Mengenpools,
16 Spezies, 128 Symbole, 128 Wege und 512 Reaktionen. Das komplexe Beispiel erreicht
die Kompartimentgrenze bereits. Diese Grenze gehört zur Anzeige, nicht zum
Simulationsalgorithmus. Gezeichnet werden höchstens 2000 Transportpakete;
Gesamtzahlen und Stoffbilanz verwenden alle nativen Pakete. Live-Bilder dürfen
übersprungen werden, der Kern rechnet trotzdem jeden Tick. Die Anzeige hält maximal
1201 Bilder bzw. 200000 Entitätseinträge. Importe sind auf 20 MB, 5000 Bilder und
je 500000 Teilchen-/Moduleinträge begrenzt.

Die Modelle begrenzen aktive Transportteilchen auf 3000/20000 und L-Module auf
1000/5000. Die unveränderten Gesamtmengen liegen unter den Teilchenlimits. Diese
Limits sind Fehlergrenzen für Modellläufe, keine gemessenen Hardwarekapazitäten.
Die Live-Historie hat standardmäßig 4096 Ticks und 64 MiB serialisiertes Speicherziel;
JSON/Allocator benötigen zusätzlich RAM. Details stehen im Live-Vertrag.

Für einen wirklichen Kapazitätstest als Nächstes jeweils nur eine Größe erhöhen:
Anfangsmenge, Anzahl der Kompartimente, Anteil der Diffusionswege oder Ausgabetakt.
Kernzeit, Prozesszeit, Speichermaximum und Reaktions-/Teilchenarbeit gemeinsam
beobachten. Die aktuelle Messung zeigt deutlichen Mehraufwand bei vielen Teilchen,
belegt aber noch keine maximale Modellgröße oder einen optimalen Parallelisierungsweg.

## Prüfung

`tests/native/test_examples.py` vergleicht wiederholte vollständige Zustände und
Referenz-/Index-Präfixe beider größeren Modelle, jede Speziesbilanz und die Gesamtmenge.
Zusätzlich werden echte L-Geburt/Löschung, Protein-/Energieaktivität, komplexe
Checkpoint-Fortsetzung und Zurückspulung mit allen Zufallsströmen geprüft. Katalog-
GETs verändern keine Simulation; ein ungültiges Modell erhält den vorherigen Lauf.

`tests/viewer/model-editor.test.mjs` prüft begrenzte Parameteränderungen und native
Standardwerte. Die vierzehn Live-Browserfälle prüfen unter anderem Modellwechsel,
automatische Pause, absolute Dosierung, Modellreset und die mobile Bedienung. Die
bestehenden Offline-/C#-/Kernprüfungen bleiben erhalten. Exakte Gleichheit bei
Diffusion gilt innerhalb desselben dokumentierten Engine-/Math-Runtime-Profils.
