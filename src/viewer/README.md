# SimCell-Anzeige und Live-Steuerung

Standard seit 01.12.2026: `python3 tools/run_demo.py` startet einen dauerhaften C++-Prozess. **Start/Pause/Stop/Neu** und die Zeitleiste steuern dessen Zustand; **Simulation bearbeiten** erlaubt pausierte Mengenänderungen und einen nativen Modell-JSON-Editor. [Anleitung und Beispiele](../../docs/LIVE_CONTROL.md).

Im Dropdown lassen sich **einfach**, **mittel** und **komplex** auswählen. Der Wechsel
pausiert und lädt das ausgewählte Modell über die bestehende native Validierung bei
Tick 0. `--example medium` bzw. `--example complex` wählt das Startmodell im Runner.
Ein Klick auf einen Knoten oder einen per Tastatur erreichbaren Listeneintrag öffnet
einen Dialog: freie Mengen ohne Reset, Modellparameter mit Reset. Beim Schließen
bleibt die Simulation angehalten. [Versuchsanleitung und Messwerte](../../docs/EXPERIMENTS.md).

Die Eingabefelder ändern bestehende Mengenpools, Reaktionszeiten, PN-/L-Hemmschwellen,
Position, Volumenmetadaten und ausgehende Transportwege. Neue Kanten/Regeln bleiben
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

Diffusion findet derzeit im globalen reflektierenden 3D-Quader statt. Ein Molekül
behält sein vorgegebenes Ziel und kann lange weit von den Kreisen entfernt sein.
Die Verbindungslinie ist keine Führungsschiene; die Kreisgröße ist grafisch.
Die Ansicht zeigt x/y, die Zielaufnahme verwendet auch z. Ein nicht mehr vorhandenes
Paket wird als im angezeigten Zustand nicht unterwegs bezeichnet; bei Zeitsprüngen
ist daraus allein keine Ankunft abzuleiten. Modellwechsel/Reset löschen die Auswahl.

Die Info funktioniert live und offline, pausiert den Kern nicht und sendet keine
Steuerbefehle. Höchstens 25 passende Pakete erscheinen in der Liste, 2000 in der
Grafik; Bilanz und Gesamtzahlen verwenden alle. Für einen festen Zustand vorher
pausieren. Gemeinsame Konzentrationsfelder und Zellmembranen sind als
[nächster Kern-Ausbau recherchiert](../../docs/SPATIAL_CONCENTRATIONS.md).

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
werden höchstens 2000 Teilchen gezeichnet; eine Kürzung wird angezeigt. Größere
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
Fünf weitere Live-Browserfälle prüfen Modellauswahl, aktuelle/anfängliche Mengen,
Reaktionen/Hemmschwellen/Transport, veraltete Dialoge und mobile Knotenauswahl.
Zwei weitere Live-Fälle und ein Offline-Fall prüfen die Simulationserklärung,
Transportauswahl und unveränderte native Zustände (insgesamt 14 Live-/7 Offline-Fälle).
Vier neue Node-Fälle prüfen Paket-/Molekülzählung, 3D-Inspektion und Filtergrenzen.
Live-Anzeigebilder können ausgelassen werden; die fachliche Historie führt der Kern.
Remote-WebSocket-Abonnements und RabbitMQ bleiben weiterer Ausbau.
