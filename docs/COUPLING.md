# Semantik und bidirektionale Kopplung

Stand: 26.11.2026 | Vorschlag für den ersten Kern

Die ausführbare diskrete v1-Semantik (30.11.2026) konkretisiert diesen Entwurf in
[NATIVE_KERNEL.md](NATIVE_KERNEL.md): ganzzahlige Zeitgrenzen, eingefrorene Freigaben,
reservierte Reaktionsmengen und explizite Transportankünfte.

## 1. Verbindliche Begriffe

Eine Modellklasse und ihre Ausführungssemantik müssen vor jeder Leistungsmessung feststehen. Ein qualitatives Petri-Netz, ein zeitbehaftetes Netz, eine exakte stochastische Simulation und ein kontinuierliches Reaktionsmodell können nicht allein anhand von „Schritten pro Sekunde“ verglichen werden.

Version 1 beginnt mit einem eingeschränkten Netz aus nichtnegativen diskreten Mengen, gewichteten Verbrauchs-/Produktionskanten, optionalen Lese-/Inhibitorkanten und explizit angegebenen Verzögerungen. Konflikte um dieselben Ressourcen werden durch einen definierten Scheduler aufgelöst. Sofortige Übergänge benötigen eine Begrenzung oder eine Prüfung auf Zyklen ohne Zeitfortschritt.

Stochastische massenwirkungsbasierte Reaktionen und kontinuierliche Flüsse sind spätere Solverprofile. Dabei werden propensity/rate, Molekülzahl, Konzentration und Kompartimentvolumen ausdrücklich unterschieden. Eine beliebige Gleitkommamarkierung macht ein diskretes Netz noch nicht zu einem korrekt integrierten hybriden Modell.

## 2. Modell der Wechselwirkung

Das L-System besteht aus typisierten Modulen mit stabilen Entitäts-IDs und Parametern. Beispielsweise kann ein Modul ein Kompartiment, ein Transportsegment oder ein strukturelles Element bezeichnen. Nicht jedes Molekül muss als eigenes L-Symbol modelliert werden.

Petri-Netze beeinflussen das L-System: Eine lokale Produktionsmenge kann Wachstum, Verzweigung, Transportfreigabe oder eine Änderung der Membraneigenschaften auslösen. Das L-System beeinflusst die Netze: Neue Strukturen erzeugen neue Netzinstanzen; Geometrie, Kontakt oder Volumen verändern Eingänge und Reaktionsbedingungen.

Mengen dürfen nicht gleichzeitig als frei verfügbare lokale Markierung und als bereits ausgesandte Teilchen gezählt werden. Beim Export wird aus dem Quellpool abgebucht und in einen Transportpool übertragen. Bei Aufnahme wird aus diesem Pool in den Zielpool übertragen. Produktion und Abbau bleiben explizite Quellen und Senken.

## 3. Gemeinsame Simulationszeit

Ein äußeres Kopplungsintervall wird festgelegt. Innerhalb dieses Intervalls darf ein Reaktionssolver eigene Unterteilungen oder Ereigniszeiten verwenden. Reaktion, Transport und L-System lesen definierte Eingaben; nach einer Barriere werden Änderungen kontrolliert übernommen. Das Intervall ist eine numerische Modellentscheidung und wird durch Verkleinerung auf Konvergenz geprüft.

Für den ersten diskreten Prototyp ist folgende phasenweise Semantik einfach prüfbar:

1. Zustand bei Zeit `t` und alle bis dahin gültigen Eingänge festhalten.
2. Lokale Netze und L-System-Regeln gegen ihre jeweils eingefrorenen Eingaben auswerten.
3. Verbrauch, Produktion und Strukturänderungen als Änderungen sammeln.
4. Konflikte auflösen, Transport bis `t + dt` ausführen und Ankünfte verbuchen.
5. Änderungen übernehmen, nächste Eingaben erzeugen und Zeit auf `t + dt` setzen.

