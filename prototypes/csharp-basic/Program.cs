using System.Diagnostics;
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

static State Initial(int entities, uint places)
{
    var state = new State(new uint[entities], new Module[entities]);
    for (int i = 0; i < entities; i++)
    {
        state.Position[i] = (17u * (uint)i + 3) % places;
        state.Modules[i] = new Module((uint)i % 2, (uint)i % 7);
    }
    return state;
}

// Both directions read the previous macrostep, before either result becomes input.
static Module Rewrite(Module old, uint position) =>
    new((old.Kind + (position % 3 == 0 ? 1u : 0u)) % 2, unchecked(old.Age + 1 + (position & 1)));
static bool Fire(Module old) => unchecked(old.Age + old.Kind) % 4 != 0;

static Result FullScan(int entities, uint places, int steps)
{
    var state = Initial(entities, places);
    var marking = new byte[entities * (int)places];
    for (int i = 0; i < entities; i++) marking[i * (int)places + (int)state.Position[i]] = 1;
    var next = new Module[entities];
    long begin = Stopwatch.GetTimestamp();
    for (int step = 0; step < steps; step++)
    {
        for (int i = 0; i < entities; i++)
        {
            int offset = i * (int)places;
            uint active = 0;
            for (uint p = 0; p < places; p++)
                if (marking[offset + (int)p] != 0) active = p;
            next[i] = Rewrite(state.Modules[i], active);
            if (Fire(state.Modules[i]))
            {
                marking[offset + (int)active] = 0;
                marking[offset + (int)((active + 1) % places)] = 1;
            }
        }
        (state.Modules, next) = (next, state.Modules);
    }
    double milliseconds = Stopwatch.GetElapsedTime(begin).TotalMilliseconds;
    for (int i = 0; i < entities; i++)
    {
        int tokens = 0;
        for (uint p = 0; p < places; p++)
        {
            byte value = marking[i * (int)places + (int)p];
            tokens += value;
            if (value != 0) state.Position[i] = p;
        }
        if (tokens != 1) throw new InvalidOperationException("Token invariant failed.");
    }
    return new Result(state, milliseconds);
}

static Result Indexed(int entities, uint places, int steps)
{
    var state = Initial(entities, places);
    var next = new Module[entities];
    long begin = Stopwatch.GetTimestamp();
    for (int step = 0; step < steps; step++)
    {
        for (int i = 0; i < entities; i++)
        {
            uint position = state.Position[i];
            next[i] = Rewrite(state.Modules[i], position);
            if (Fire(state.Modules[i])) state.Position[i] = (position + 1) % places;
        }
        (state.Modules, next) = (next, state.Modules);
    }
    return new Result(state, Stopwatch.GetElapsedTime(begin).TotalMilliseconds);
}

static void Check(State left, State right)
{
    if (!left.Position.AsSpan().SequenceEqual(right.Position) ||
        !left.Modules.AsSpan().SequenceEqual(right.Modules))
        throw new InvalidOperationException("Complete canonical states differ.");
}

static ulong Checksum(State state)
{
    ulong hash = 1469598103934665603UL;
    for (int i = 0; i < state.Position.Length; i++)
    {
        hash = unchecked((hash ^ state.Position[i]) * 1099511628211UL);
        hash = unchecked((hash ^ state.Modules[i].Kind) * 1099511628211UL);
        hash = unchecked((hash ^ state.Modules[i].Age) * 1099511628211UL);
    }
    return hash;
}

readonly record struct Module(uint Kind, uint Age);
sealed class State(uint[] position, Module[] modules)
{
    public uint[] Position = position;
    public Module[] Modules = modules;
}
readonly record struct Result(State State, double Milliseconds);
