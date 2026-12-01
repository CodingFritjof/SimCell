# ADR 0004: Oberfläche steuert einen autonomen nativen Prozess

Datum: 01.12.2026. Status: Implementierung in PR #28 zur Abnahme.

## Anlass

Nach der ersten Anzeige berechneter Läufe verlangt der Benutzer Start, Stop und
Zurückspulen über die Oberfläche sowie eine Möglichkeit, Komponenten zu bearbeiten.
Der Kern soll dabei eigenständig und kontinuierlich arbeiten.

## Entscheidung

Eine native Owner-Schleife besitzt den gesamten Laufzustand und treibt die Simulation
mit einer monotonen Wandzeit-Pacer-Uhr voran. Die fachliche Uhr bleibt die vorhandene
Ganzzahl-Tickuhr. Steuerbefehle werden zwischen Schritten verarbeitet. Kein HTTP-
Request und kein Browserframe ruft selbst Simulationsberechnungen auf.

Ein lokales Python-Gateway überträgt JSON-Zeilen an den C++-Prozess und beobachtet
seine Ausgaben. Es benötigt keine zusätzlichen Python-Pakete. Zwei native I/O-Threads
trennen Befehlslesen und Ausgabe von der Owner-Schleife; Observerbilder dürfen veralten
und werden in einem einzigen Platz ersetzt. Befehlsantworten bleiben separat geordnet.

Zurückspulen stellt den echten Runtime-Zustand aus Checkpoints und Eingabejournal
wieder her. Ohne Bearbeitung erfolgt dieselbe Fortsetzung einschließlich früherer
Eingaben. Neue Bearbeitung nach dem Zurückspulen verwirft die alte Zukunft. Eine
Generation kennzeichnet diese neue Fortsetzung, ein Gateway-Identifier eine neue
Prozessanbindung. Serialnummern verhindern das Anzeigen älterer Antworten.

Ein JSON-Editor überträgt unveränderten Modelltext an die native Validierung. Er
ersetzt das Modell erst nach Erfolg und setzt dann den Lauf zurück. Mengenänderungen
sind im pausierten Zustand bilanzierte Eingaben an einer Tickgrenze.

## Folgen und Grenzen

Die bisherige CLI und der Offline-Observer bleiben nutzbar. Neue Tests prüfen reale
native Ausführung, blockierte Ausgabe, Rückspulung samt Zufallszuständen, Eingaben,
Speicherdruck und echte Oberflächensteuerung. Die Laufhistorie bleibt begrenzt und
flüchtig. Dauerhaftes Sitzungsarchiv, öffentliche/entfernte Bereitstellung, RabbitMQ,
grafischer Netzeditor und dynamische ganze Netzinstanzen sind weitere Arbeiten.

Die Vorgabe „Web nur Anzeige“ wird entsprechend dem neuen Benutzerauftrag um eine
Steueroberfläche ergänzt. Rechenlogik und Simulationszeit bleiben vollständig nativ.
Details und Bedienung: [LIVE_CONTROL.md](../LIVE_CONTROL.md).