Damit werden bestimmte Rückwirkungen frühestens im folgenden Kopplungsintervall wirksam. Das ist eine bewusst gewählte Näherung. Bei kontinuierlichen/stochastischen Modellen muss die Kopplung separat auf Genauigkeit geprüft werden; die obige Reihenfolge ist kein universell exakter Hybrid-Solver. Falls Ankunftszeiten zwischen Barrieren entscheidend sind, werden sie als Ereignisse in den Scheduler aufgenommen.

## 4. Parallele Ableitung des L-Systems

Alle Produktionen einer Generation lesen den alten Modulzustand. Nachfolger werden in einen zweiten Puffer geschrieben. Bei variabler Nachfolgerzahl kann ein erster Durchlauf die Ausgabelängen bestimmen, ein Präfixsummenlauf die Schreibbereiche zuordnen und ein weiterer Durchlauf die Ergebnisse ausgeben. So kollidieren parallele Schreibzugriffe nicht.

Version 1 verwendet kontextfreie parametrische Regeln mit festen, ausdrücklich dokumentierten externen Eingängen. Kontextabhängigkeit, geklammerte Verzweigungen, Regelprioritäten und stochastische Produktionen sind Erweiterungen mit eigenen Tests. Eine L-System-Generation ist nicht automatisch eine physikalische Zeiteinheit; ihre Zuordnung wird im Modell definiert.

Topologieänderungen werden erst an einer Barriere sichtbar. Neue Entitäten erhalten neue IDs; entfernte IDs werden innerhalb eines Laufs nicht sofort wiederverwendet. Netzinstanzen, Abhängigkeiten und räumlicher Index werden vor dem nächsten Intervall konsistent aktualisiert.

## 5. Algorithmen und Optimierung

Petri-Netze: Vorbereitete Kantenlisten und Place-to-Transition-Abhängigkeiten erlauben, nach Änderungen nur betroffene Übergänge neu zu prüfen. Ein aktiver Arbeitssatz ist bei dünner Aktivität vielversprechend; dichte Netze oder häufige Strukturänderungen können einen anderen Ansatz erfordern.

L-System: Numerische Modul-IDs und vorbereitete Regelzuordnung begrenzen Suche und dynamische Auswertung. Für lange, gleichartige Modulfolgen sind SIMD oder GPU-Ausführung Kandidaten. Bei kleinen oder stark verzweigten Modellen können Transfer und Vorbereitung den Vorteil aufbrauchen. Diese Aussagen sind zu prüfende Optimierungshypothesen.

Raum: Ein räumlicher Index begrenzt Nachbarschaftssuche. Brownsche Bewegung benötigt einen definierten Diffusionskoeffizienten, Zeitschritt und passende Randbedingungen. Ein mechanischer Starrkörper-Physiksolver wird dafür nicht vorausgesetzt. Für ausführlichere Reaktions-Diffusionsmodelle dient Smoldyn als fachlicher Vergleichskandidat. [Q12]

## 6. Prüfungen vor Geschwindigkeitsvergleichen

| Prüfung | Erwartung |
| --- | --- |
| Ressourcen-Konflikt | Keine doppelte Verwendung derselben Menge |
| Bilanz | Änderungen stimmen mit Reaktionen, Quellen, Senken und Transport überein |
| L-System-Ableitung | Alle Regeln lesen dieselbe alte Generation |
| Rückwirkung | Änderung eines Netzes wirkt nach definierter Zeit auf das L-System und umgekehrt |
| Transport | Ankunft erfolgt gemäß Weg und Transportmodell, nicht gemäß Anzeigeframe |
| Zeitschritt | Messgrößen stabilisieren sich bei kleineren Kopplungsintervallen |
| Wiederholung | Gleiche Eingaben und kontrollierte Ausführung reproduzieren denselben Lauf |
| Stochastik | Verteilungen und Erwartungswerte stimmen über viele Läufe mit Referenzen überein |

Für unabhängige dreidimensionale freie Diffusion ist die mittlere quadratische Verschiebung `6 * D * t` ein geeigneter analytischer Prüffall; begrenzte Geometrien benötigen andere Referenzen. Für Solververgleiche werden Toleranzen und Modellgleichheit vorab festgelegt.
