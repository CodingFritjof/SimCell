# Gemeinsame Stoffräume, Membranen und Konzentrationen

Recherche: 01.12.2026; Umsetzung: 02.12.2026 in [PR #45](https://github.com/CodingFritjof/SimCell/pull/45).
**Gemeinsame Pools, räumliche Felder und das sekretorische Funktionsbeispiel sind
im nativen v2-Kern implementiert.** [Vertrag und Bedienung](CONCENTRATION_KERNEL.md),
[Tickets und Nachweise](CONCENTRATION_BACKLOG.md), [Messungen](PERFORMANCE.md).
Die folgenden Abschnitte halten die fachliche Herleitung und externe Kandidaten
fest. Teilchenadapter, freie Membranformen und biologische Kalibrierung bleiben offen.

## Was der frei wandernde Punkt heute bedeutet

Ein Punkt kommt aus `state.particles`. Auf gerichteten Wegen ist er ein Mengenpaket;
bei Diffusion ein einzelnes Molekül. Im mittleren Beispiel sind grüne Punkte Signal.
Ein Bildschirmbild allein bestimmt seine ID und den Transporttyp nicht eindeutig.
Der neue Klick-Inspektor zeigt diese Angaben aus dem tatsächlichen Kernzustand.

Die weiterhin verfügbare v1-Diffusion verwendet 3D-Brownsche Bewegung im globalen reflektierenden
Quader `space`. Jedes Molekül besitzt bereits einen festgelegten Empfänger. Aufnahme
erfolgt nur an einer Tickgrenze innerhalb dessen 3D-Zielradius. Es kann lange und weit
außerhalb des Kreises der Kompartimente wandern. Ein scheinbarer Kontakt in der
x/y-Projektion muss in z kein Kontakt sein. Die gestrichelte Route führt ein
diffundierendes Molekül nicht entlang der Linie.

Dies ist in v1 Transport zwischen Mengenpools, noch keine Reaktions-Diffusionsumgebung
mit frei wählbarem Empfänger oder gemeinsamem Cytosol. Die gezeichneten Kreise sind
Standorte, keine undurchlässigen Hüllen. `volume_um3` beeinflusst im v1-Kern keine
Reaktionsrate. Der Compiler verlangt lokale Eingänge/Guards und explizite Routen für
nichtlokale Ausgänge; ein gemeinsamer Raum lässt sich deshalb nicht allein durch
eine Browsergruppe oder ein zusätzliches JSON-Feld nachrüsten.

## Fachliches Ziel

Eine Zelle erhält einen gemeinsamen Innenraum und eine Membran zum Außenraum.
Mehrere Prozessorte gehören demselben Innenraum an. Ein Produzent gibt Stoff in
diesen Raum ab, ohne einen Sensor als Empfänger zu nennen. Ein Sensor misst die
Konzentration an seinem Ort beziehungsweise in seinem Messvolumen. Ein Exporter
überführt Stoff über die Membran in einen Außenraum. Dadurch sinkt die Menge innen;
außen wird sie hinzugebucht. Eine Abbauquelle wird gesondert bilanziert.

| Begriff | Bedeutung im vorgeschlagenen Modell |
| --- | --- |
| Raum / Domain | Physikalischer Bereich mit zugänglichem Volumen; etwa Cytosol, ER-Lumen oder Außenraum |
| Prozessort | PN-/L-gesteuerter Produzent, Sensor oder Transportapparat innerhalb einer Domain |
| Membran | Grenzfläche zwischen zwei Domains; pro Stoff gesperrt, permeabel oder aktiv transportierend |
| Stoffpool / Feld | Gemeinsame Stoffmenge pro Domain oder pro räumlicher Gitterzelle |
| Sensor | Liest eine definierte Konzentration mit Einheit und Messbereich; separate An-/Ausschwellen möglich |

Die bisherige Bezeichnung `compartment` vermischt Standort und Mengenbesitz. Eine
versionierte Erweiterung sollte diese Rollen explizit trennen. Organellen erhalten
eigene Innenräume, falls eine eigene Membran/Bilanz gebraucht wird. Eine Gruppe
existierender Standorte wird nicht automatisch zu einem physikalischen Zellvolumen;
überlappende Volumina und eingeschlossene Organellen dürfen nicht doppelt zählen.

```mermaid
flowchart TD
  subgraph cell["Zelle mit Membran"]
    P["Produzent"] --> F["Gemeinsamer Stoffraum"]
    F --> S["Konzentrationssensor"]
    S -. "regelt" .-> P
    F --> E["Membranexport"]
  end
  E --> A["Außenraum"]
```

Bei tierischen Zellen ist die äußere Grenze eine Zellmembran. Beim Insulinbeispiel
ist Glukose ein zentraler Auslöser der Sekretion; es ist kein einfacher Regler für
eine gewünschte Insulinkonzentration im Cytosol. Der sekretorische Weg umfasst ER,
Golgi und sekretorische Granula; die Abgabe nach außen erfolgt durch Exocytose.
Ein solcher Weg dient in `secretory` als vereinfachtes, ausdrücklich nicht kalibriertes
Modell. `shared` liefert den generischen Produktions-/Exportregler als ersten
Funktionstest. [S5]

## Konzentrationen und Geschwindigkeit

Für ein gut durchmischtes Volumen gilt zunächst `c = N / V`, etwa in Molekülen/µm³.
Zur Umrechnung: `1 µM = 602,214076 Moleküle/µm³`; also
`c_µM = N / (602,214076 * V_µm³)`. Einheit, zugängliches Volumen und Sensorschwelle
müssen Teil des Modellvertrags sein. Freie, gebundene und transportierte Mengen
dürfen nicht ungeprüft zu einer verfügbaren Konzentration addiert werden.

Ein globaler Mittelwert enthält keine Gradienten. Für lokale Unterschiede verwendet
v2 ein Stofffeld `c(x,y,z,t)`. Ein Finite-Volumen-Verfahren entwickelt
Diffusion, Produktion, Verbrauch und Membranflüsse pro Gitterzelle. Stoffaustausch
wird auf beiden Seiten einer Fläche mit entgegengesetztem Vorzeichen verbucht.
An undurchlässigen Flächen gilt Nullfluss; aktive Ausfuhr ist ein eigener Prozess.

**Umgesetzter Ansatz für Leistung:** zunächst wenige gut durchmischte Domains, dann ein
regelmäßiges Feldgitter. Bei hohen Molekülzahlen ist die Arbeit eines Feldlösers an
Gitterzellen/Stoffe statt an jedes Molekül gebunden. Das ist eine begründete
Optimierungsidee; die lokalen [Messungen](PERFORMANCE.md) vergleichen eigene Modelle,
keine externen Engines. Seltene Moleküle,
räumliche Fluktuationen und Kontaktreaktionen können eine Teilchenmethode erfordern.
Ein späterer Hybrid muss Stoffbesitz und Übergaben ausdrücklich bilanzieren.

## Vorhandene Software und übernehmbare Ideen

| Kandidat | Dokumentierte Fähigkeiten | Rolle für SimCell |
| --- | --- | --- |
| VCell | Volumen-/Membranmodelle, Konzentrationen, räumliche Solver; Ergebnisansicht mit Stoffwahl, Schnittebenen, Farbskala und Messregionen [S1, S2] | Fachliche Referenz und Vorbild für die Konzentrationsansicht; kein beschlossener Austausch des Kerns |
| MCell / CellBlender | Räumliche molekulare Reaktions-Diffusionssimulation und Geometrie-/Molekülansicht in Blender [S3] | Vorbild für Membran- und Teilchenansichten, Referenz für mikroskopische Beispiele |
| Smoldyn | Einzelmoleküle, Oberflächen, Membraninteraktionen und partielle Permeabilität; C/C++-Schnittstelle [S4] | Kandidat für einen nativen Teilchenadapter und quantitative Vergleichsfälle |
| BioFVM | C++-Finite-Volumen-Löser für Freisetzung, Aufnahme, Diffusion und Abbau mehrerer Substrate; OpenMP [S6] | Kandidat für ein Feld-Backend und Vergleich gegen einen kleinen konservativen Referenzlöser |

BioFVM ist als Kandidat für Stofffelder interessant. Beliebige intrazelluläre
Membranen, unsere PN-/L-Barrieren und vollständige Replay-/Checkpoint-Semantik sind
damit nicht automatisch abgedeckt. Das muss am konkreten Adapter geprüft werden.
Bei Smoldyn unterscheidet die Projektseite LGPL-Kern und GPL-Pythonbindungen;
für eine Einbindung sind Version und tatsächlich verwendete Teile festzuhalten. [S4]

Es wurde auch für den v2-Ausbau **kein** externer Solver installiert oder vergleichend
gemessen. Die bestehenden C++-Messwerte sind kein fairer Vergleich mit diesen
Werkzeugen. Erst gleiche Geometrie, Randbedingungen, Reaktionen, Fehlergrenzen und
Ausgaben machen Laufzeiten vergleichbar.

## Darstellung auf Basis der bestehenden Oberfläche

Das Layout mit dunkler Raumansicht, Zustandsliste, Steuerung und Verlauf bleibt.
Der Ausbau liefert die ersten vier folgenden Ergänzungen. Eine frei aufgezeichnete
Einzelteilchentrajektorie bleibt eine optionale spätere Ergänzung:

1. Membranen als erkennbare Konturen; Organellen im Innenraum, Außenraum beschriftet.
2. Stoffauswahl und halbtransparente Konzentrationskarte mit beschrifteter Farbskala
   und Einheit. Für einen gut durchmischten Raum nur einheitliche Färbung und Wert,
   keine erfundenen Gradienten. Das bildet die Auflösung des Kernmodells ab.
3. Sensoren mit aktuellem Wert und Schwellenanzeige; Markierung, wenn ein Regler sperrt.
4. Membranflüsse als Pfeile mit Molekülen/s; innen/außen und kumulierter Export als Kurve.
5. Optional einzelne Teilchen und ausgewählte Trajektorien. Viele Teilchen dürfen
   die Konzentrationskarte nicht verdecken; sichtbare Stichproben klar kennzeichnen.

VCells Stoff-/Zeitauswahl, Farbskala, ROI-Messwerte und Schnittebenen sind konkrete
Vorbilder. [S2] Die bestehende Punktdarstellung bleibt für Transportdiagnose nützlich.
Für Vergleiche wird die Farbskala fixiert; eine automatische Skala muss sichtbar
gekennzeichnet sein. Eine 2D-Projektion ist von einer echten Schnittebene zu trennen.

## Kleine, überprüfbare Ausbaustufen

Stufen A und B sowie das Feld-/Vesikelbeispiel aus C sind umgesetzt. Die optionale
Einzelmolekül-/Hybridkopplung aus C bleibt ausdrücklich außerhalb von PR #45.

| Stufe | Ergebnis | Wesentliche Abnahme |
| --- | --- | --- |
| A · gemeinsame Pools | Eine Zelle, Cytosol und Außenraum mit Volumina; unabhängige Produzenten/Sensoren; bilanzierter Export, Konzentrationsschwelle | Zwei Produzenten erreichen denselben Sensor ohne Direktverbindung; Volumenverdopplung halbiert c bei gleichem N; Export erhält Innen+Außen; gleiche Wiederholung/Checkpoint-Fortsetzung |
| B · räumliches Feld | Gitter, lokale Messbereiche, Diffusionskoeffizienten, selektive Membranflüsse | Keine Leckage an Nullflussflächen; analytischer Misch-/Diffusionsfall; keine negativen Mengen; Gitter-/Zeitschritt-Konvergenz und definierte Stoffbilanztoleranz |
| C · sekretorischer Weg | ER-/Golgi-/Granula-/Außenraum als vereinfachtes Beispiel; optionale Einzelmolekül-/Hybridfälle | Produktion, Verarbeitung, Speicherung und Ausfuhr getrennt nachvollziehbar; Eingangsreiz/Schwellen funktionieren; klarer Modellzweck statt behaupteter biologischer Kalibrierung |

Alle Stufen bleiben im eigenständigen C++-Kern. Konzentrationssensoren lesen an
definierten PN-/L-Zeitgrenzen; neue Felder werden erst an der vereinbarten Barriere
sichtbar. Mengen, Volumina, Einheiten, numerische Auflösung, Restmengen bei
diskretem Flux, Solverzustand und ggf. Zufallsströme gehören in Checkpoints.
Bei kontinuierlichen Feldern werden Genauigkeit und Wiederholbarkeit im
aufgezeichneten Ausführungsprofil getrennt geprüft; allgemeine Bitgleichheit über
beliebige Threadzahlen wird nicht vorausgesetzt.

Vor einer Bibliotheksentscheidung: denselben Produktions-/Exportfall gut
durchmischt und räumlich ausführen, anschließend Auflösung/Teilchenzahl und
Ausgabetakt getrennt erhöhen. Kernzeit, Speicher, Kopplungskosten und Bilanz-/
Konvergenzfehler gemeinsam messen. Das Web zeigt native Felder; RabbitMQ bleibt
außerhalb des einzelnen Diffusionsschritts. Binäre/gedrosselte Feld-Snapshots sind
für große Ergebnisse ein eigener Ausbau.

## Quellen

Primärdokumentation der Projekte und fachliche Referenz; geprüft am 01.12.2026.

- [S1 · VCell capabilities](https://vcell.org/why-vcell-2)
- [S2 · VCell spatial results viewer](https://vcell.org/webstart/Beta/user_docs/VCell_Help/topics/ch_3/BioModelApplications/Simulations/Results/Spatial/SpatialSimResultsOverview.html)
- [S3 · MCell / CellBlender overview](https://mcell.org/mcell4_documentation/sim_env_overview.html)
- [S4 · Smoldyn features](https://www.smoldyn.org/about1.html), [C/C++ API und Lizenzen](https://www.smoldyn.org/download.html)
- [S5 · Endotext: Insulin biosynthesis, secretion, structure and structure-activity relationships](https://www.endotext.org/wp-content/uploads/pdfs/insulin-biosynthesis-secretion-structure-and-structure-activity.pdf)
- [S6 · Ghaffarizadeh, Friedman, Macklin: BioFVM, Bioinformatics 2016, DOI 10.1093/bioinformatics/btv730](https://academic.oup.com/bioinformatics/article/32/8/1256/1744374), [Projektquellen](https://github.com/MathCancer/PhysiCell/tree/master/BioFVM)
