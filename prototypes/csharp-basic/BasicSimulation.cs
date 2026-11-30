using System.Diagnostics;

namespace SimCell.Basic;

// The existing restricted comparison model, callable without running the console.
public static class BasicSimulation
{
    public static State Initial(int entities, uint places)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(entities);
        ArgumentOutOfRangeException.ThrowIfZero(places);
        var state = new State(new uint[entities], new Module[entities]);
        for (int i = 0; i < entities; i++)
        {
            state.Position[i] = unchecked(17u * (uint)i + 3) % places;
            state.Modules[i] = new Module((uint)i % 2, (uint)i % 7);
        }
        return state;
    }

    // Both rules read the previous macrostep. Overflow matches the C++ uint32 model.
    public static Module Rewrite(Module old, uint position) =>
        new((old.Kind + (position % 3 == 0 ? 1u : 0u)) % 2,
            unchecked(old.Age + 1 + (position & 1)));

    public static bool Fire(Module old) => unchecked(old.Age + old.Kind) % 4 != 0;

    public static Result FullScan(int entities, uint places, int steps)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(steps);
        var state = Initial(entities, places);
        var marking = new byte[checked(entities * (int)places)];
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

    public static Result Indexed(int entities, uint places, int steps)
    {
        ArgumentOutOfRangeException.ThrowIfNegative(steps);
        var state = Initial(entities, places);
        return new Result(state, AdvanceIndexed(state, places, steps));
    }

    // Continue an existing Basic state; physical time/scheduler/checkpoint files are later work.
    public static double AdvanceIndexed(State state, uint places, int steps)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentOutOfRangeException.ThrowIfZero(places);
        ArgumentOutOfRangeException.ThrowIfNegative(steps);
        if (state.Position.Length != state.Modules.Length || state.Position.Any(p => p >= places))
            throw new ArgumentException("State does not belong to this ring size.", nameof(state));
        int entities = state.Position.Length;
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
        return Stopwatch.GetElapsedTime(begin).TotalMilliseconds;
    }

    public static void Check(State left, State right)
    {
        if (!left.Position.AsSpan().SequenceEqual(right.Position) ||
            !left.Modules.AsSpan().SequenceEqual(right.Modules))
            throw new InvalidOperationException("Complete canonical states differ.");
    }

    public static ulong Checksum(State state)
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
}

public readonly record struct Module(uint Kind, uint Age);

// Mutable arrays intentionally remain explicit in this tiny prototype; runs must own them.
public sealed class State(uint[] position, Module[] modules)
{
    public uint[] Position = position;
    public Module[] Modules = modules;
}

public readonly record struct Result(State State, double Milliseconds);
