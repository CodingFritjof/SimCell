# SimCell-Anzeige und Live-Steuerung

Standard seit 01.12.2026: `python3 tools/run_demo.py` startet einen dauerhaften C++-Prozess. **Start/Pause/Stop/Neu** und die Zeitleiste steuern dessen Zustand; **Simulation bearbeiten** erlaubt pausierte Mengenänderungen und einen nativen Modell-JSON-Editor. [Anleitung und Beispiele](../../docs/LIVE_CONTROL.md).

Im Dropdown lassen sich **einfach**, **mittel**, **komplex**, **gemeinsamer Raum**,
**räumliches Feld** und **sekretorischer Weg** auswählen. Der Wechsel
pausiert und lädt das ausgewählte Modell über die bestehende native Validierung bei
Tick 0. `--example medium` bzw. `--example complex` wählt das Startmodell im Runner.
Ein Klick auf einen Knoten oder einen per Tastatur erreichbaren Listeneintrag öffnet
einen Dialog: freie Mengen ohne Reset, Modellparameter mit Reset. Beim Schließen
bleibt die Simulation angehalten. [Versuchsanleitung und Messwerte](../../docs/EXPERIMENTS.md).

Die Eingabefelder ändern bestehende Mengenpools, Reaktionszeiten, PN-/L-Hemmschwellen,
Position und ausgehende Transportwege. V2 ergänzt aktuelle Konzentrationen,
Anfangsmengen, Raumgeometrie, Mischung, Gitter, D und Membran-P. Physikalisches Volumen
wird aus der Geometrie abgeleitet; v1 hat weiterhin Volumenmetadaten. Neue Kanten/Regeln bleiben
im JSON-Editor. Geänderte Modellparameter erscheinen als **Eigene Einstellungen**;
das aktive Modell ist herunterladbar. Mengenänderungen ändern die Modelldefinition
nicht. Neue Modellparameter gelten für alle späteren Schritte ab dem neuen Anfang.

## Die Punkte und den Lauf verstehen

**Was sind die Punkte?** unter der Grafik öffnet **Was passiert in dieser Simulation?**.
Der aufklappbare Bereich zeigt freie, reagierende und reisende Molekülzahlen je Stoff,
Reaktionsstarts, offene Reaktionen und aktive L-Module. Ein Punkt auf gerichteter
Route kann mehrere Moleküle tragen; bei Diffusion repräsentiert er ein Molekül.
Ein Klick auf einen Punkt oder die gefilterte Paketliste zeigt ID, Stoff, Menge,
Herkunft/Ziel, Position x/y/z, Reisealter und Ankunfts-/Diffusionsparameter.

V1-Diffusion findet im globalen reflektierenden 3D-Quader statt. Ein Molekül
behält sein vorgegebenes Ziel und kann lange weit von den Kreisen entfernt sein.
Die Verbindungslinie ist keine Führungsschiene; die Kreisgröße ist grafisch.
Die Ansicht zeigt x/y, die Zielaufnahme verwendet auch z. Ein nicht mehr vorhandenes
Paket wird als im angezeigten Zustand nicht unterwegs bezeichnet; bei Zeitsprüngen
ist daraus allein keine Ankunft abzuleiten. Modellwechsel/Reset löschen die Auswahl.

Die Info funktioniert live und offline, pausiert den Kern nicht und sendet keine
Steuerbefehle. Höchstens 25 passende Pakete erscheinen in der Liste, 2000 in der
Grafik; Bilanz und Gesamtzahlen verwenden alle. Für einen festen Zustand vorher
pausieren. V2 liefert [gemeinsame Konzentrationsfelder und Zellmembranen](../../docs/CONCENTRATION_KERNEL.md).

## Konzentrationsansicht v2

```sh
python3 tools/run_demo.py --example spatial
```

Stoffwahl, echte z-Schnitte und eine feste oder kenntlich automatische Skala steuern
die Farbkarte. Gemischte Räume sind gleichmäßig gefärbt; räumliche zeigen native
Voxelwerte. Prozessorte/Pakete werden im gewählten Schnitt dargestellt. Ihre Liste
bleibt vollständig. **Stoffräume, Sensoren & Membranen** zeigt freie Feldmengen,
zugängliche Volumina, Domainmittel, native Schwellenentscheidungen und Membranflüsse.
Der Verlauf kann zwischen Domainkonzentrationen und kumuliertem Nettoexport wechseln.
Membranraten sind Mittel zwischen empfangenen Bildern, Pfeile symbolisieren den
Nettofluss; lokale Flussdichten werden damit nicht behauptet.

