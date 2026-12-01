# ADR 0003: begrenzter nativer Kern und unabhängige Wiedergabe

Datum: 30.11.2026. Status: in PR #27 implementiert, zur Abnahme vorgeschlagen.

## Entscheidung

Die erste fachliche Engine wird als kleine C++20-Bibliothek mit CLI umgesetzt.
Eigene diskrete Petri- und kontextfreie parametrische L-Regeln arbeiten auf demselben
vorbereiteten Modell und teilen die explizite Zeit-/Kopplungssemantik. Es gibt keinen
Dateiaustausch und keinen Prozessstart zwischen diesen Modulen pro Tick.

Die vorhandenen Architektur- und Testtickets verlangen eine kontrollierbare gemeinsame
alte Generation, Ressourcenreservierung und kausale Fortsetzung. Ein begrenzter eigener
Kern macht diese Semantik zuerst prüfbar. Dies entscheidet nicht, dass Eigenbau generell
schneller als lpfg oder andere Engines ist. Ihre Vergleichsaufgabe bleibt #21.

JSON-Parsing übernimmt nlohmann/json 3.12.0 mit festgelegtem Downloadhash.
Für das optionale serielle Diffusionsprofil wird der spezifizierte PCG32-Algorithmus
mit eigenem Stream je Teilchen verwendet. Die veröffentlichte Wortfolge wird getestet.
Das ist eine begrenzte Alternative zum vorgeschlagenen Random123-Einsatz; parallele
counter-basierte Streams bleiben eine eigene Profilentscheidung. Solver für steife
ODEs oder SSA-Reaktionen werden nicht durch diesen diskreten Kern ersetzt.

Eine statische Webanzeige spielt native Zustandsbilder ab. So lässt sich die
Wechselwirkung bereits untersuchen, ohne eine Server-/Brokerhülle vorwegzunehmen.
Ein anhaltend langsamer Browser kann diesen abgeschlossenen Kernlauf nicht beeinflussen.

## Folgen

Native Ganzzahlzustände, vollständige Checkpoints und Referenz-/Indexvergleiche bilden
die Korrektheitsbasis für weitere Optimierungen. Der erste Indexpfad zeigt auf dem
versionierten Sparse-Szenario einen Vorteil; eine endgültige Sprach-/Engine-Rangfolge
folgt daraus nicht. C# bleibt als unabhängig getestete Basic-Baseline erhalten.

Kompartimente bleiben statisch; Module dürfen wachsen/verschwinden, aber erzeugen noch
keine Netzinstanzen. Diffusionsaufnahme wird an Tickgrenzen geprüft. Für große
wissenschaftliche Experimente fehlen unter anderem Absorptions-Konvergenzstudien,
räumlicher Index, transaktionales Recording, Live-Gateway und der RabbitMQ-Worker.

Zeit und Modellvertrag: [NATIVE_KERNEL.md](../NATIVE_KERNEL.md).
Test-/Ticketabnahme: [KERNEL_TICKET_COVERAGE.md](../KERNEL_TICKET_COVERAGE.md).
