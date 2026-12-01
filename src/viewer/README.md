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
Live-Anzeigebilder können ausgelassen werden; die fachliche Historie führt der Kern.
Remote-WebSocket-Abonnements und RabbitMQ bleiben weiterer Ausbau.
