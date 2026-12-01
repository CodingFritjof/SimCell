# Kontinuierlicher nativer Lauf

Vertrag für den Ausbau von #15/#20/#23, 01.12.2026.

Der C++-Prozess besitzt Runtime, Simulationsuhr und Laufzustand. Ein lokales Python-
Gateway übersetzt HTTP-Befehle in das native JSON-Zeilenprotokoll und liefert die
letzten Zustandsbilder. Start startet den nativen Lauf. Pause friert ihn ein; Stop
beendet den aktuellen Laufmodus und erhält Zustand und Historie. Zurücksetzen stellt
den Anfangszustand her. Browserabfragen treiben keine Simulationsschritte an.

Zurückspulen pausiert und stellt den echten Kernzustand aus einem vollständigen
Checkpoint plus deterministischer Wiederholung wieder her. Laufzeit-Eingaben werden
mit Tick und Reihenfolge protokolliert. Fortsetzen oder Ändern nach dem Zurückspulen
verwirft die bisherige Zukunft und eröffnet eine neue Fortsetzung. Die aufbewahrte
Historie wird nach Tickfenster und Speicherbudget begrenzt; ältere Zeitpunkte sind
ausdrücklich nicht mehr anwählbar. Exporte und Langzeit-Recording bleiben getrennt.

Mengen lassen sich im pausierten Zustand ändern. Das ist eine bilanzierte externe
Ein-/Ausgabe, keine unprotokollierte Manipulation. Der Modell-JSON-Editor nimmt ein
validiertes Modell an und setzt den Lauf zurück. Ungültige Eingaben verändern weder
Modell noch vorhandene Zukunft. Ein grafischer Petri-Netz-Editor ist ein weiterer Ausbau.

Beobachtungsbilder besitzen einen einzelnen überschreibbaren Ausgabeplatz; langsame
Leser erhalten aktuelle Bilder. Verlässliche Befehlsantworten laufen separat. Eine
blockierte Beobachtung darf den nativen Fortschritt nicht blockieren. Das Gateway
bindet nur an die lokale Loopback-Adresse und akzeptiert Steuerung über denselben
Ursprung. Kein Simulationsschritt läuft in Python oder JavaScript.

Abnahmefälle: eigenständiger Fortschritt ohne Browserabfrage, Start/Pause/Stop/Reset,
echte Rückspulung und gleiche Fortsetzung einschließlich Zufall/Transport, Eingabe-
Replay ohne doppelte Zugabe, neue Fortsetzung nach Bearbeitung, Modellvalidierung,
begrenzte Historie, langsamer Observer sowie End-to-End-Browsersteuerung.