Der Dialog unterscheidet aktuelle Konzentrationsänderung ohne Reset von
Modellparametern mit Reset. Ungültige Geometrie erhält den alten Zustand. In gemischten
Räumen ändert eine Dosis den gemeinsamen Pool, in räumlichen den lokalen Voxel.
Der native Kern quantisiert, bucht und protokolliert die Dosen. Reaktionen, Diffusion
und Sensorentscheidungen laufen vollständig in C++.

## Offline-Wiedergabe

Die Anzeige beobachtet eine native Aufzeichnung (`simcell.run.v1`). JavaScript
führt keine Petri-Netz-Reaktionen, L-Produktionen, Zufallsziehung oder Transportrechnung
aus. Zwischen zwei aufgezeichneten Positionen wird bei der Wiedergabe nur grafisch
interpoliert; Mengen, Module und Zeitangaben bleiben die zuletzt erreichte native Grenze.

```sh
python3 tools/run_demo.py --offline
```

Der Runner baut die CLI, berechnet das Modell und legt Lauf, Checkpoint und Anzeige
unter `build/demo` ab. Danach dient ein an `127.0.0.1` gebundener HTTP-Server nur der
Anzeige. Sein Beenden verändert kein Simulationsergebnis.

Für die mitgelieferte, vom Kern berechnete 60-Sekunden-Aufzeichnung genügt auch:

```sh
python3 -m http.server 8080 --bind 127.0.0.1 --directory src/viewer
```

Unter `http://127.0.0.1:8080` stehen Abspielen/Pause, vorheriger/nächster Zustand,
Neustart, Tempo, Zeitleiste und JSON-Import zur Verfügung. Die 2D-Projektion zeigt
die nativen x/y-Koordinaten; z bleibt im Ergebnis erhalten. Ein Punkt ist beim
gerichteten Transport ein Mengenpaket, bei Diffusion ein Molekül. Die Liste zeigt
freie Mengen und L-Modultypen; die Kurve zeigt freie Mengen pro Spezies über die
gesamte aufgezeichnete Zeit. Laufdaten sind unter einem aufklappbaren Bereich verborgen.

Der kleine Viewer begrenzt Importe auf 20 MB, 5000 Zustandsbilder, 16 Kompartimente,
16 Spezies, 256 Places und insgesamt je 500000 Teilchen-/Moduleinträge. Pro Bild
werden höchstens 2000 Teilchen gezeichnet; eine Kürzung wird angezeigt. V2 begrenzt
zusätzlich Feld-/Restflusseinträge auf insgesamt 2 Millionen je Import. Der Livepuffer
zählt diese in sein Budget von 200000 Entitätseinträgen mit, behält aber mindestens
ein Bild; maximal 1201 Bilder. Diese Grenzen betreffen die Anzeige. Größere
Experimente können mit `--sample-every` seltener abgetastet werden.
Ungültige Importe zeigen eine Fehlermeldung und lassen den bestehenden Lauf erhalten.
Alle Modelltexte werden als Text ausgegeben; es gibt keine externen CDN-Abhängigkeiten.

## Prüfung

```sh
node --test tests/viewer/*.test.mjs
python3 -m pip install playwright==1.62.0
python3 -m playwright install chromium
python3 tests/viewer/test_browser.py --screenshots test-results/viewer
python3 tests/viewer/test_live_browser.py build/native/simcell --screenshots test-results/viewer
```

Die Browserprüfung testet angezeigte native Werte, Einzelschritt, Zeitwahl,
Ende/Pause, dateibasierten Import, unveränderte Netzwerkzugriffe beim Abspielen
sowie Desktop- und Mobilansicht. Die Live-Prüfung steuert zusätzlich den tatsächlichen
Kern, spult ihn zurück, ändert Mengen/Modelle und prüft das Fortlaufen ohne Browser.
Insgesamt prüfen 19 Live-/8 Offline-Browserfälle auch Modellauswahl, Dosierung,
Geometrie/Mischung, Schwellen/D/P, Rewind, Simulationserklärung, echte z-Schnitte
und unveränderte Zustände beim reinen Anzeigen. 19 Node-Fälle prüfen v1/v2-Verträge,
exakte Quantenbilanzen, Einheiten, Parameterauswahl und Paketinspektion.
Live-Anzeigebilder können ausgelassen werden; die fachliche Historie führt der Kern.
Remote-WebSocket-Abonnements und RabbitMQ bleiben weiterer Ausbau.
