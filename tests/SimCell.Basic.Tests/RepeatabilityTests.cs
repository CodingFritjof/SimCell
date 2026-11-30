using System.Globalization;
using SimCell.Basic;
using static SimCell.Basic.BasicSimulation;

namespace SimCell.Tests;

[Trait("Ticket", "T03")]
public sealed class RepeatabilityTests
{
    [Theory]
    [InlineData(2u)]
    [InlineData(32u)]
    [InlineData(128u)]
    public void One_hundred_identical_runs_have_identical_complete_states(uint places)
    {
        var expected = Indexed(17, places, 37).State;
        for (int repeat = 0; repeat < 100; repeat++)
            EqualState(expected, Indexed(17, places, 37).State);
    }

    [Fact]
    public void An_interleaved_different_run_does_not_change_an_identical_run()
    {
        var first = Indexed(17, 32, 37).State;
        _ = Indexed(41, 5, 113);
        _ = FullScan(3, 2, 7);
        EqualState(first, Indexed(17, 32, 37).State);
    }

    [Fact]
    public void Fresh_initializations_own_their_arrays_and_reset_the_initial_values()
    {
        var first = Initial(3, 5);
        var second = Initial(3, 5);
        Assert.NotSame(first.Position, second.Position);
        Assert.NotSame(first.Modules, second.Modules);
        first.Position[0] = 0;
        first.Modules[0] = new Module(1, 999);
        Assert.Equal(3u, second.Position[0]);
        Assert.Equal(new Module(0, 0), second.Modules[0]);
        EqualState(second, Initial(3, 5));
    }

    [Fact]
    public void Continuing_one_run_does_not_mutate_an_earlier_result()
    {
        var first = Indexed(3, 5, 7).State;
        uint[] savedPositions = (uint[])first.Position.Clone();
        Module[] savedModules = (Module[])first.Modules.Clone();
        var other = Indexed(3, 5, 7).State;
        AdvanceIndexed(other, 5, 100);
        Assert.Equal(savedPositions, first.Position);
        Assert.Equal(savedModules, first.Modules);
    }

    [Theory]
    [InlineData("de-DE")]
    [InlineData("en-US")]
    [InlineData("tr-TR")]
    [Trait("Ticket", "T12")]
    public void Numeric_state_is_independent_of_current_culture(string culture)
    {
        var expected = Indexed(3, 5, 37).State;
        var original = CultureInfo.CurrentCulture;
        try
        {
            CultureInfo.CurrentCulture = CultureInfo.GetCultureInfo(culture);
            EqualState(expected, Indexed(3, 5, 37).State);
        }
        finally { CultureInfo.CurrentCulture = original; }
    }

    private static void EqualState(State expected, State actual)
    {
        Assert.Equal(expected.Position, actual.Position);
        Assert.Equal(expected.Modules, actual.Modules);
    }
}
