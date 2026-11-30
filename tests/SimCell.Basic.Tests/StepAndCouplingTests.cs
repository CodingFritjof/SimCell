using SimCell.Basic;
using static SimCell.Basic.BasicSimulation;

namespace SimCell.Tests;

public sealed class StepAndCouplingTests
{
    [Theory]
    [InlineData(0, 1u, 0u, 0u)]
    [InlineData(1, 1u, 0u, 2u)]
    [InlineData(2, 0u, 0u, 4u)]
    [InlineData(3, 0u, 1u, 5u)]
    [InlineData(4, 1u, 0u, 6u)]
    [InlineData(5, 0u, 0u, 8u)]
    [Trait("Ticket", "T02")]
    [Trait("Ticket", "T06")]
    public void Hand_calculated_trajectory_is_preserved(int steps, uint position, uint kind, uint age)
    {
        foreach (State state in new[] { Indexed(1, 2, steps).State, FullScan(1, 2, steps).State })
        {
            Assert.Equal(position, Assert.Single(state.Position));
            Assert.Equal(new Module(kind, age), Assert.Single(state.Modules));
        }
    }

    [Theory]
    [InlineData(1, 2u, 16)]
    [InlineData(3, 5u, 32)]
    [InlineData(17, 128u, 129)]
    [Trait("Ticket", "T04")]
    public void Both_paths_agree_at_every_prefix(int entities, uint places, int lastStep)
    {
        for (int step = 0; step <= lastStep; step++)
            EqualState(FullScan(entities, places, step).State, Indexed(entities, places, step).State);
    }

    [Theory]
    [InlineData(2u)]
    [InlineData(5u)]
    [InlineData(32u)]
    [InlineData(128u)]
    [Trait("Ticket", "T05")]
    public void Chunk_boundaries_and_zero_length_chunks_do_not_change_the_state(uint places)
    {
        var expected = Indexed(17, places, 129).State;
        foreach (int[] chunks in new[] { new[] { 129 }, new[] { 1, 128 },
            new[] { 0, 7, 0, 11, 111, 0 }, Enumerable.Repeat(1, 129).ToArray() })
        {
            var state = Initial(17, places);
            foreach (int chunk in chunks) AdvanceIndexed(state, places, chunk);
            EqualState(expected, state);
        }
    }

    [Theory]
    [InlineData(0u, 1u, 1u, 1u, 2u)]
    [InlineData(1u, 2u, 0u, 0u, 4u)]
    [Trait("Ticket", "T06")]
    public void L_module_reads_the_old_position_when_the_token_moves(
        uint oldPosition, uint oldAge, uint newPosition, uint newKind, uint newAge)
    {
        var state = new State(new[] { oldPosition }, new[] { new Module(0, oldAge) });
        AdvanceIndexed(state, 2, 1);
        Assert.Equal(newPosition, state.Position[0]);
        Assert.Equal(new Module(newKind, newAge), state.Modules[0]);
    }

    [Fact]
    [Trait("Ticket", "T02")]
    public void Unsigned_overflow_matches_the_defined_cpp_rule()
    {
        var old = new Module(1, uint.MaxValue);
        Assert.False(Fire(old));
        Assert.Equal(new Module(1, 1), Rewrite(old, 1));
    }

    [Fact]
    [Trait("Ticket", "T05")]
    public void Zero_steps_preserve_the_initial_state_in_both_paths()
    {
        EqualState(Initial(3, 5), Indexed(3, 5, 0).State);
        EqualState(Initial(3, 5), FullScan(3, 5, 0).State);
    }

    private static void EqualState(State expected, State actual)
    {
        Assert.Equal(expected.Position, actual.Position);
        Assert.Equal(expected.Modules, actual.Modules);
    }
}
