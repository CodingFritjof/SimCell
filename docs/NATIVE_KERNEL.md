# Nativer Simulationskern v1

Implementierungsstand und verbindliche Semantik für #14–#20; Anzeige zu #23.

## Ausführungsprofil

`discrete-ticks-v1`: nichtnegative ganzzahlige Molekülzahlen, feste ganzzahlige Ticks,
explizite Reaktionsverzögerungen und gerichteter Transport. Ein Tick entspricht
`tick_seconds` Sekunden. Verzögerung und Feuerabstand sind mindestens ein Tick.
Keine Nullzeitschleifen, kein kontinuierlicher oder SSA-Reaktionssolver.

Alle Definitionen werden beim Laden nach stabilen IDs sortiert. Übergänge werden
nach Priorität (kleinste Zahl zuerst), dann ID ausgewertet. Geteilte, unveränderliche
Modelltabellen und getrennte Laufzustände erlauben unabhängige Wiederholungen.

## Zeitgrenze t → t+1

1. Petri-Freigaben und L-Produktionen lesen Markierung und Module bei t.
2. Übergänge reservieren Ressourcen in stabiler Reihenfolge. Lese-/Inhibitorkanten
   lesen weiterhin den alten Zustand; Verbrauch darf verfügbare Mengen nicht überschreiten.
3. Reaktionen werden mit Fälligkeit t + Verzögerung eingereiht.
4. Bereits reisende Teilchen bewegen sich bis t+1. Ankünfte und fällige Reaktionen
   werden an dieser Grenze übernommen. Neue Produkte können frühestens im nächsten
   Intervall weitere Reaktionen auslösen.
5. Die neue L-Generation wird sichtbar. Bei mehreren Nachfolgern behält der erste
   die Eltern-ID, weitere erhalten monoton neue IDs. Entfernte IDs werden nicht wiederverwendet.

Eine Ableitung kann mehrere oder keine Nachfolger erzeugen. `age` und `value`
sind ganzzahlige Parameter; Regeln haben explizite Prioritäten und Mengenbedingungen.
Kompartimente bleiben in v1 statisch. Neue L-Module erzeugen noch keine neuen Netze.

## Mengen und Raum

Freie, reagierende und reisende Mengen sind getrennte Pools. Je Spezies gilt:

`frei + reagierend + unterwegs = initial + produziert + externe Eingänge − verbraucht − externe Ausgänge`.

Reaktionsquellen und Senken sind explizit bilanziert. Transport erzeugt oder vernichtet
keine Moleküle. Reaktionsprodukte mit Route beginnen erst nach Reaktionsabschluss
zu reisen. Gerichtete Reisezeit ist `max(1, ceil(Weg / Geschwindigkeit / tick_seconds))`.

Optionales Profil `brownian-pcg32-v1` ergänzt unabhängige 3D-Schritte mit
`sigma = sqrt(2 D dt)`, PCG32 pro stabiler Teilchen-ID und Box-Muller-Normalzahlen.
Es verwendet reflektierende Quadergrenzen und Aufnahme am Kugelziel an Tickgrenzen.
Diese endliche Abtastung ist keine exakte kontinuierliche Absorptionssimulation.
Zufallsergebnisse sind innerhalb des aufgezeichneten Compiler-/Plattformprofils exakt
wiederholbar; `log`, `cos`, `sqrt` erlauben kein allgemeines Bitgleichheitsversprechen.

## Lieferumfang und Abgrenzung

Dieser Branch baut den lokalen, seriellen Kern, vollständige Fortsetzung und eine
Anzeige aufgezeichneter Läufe. RabbitMQ-Worker (#22), Live-Gateway mit Rückstau (#23),
allgemeine dynamische Netzinstanzen (#17), räumlicher Nachbarschaftsindex (#19),
externe Solver (#21) und parallele Ausführung (#24) bleiben getrennte Ausbauschritte.
Die Anzeige spielt ausschließlich native Zustandsbilder ab.

Build, Modellformat, Tests und konkrete Ticketabdeckung werden mit der ausführbaren
Implementierung ergänzt. Die C#-Vergleichsgrundlage bleibt als eigener Prüfpfad erhalten.
