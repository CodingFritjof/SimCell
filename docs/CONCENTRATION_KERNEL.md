# Konzentrationskern v2

Stand: 02.12.2026. Umsetzung von [Epic #31](https://github.com/CodingFritjof/SimCell/issues/31)
in [PR #45](https://github.com/CodingFritjof/SimCell/pull/45). Die Tickets wurden vor
der Implementierung angelegt. [Abdeckung und Abnahmekriterien](CONCENTRATION_BACKLOG.md).

## Ausprobieren

```sh
python3 tools/run_demo.py --example shared
python3 tools/run_demo.py --example spatial
python3 tools/run_demo.py --example secretory
```

Jeweils einen Runner starten. Das Dropdown bietet alle sechs Beispiele. Start,
Pause, Stop und Zurückspulen steuern den eigenständigen C++-Prozess. Python
vermittelt Befehle; JavaScript zeigt native Mengen und Sensorwerte an.

| Beispiel | Inhalt | Einfacher Versuch |
| --- | --- | --- |
| `shared` | Zwei Produzenten, Sensor und aktiver Exporter in gemeinsamem Cytosol; separater Außenraum | Konzentration bei P1 auf 2 setzen, einen Tick weitergehen: Produzenten schließen. Export senkt innen die Konzentration und erhöht außen die Menge. |
| `spatial` | Räumliches Cytosol, lokale Produktion, Protein-Diffusion und selektive Membran; gesperrter Marker | Protein/Marker umschalten; lokale Werte mit dem Domainmittel vergleichen; P oder D verändern. |
| `secretory` | Glukosereiz, ER-Synthese, Golgi-Verarbeitung, Granula-Speicherung, Exocytose und Aufnahme/Abbau außen | Glukose außen entnehmen, einige Sekunden laufen lassen; erneute Zugabe startet nach der Reizübertragung die Freisetzung wieder. |

Das sekretorische Beispiel ist ein **nicht kalibriertes Funktionsmodell**. Es bildet
keine physiologisch validierte Betazelle, Signaltransduktionskaskade oder Vorhersage
eines Insulinspiegels ab. Die Drei-/Acht-/Sechzehn-Kompartimente-Beispiele bleiben
unverändert als v1-Modelle verfügbar.

## Bedienung und Bedeutung der Grafik

Die Konturen zeigen physikalische Stoffräume. Kreise sind Prozessorte innerhalb
dieser Räume. Die Stoffkarte zeigt native Konzentrationen im ausgewählten echten
z-Schnitt, keine Projektion aller z-Schichten. Nur Prozessorte und Pakete dieser
Schicht erscheinen in der Grafik; die Liste zeigt weiterhin alle Prozessorte.

Eine gemischte Domain hat überall denselben Wert. Eine räumliche Domain zeigt
Voxelwerte. Die feste Farbskala eignet sich für Vergleiche; **Automatisch** passt
sie an das Maximum im Schnitt an und ist entsprechend beschriftet. Gesättigte
Werte werden angezeigt. Farben dienen der Darstellung und verändern keine Mengen.

**Stoffräume, Sensoren & Membranen** lässt sich aufklappen. Dort stehen zugängliche
Volumina, freie Mengen, Domainmittel und native Sensorbedingungen. „Erfüllt“ betrifft
nur die einzelne Konzentrationsbedingung; Modulzustand, Ressourcen oder andere
Guards können die Reaktion weiterhin sperren. Der Verlauf zeigt wahlweise die
mittleren Konzentrationen eines Raums oder den kumulierten Nettoexport einer Membran.

Membranfluss ist positiv von `inside` nach `outside`. Tabellen und Verlauf verwenden
den nativen kumulierten Zähler. Die Rate ist der Mittelwert **zwischen zwei empfangenen
Zuständen**, kein momentaner Einzel-Fluss. Pfeile zeigen diesen Nettofluss symbolisch
an einer repräsentativen echten Membranfläche; sie bilden keine lokalen Flussdichten ab.
Aktive Transfers sind auch bei passiver Permeabilität null möglich. Vesikuläre
Übertritte werden bei Ankunft gebucht. Die vorhandene Paketinspektion bleibt verfügbar.

Ein Klick auf einen Prozessort pausiert und öffnet den Dialog:

- **Aktuelle Konzentration:** native Zugabe/Entnahme am aktuellen Tick, ohne Reset.
  In einer gemischten Domain betrifft sie den gemeinsamen Pool, räumlich den Voxel
  des Prozessorts. Separate `places` werden weiterhin in ganzen Molekülen bearbeitet.
- **Anfangsmengen, Schwellen, Reaktionszeiten, D und P:** validierte Modelländerung
  mit Neustart. Änderungen gelten je nach Feld für Raum, Stoff oder alle Prozessorte.
- **Position und Volumen:** Domainmodus, Quadergrenzen und globale Gitterauflösung.
  Das echte Volumen wird abgeleitet und angezeigt; Geometrie muss zum Gitter und zu
  allen Prozessorten passen. Ein räumlicher aktiver Exportort muss an seiner Membran liegen.

Fehler erhalten den vorherigen Lauf. Schließen lässt ihn pausiert. Neue Räume,
Stoffe, Membranen, Reaktionen und Kanten ergänzt man im JSON-Editor; der Dialog
bearbeitet vorhandene Parameter. Das aktive Modell lässt sich herunterladen.

## Modellvertrag

`simcell.model.v2` erweitert v1; v1 behält seine Semantik und sein Ausführungsprofil.
Vollständige Beispiele stehen unter `examples/shared.json`, `spatial.json` und
`secretory.json`; `tools/generate_field_examples.py --check` prüft ihre Definitionen.

| Feld | Vertrag |
| --- | --- |
| `units` | `time: s`, `length: um`, `amount: molecule`, zusätzlich `concentration: molecule/um3` oder `uM` |
| `space`, `field_grid.shape` | Gemeinsamer Quader und regelmäßiges Gitter `[nx,ny,nz]`; dx/dy/dz aus Geometrie und Auflösung |
| `fields` | Je Stoff `species`, `diffusion_um2_s >= 0`, optional positives `display_max` |
| `domains` | Eindeutige ID, optional `parent`, `mode: mixed` oder `spatial`, `min/max`, optionale Initialwerte |
| `domains[].initial` | Je Stoff entweder `amount` in Molekülen oder `concentration` in der Modelleinheit; beides gleichzeitig ist ungültig |
| `field_seeds` | Optionale lokale Anfangsimpulse `{domain,species,position,amount}`; kein laufender Quellterm |
| `membranes` | `{id,inside,outside,permeability:[{species,um_s}]}` zwischen tatsächlich angrenzenden Domains |
| `compartments[].domain` | Physikalischer Raum des Prozessorts; Position muss in einem eigenen zugänglichen Voxel liegen |
| `field_inputs/field_outputs` | PN-Kanten `{domain,species,weight}`; positive ganze Moleküle je Reaktionsstart/-abschluss |
| `concentrations` | PN-/L-Guards `{domain,species,sample,min?,max?}`; `sample: local` als Standard oder `mean` |

Eine Root-Domain deckt `space` ab. Unterräume müssen im Elternraum und ihre Grenzen
auf Voxelgrenzen liegen. Geschwister dürfen sich nicht überlappen. Jeder Voxel gehört
der tiefsten Domain; Unterräume werden von Elternvolumina abgezogen. Leere zugängliche
Räume sind ungültig. Obergrenzen der Positionsbereiche sind exklusiv. Der Compiler
ordnet IDs kanonisch und erzeugt stabile Indizes. `compartments[].volume_um3` bleibt
ein v1-Metadatum; v2-Konzentrationen verwenden ausschließlich das abgeleitete Raum-
bzw. Voxelvolumen.

Gemischt bedeutet einen gemeinsamen Zustandsknoten pro Domain, auch wenn sie um
Organellen herum liegt. Das setzt sofortige perfekte Durchmischung voraus; getrennte
Teilgebiete derselben gemischten Domain sind daher ebenfalls gekoppelt. Räumlich
bedeutet einen Knoten pro Voxel und lokale Nachbarschaftsflüsse.

Für Moleküle/µm³ gilt `c = N/V`. Für µM gilt
`c = N/(602.214076 * V_um3)`. Reagierende oder vesikulär transportierte Moleküle
sind nicht Teil der freien Feldkonzentration. Quellen, Verbrauch und Stoffumwandlungen
werden separat bilanziert. Die Felder sind eine deterministische Mengenapproximation;
fraktionale Moleküle bedeuten keine simulierten Bruchteile einzelner Teilchen.

Beispiel für einen Produzenten und eine L-Regel im selben Raum, ohne Sensoradresse:

```json
{
  "transition": {
    "id": "P.produce", "compartment": "P", "delay_ticks": 1,
    "requires_symbol": "open",
    "field_outputs": [{"domain": "cytosol", "species": "protein", "weight": 6}]
  },
  "rule": {
    "id": "S.close", "compartment": "S", "symbol": "open",
    "concentrations": [{"domain": "cytosol", "species": "protein", "sample": "local", "min": 1.2}],
    "successors": [{"symbol": "closed"}]
  }
}
```

Dies sind Ausschnitte für `transitions` und `rules`, keine vollständige Modelldatei.
Guards dürfen den eigenen Raum lesen; `min` ist inklusiv und `max` exklusiv.
Die native Prüfung arbeitet mit passend aufgerundeten Quantenschwellen. Separate
Regeln „schließen ab 1,2“ und „öffnen unter 0,6“ bilden Hysterese ab. `mean` liest
die gesamte freie Menge geteilt durch das zugängliche Raumvolumen, `local` den
Voxel am Prozessort; in gemischten Domains fallen beide zusammen.

Ein aktiver Feldexport verwendet lokale `field_inputs` und einen `field_output`
in den benachbarten Raum mit zusätzlichem `membrane: "ID"`. Verbrauch und Ausgabe
können pro Stoff verschieden sein und werden als chemische Umwandlung bilanziert.
Räumliche Ausgänge müssen über eine tatsächliche Nachbarfläche erreichbar sein.

Vesikulärer Transport bleibt ein separater gerichteter `route` zwischen `places`.
Bei unterschiedlichen Domains nennt `routes[].membranes` **alle** überquerten
Membranen in lückenloser Reihenfolge. Das ist expliziter aktiver Transport unabhängig
von P; Pfad-/Kollisionsgeometrie ist damit nicht simuliert. Unbegrenzte Brownsche
Zielsuche ist auf v1 beschränkt; v2 verwendet die konservative Felddiffusion.

## Numerik und Zeitgrenze

Eine Molekülmenge entspricht **1 000 000 Integerquanten**. Initialwerte und externe
Dosen werden nativ auf das nächste Quantum gerundet (halbe Werte vom Nullpunkt weg).
Domainmengen werden gleichmäßig auf ihre Knoten verteilt; Restquanten erhalten
stabil die ersten Knoten. Eine Domainentnahme verteilt sich proportional mit stabiler
Restentnahme. Feldquanten, Ganzmolekül-Pools, reagierende und reisende Mengen besitzen
zusammen eine exakte überprüfte Bilanz.

Das Finite-Volumen-Verfahren benutzt Leitwert `g = D*A/dx` innerhalb räumlicher
Domains und `g = P*A` an Membranen. Zwischen zwei Domains fehlt ohne Membran bzw.
ohne Permeabilität der passive Austausch. Der globale Außenrand ist geschlossen
(Nullfluss). Vorbereitete Flächen verbinden räumliche Knoten; gemischte Knoten
fassen die zugehörigen Grenzflächen zusammen.

Für einen Solver-Unterzeitschritt gilt in Quanteneinheiten:

```text
raw_flux = g * dt_sub * (q_a/V_a - q_b/V_b) + saved_residual
requested = trunc(raw_flux)
saved_residual = raw_flux - requested
```

Der Compiler wählt fest
`substeps = max(1, ceil(tick_seconds * max_node_field(sum(g)/V) / 0.45))`.
Alte Mengen liefern alle Flüsse eines Unterzeitschritts; ein zweiter Puffer sammelt
sie. Eine zusätzliche stabile Entnahmebegrenzung verhindert negative Mengen durch
Rundung oder numerische Grenzfälle. Nur tatsächlich übertragene Quanten werden auf
beiden Seiten gegensinnig gebucht. Fraktionale Restflüsse bleiben pro Kante und
Stoff erhalten, damit kleine Flüsse nicht bei jedem Tick verschwinden. Durch den
Entnahmebegrenzer gekappte ganzzahlige Wünsche werden nicht als Schuld weitergetragen.

Ein Tick folgt dieser Reihenfolge:

1. L-Regeln und PN-Freigaben lesen die alte Zustandsgrenze.
2. PN-Starts reservieren verfügbare lokale Mengen in stabiler Prioritäts-/ID-Reihenfolge.
3. Bestehende Transportpakete bewegen sich; das freie Feld diffundiert über die Unterzeitschritte.
4. Fällige Reaktionen geben ihre Ausgänge ab, neue L-Module werden übernommen.
5. Die neue Grenze wird sichtbar. Neue Feldausgänge wirken auf Freigaben und Diffusion ab dem nächsten Tick.

Teilchenankünfte betreffen separate Places; ihre Membranübertritte werden bei Ankunft
gebucht. Indexed-/Reference-Pfade unterscheiden die Auswahl der zu prüfenden PN-
Freigaben, nicht die Fachsemantik. Feldabhängige Übergänge werden pro Tick erneut
geprüft. Der Solver ist seriell, mit deaktivierter FMA-Kontraktion bzw. strengem
MSVC-Gleitkommaprofil, ohne Fast-Math oder parallele Reduktion.

Exakte Bilanz ist **keine** Aussage über physikalische Genauigkeit. Feste Quanten,
endliches Gitter, explizite Zeitintegration, PN-Taktung und ideale Durchmischung
begrenzen die Näherung. Bei anderen Auflösungen werden Fehler verglichen, keine
gleichen Trajektorien erwartet. Seltene Moleküle/Fluktuationen erfordern gegebenenfalls
ein anderes Modell; ein externer Teilchenadapter ist hier nicht eingebaut.

## Zustand, API und Fortsetzung

Das Profil heißt `conservative-fields-quanta-v1`, die v2-Enginekennung
`simcell-native-0.2.0`. Das Manifest enthält Compiler, Revision, Plattform, Modellhash,
Einheiten sowie `field_layout` mit Geometrie, Volumina, Voxel-/Knotenzuordnung,
Membranen, Stoffparametern, Quantisierung und Unterteilung.

`state.field_state` enthält Mengen `[field][node]`, fraktionale Restflüsse
`[field][edge]`, vorzeichenbehaftete kumulierte Membranflüsse `[membrane][field]`
und externe Zu-/Abgänge pro Spezies. `state.sensors` enthält die nativ abgeleiteten
Sensorwerte und Entscheidungen. Checkpoints sichern zusätzlich alle bisherigen
PN-/L-/Ereignis-/Transportzustände. Restore erfolgt nach vollständiger Validierung
atomar und prüft Profil, Modell, Prüfsumme, Dimensionen und Bilanz.

Felddosen verwenden die bestehende `inputs`-Operation:

```json
{"op":"inputs","inputs":[{"domain":"cytosol","species":"protein","delta":0.125,"position":[-5.5,0.5,0]}]}
```

`delta` ist immer eine **Molekülmenge**, unabhängig von der Konzentrationseinheit.
Mit Position gilt sie für den lokalen Knoten; ohne Position für den ganzen Raum.
Die Liste wird geordnet auf einem Kandidatenzustand verarbeitet und insgesamt atomar
übernommen. Negative Mengen/ungültige Referenzen verwerfen die gesamte Liste.
Die native Historie speichert quantisierte Dosen; Rewind/Fortsetzung wiederholt sie
genau einmal. Eine neue Änderung in der Vergangenheit verwirft die alte Zukunft.

```sh
./build/native/simcell --model examples/spatial.json --ticks 73 --checkpoint build/prefix.json
./build/native/simcell --model examples/spatial.json --resume build/prefix.json --ticks 167
./build/native/simcell --model examples/spatial.json --ticks 240 --sample-every 20 --output build/field-run.json
```

Gleichheit gilt für den vollständigen Zustand im dokumentierten seriellen Profil.
Beliebige Compiler, Solverprofile oder Threadzahlen erhalten keine pauschale
Bitgleichheitszusage. Die bestehenden v1-Goldens und C#-Tests bleiben eigenständig.

## Prüfung, Genauigkeit und Grenzen

`ctest` führt 29 bisherige native Semantikgruppen, **18 Feldgruppen**, 16 Live-,
6 alte Modell-, 6 neue Feldprozess- und 6 CLI-Fälle aus. Dazu kommen **19 Node-Verträge**
und **19 Live-/8 Offline-Browserfälle**. Die C#-Baseline bleibt mit 56 Tests in CI.
Die unabhängige Handreferenz `tests/reference/field-transport-hand.json` enthält zwei
vollständige Zustände: 1 Molekül innen, 0 außen; nach einem Schritt 0,75/0,25.
Sie wird durch native Prozesse und den Viewer geprüft.

| Analytische Prüfung | Festgelegte Abnahme | Ergebnis des lokalen Release-Laufs |
| --- | --- | --- |
| Zwei gemischte Räume, 2 s Austausch | Relativer Fehler unter 1 % | 0,067363 % bei dt = 0,01 s |
| Zeitschrittverfeinerung, derselbe Fall | Fehler sinkt bei dt = 0,04 / 0,02 / 0,01 s | Absolut 0,00185472 / 0,000923721 / 0,000460721 Moleküle |
| Neumann-Cosinusprofil, 1D, D = 0,1, t = 0,1 s | Sinkender L2-Fehler, feinster Fall unter 0,02 | n = 4/8/16: 0,000797169 / 0,000203987 / 0,0000517303 Moleküle/µm³ |
| Cosinus-Zeitverfeinerung, n = 16, gegen exakten diskreten Raummodus | Sinkender zeitlicher L2-Fehler bei dt = 0,002 / 0,001 / 0,0005 s | Normiert durch Anfangsskala 10000: 0,0000155256 / 0,00000775786 / 0,00000387757 |
| Bilanz, Nullfluss, selektive Membran, aktive Ausfuhr | Exakte Integerquanten, keine negativen Mengen | Native Feld- und Prozessprüfungen |

Die Zeitverfeinerung wird am analytischen Zwei-Raum-Fall und am festen Cosinusgitter,
die Gitterverfeinerung am kontinuierlichen Cosinusprofil getrennt geprüft.
[Numerische Rohwerte](../benchmarks/results/field-numerics-2026-12-02.json).
Das sind konkrete Testfälle, keine universelle
Fehlergarantie. Zusätzliche Fälle prüfen uM, Hysterese, kleinste Quantenschwellen,
subquantische Restflüsse, konkurrierende Reaktionen, kanonische Definitionen,
Prozessfortsetzung, Live-Replay und abgelehnte Geometrie/Budgets.

Budgets: maximal 128 Domains, 16 Felder, 128 Voxel je Achse, 65536 Voxel insgesamt,
524288 Mengen-Knoten-Stoff-Einträge und 4096 Solver-Unterzeitschritte. Mengen/Zähler
müssen im sicheren JSON-Integerbereich bleiben; v2 begrenzt kombinierte tatsächliche
Mengen auf 2^53−1 Quanten. Ein abgeleiteter nativer Gesamtzähler prüft dieses Budget
auch unmittelbar vor Reaktionsabschlüssen über alle Stoffe/Poolarten; er wird beim
Restore aus dem Zustand rekonstruiert. Diese Grenzen sind Validierungsbudgets, keine gemessenen
Hardwaregrenzen. Die Flussrestmatrix wächst zusätzlich mit Kanten × Stoffen.

Der kleine Browser begrenzt weiterhin u. a. 16 Prozessorte, 16 Spezies und 20 MB
pro Import; zusätzlich höchstens 2 Millionen Feld-/Restflusseinträge über den Import.
Live bleibt der Beobachterpuffer auf 1201 Bilder bzw. 200000 Entitätseinträge inklusive
Feldern begrenzt. Ein großes Feld kann daher nur wenige Livebilder behalten.
Die native Historie besitzt eigene Budgets; JSON-Snapshots/Checkpoints können den
Live-Durchsatz begrenzen. Binäres Streaming, GPU/OpenMP, adaptives Gitter, freie
Membranformen, dynamische Geometrie ohne Reset und externe Solveradapter sind weiterer Ausbau.

[Messskript und Rohdaten](PERFORMANCE.md) trennen native Kernzeit, Prozesszeit,
Ausgabe und Datenumfang. Externe BioFVM-/Smoldyn-/VCell-Vergleiche bleiben in #21.
