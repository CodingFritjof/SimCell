using SimCell.Basic;
using static SimCell.Basic.BasicSimulation;
using System.Globalization;

// Same deliberately restricted model as benchmarks/coupled_microbench.cpp.
// One token per ring net and one non-growing parametric L-module per net.
CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
try
{
    // Boundary checks and a hand-calculated one-step result.
    foreach (uint places in new uint[] { 2, 3, 32, 128 })
        foreach (int steps in new[] { 0, 1, 2, 7, 129 })
            Check(FullScan(17, places, steps).State, Indexed(17, places, steps).State);
    var one = Indexed(1, 2, 1).State;
    if (one.Position[0] != 1 || one.Modules[0] != new Module(0, 2))
        throw new InvalidOperationException("Hand-calculated one-step fixture failed.");

    Console.WriteLine("places,entities,steps,repeats,full_scan_median_ms,indexed_median_ms,ratio,checksum");
    foreach (uint places in new uint[] { 2, 32, 128 })
    {
        const int entities = 512, steps = 2048, repeats = 7;
        Check(FullScan(entities, places, 128).State, Indexed(entities, places, 128).State);
        var fullTimes = new double[repeats];
        var indexedTimes = new double[repeats];
        ulong hash = 0;
        for (int repeat = 0; repeat < repeats; repeat++)
        {
            Result full, fast;
            if (repeat % 2 == 0)
            {
                full = FullScan(entities, places, steps);
                fast = Indexed(entities, places, steps);
            }
            else
            {
                fast = Indexed(entities, places, steps);
                full = FullScan(entities, places, steps);
            }
            Check(full.State, fast.State);
            hash = Checksum(fast.State);
            fullTimes[repeat] = full.Milliseconds;
            indexedTimes[repeat] = fast.Milliseconds;
        }
        // Recorded C++ results: detects mistakes in the port, outside the timed loop.
        ulong expected = places switch
        {
            2 => 15399679312342607120UL,
            32 => 765803055932866941UL,
            _ => 4074670225605709867UL
        };
        if (hash != expected) throw new InvalidOperationException("C++ checksum differs.");
        Array.Sort(fullTimes);
        Array.Sort(indexedTimes);
        double a = fullTimes[repeats / 2], b = indexedTimes[repeats / 2];
        Console.WriteLine($"{places},{entities},{steps},{repeats},{a:F6},{b:F6},{a / b:F6},{hash}");
    }
    return 0;
}
catch (Exception error)
{
    Console.Error.WriteLine(error.Message);
    return 1;
}

