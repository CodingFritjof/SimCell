# Kleinster C#-Vergleichsprototyp

Eine kleine Konsolenanwendung für .NET 10, ohne zusätzliche Pakete. Program.cs enthält den Benchmark-Aufruf; BasicSimulation.cs enthält dieselbe Berechnung als direkt testbare Schnittstelle.

```sh
dotnet run --project prototypes/csharp-basic/SimCell.Basic.csproj -c Release
```

Der Aufruf erfolgt aus dem Repository-Hauptverzeichnis. Für reines CSV nach dem Build:

```sh
dotnet build prototypes/csharp-basic/SimCell.Basic.csproj -c Release
dotnet prototypes/csharp-basic/bin/Release/net10.0/SimCell.Basic.dll > csharp.csv
```

## Was das Modell macht

Jedes kleine Ringnetz enthält genau ein Token. Ein parametrisches L-Modul gehört zu jedem Netz: Sein alter Zustand entscheidet, ob das Token weiterwandert. Die alte Tokenposition verändert umgekehrt den nächsten Modulzustand. Beide Richtungen lesen den vorherigen Makroschritt.

Das ist eine stark eingeschränkte Petri-Netz-/L-System-Demonstration. Sie enthält weder einen allgemeinen Netzparser noch wachsende/verzweigte Modulfolgen oder biochemische Numerik.

`FullScan` sucht die aktive Stelle in einem Mengenfeld; `Indexed` speichert sie direkt. Die Regeln, Startzustände, Ganzzahltypen, Prüfsummen und Parameter entsprechen [dem vorhandenen C++-Benchmark](../../benchmarks/coupled_microbench.cpp).

## Vergleichswert

512 Netzinstanzen, 2.048 Makroschritte, sieben Wiederholungen; Netzgrößen 2, 32 und 128. Die Parameter stehen direkt oben in Program.cs. Die Ausgabe ist CSV; Zeitangaben sind Millisekunden und verwenden einen Dezimalpunkt.

Vor der Messung laufen kleine Grenzfälle und ein von Hand berechneter Prüffall. Beide Varianten müssen vollständig gleiche Endzustände liefern. Die drei großen Prüfsummen müssen zusätzlich den gespeicherten C++-Ergebnissen entsprechen. Ein Fehler beendet das Programm mit Exitcode 1.

Die Zeitmessung umfasst nur die Entwicklungsschleife. Vorbereitung, Ausgabe und abschließende Zustandsvergleiche liegen außerhalb. Release-Build und Aufwärmläufe sind vorgesehen; gestufte JIT-Kompilierung ist für diesen Vergleich im Projekt abgeschaltet. NativeAOT und SIMD wurden nicht gezielt optimiert.

Lokale Messwerte und Grenzen des Sprachvergleichs stehen in [PERFORMANCE.md](../../docs/PERFORMANCE.md). Dieser kleine Versuch legt die spätere Kernarchitektur nicht fest.

## Direkte Prüfung der Berechnung

Die [Testgrundform](../../tests/README.md) ruft BasicSimulation auf und vergleicht vollständige Zustände zusätzlich zu den alten Prüfsummen. AdvanceIndexed kann einen vorhandenen Basic-Zustand in mehreren Schrittblöcken fortsetzen. Das ist noch kein physikalischer Scheduler oder Checkpoint-Dateiformat.

Das in global.json festgelegte SDK gilt für dieses Vergleichsprofil. Zeitmesswerte gehören nicht zum fachlichen Zustand und werden von den Gleichheitstests ausgeschlossen.
