using System.Text.Json;
using SimCell.Basic;
using static SimCell.Basic.BasicSimulation;

namespace SimCell.Tests;

[Trait("Ticket", "T02")]
[Trait("Ticket", "T04")]
public sealed class GoldenStateTests
{
    public static IEnumerable<object[]> GoldenCases()
    {
        foreach (var item in LoadFixture().Cases)
        {
            yield return new object[] { item.Id, false };
            yield return new object[] { item.Id, true };
        }
    }

    [Theory]
    [MemberData(nameof(GoldenCases))]
    public void Complete_state_matches_fixed_reference(string caseId, bool indexed)
    {
        var item = LoadFixture().Cases.Single(c => c.Id == caseId);
        var result = indexed
            ? Indexed(item.Entities, item.Places, item.Steps)
            : FullScan(item.Entities, item.Places, item.Steps);
        Assert.Equal(item.Expected.Position, result.State.Position);
        Assert.Equal(item.Expected.Modules, result.State.Modules);
    }

    [Theory]
    [InlineData(2u, 15399679312342607120UL)]
    [InlineData(32u, 765803055932866941UL)]
    [InlineData(128u, 4074670225605709867UL)]
    public void Large_cases_preserve_the_existing_cpp_checksums(uint places, ulong expected)
    {
        Assert.Equal(expected, Checksum(Indexed(512, places, 2048).State));
    }

    [Fact]
    public void Fixture_has_explicit_schema_model_and_reference_provenance()
    {
        var fixture = LoadFixture();
        Assert.Equal(1, fixture.SchemaVersion);
        Assert.Equal("basic-ring-v1", fixture.ModelVersion);
        Assert.Equal("253da3b5b4720362feae9ff35d2492aa97cac78f", fixture.Reference.RepositoryCommit);
        Assert.Equal("benchmarks/coupled_microbench.cpp", fixture.Reference.Source);
        Assert.Equal(64, fixture.Reference.SourceSha256.Length);
        Assert.NotEmpty(fixture.Cases);
        Assert.Equal(fixture.Cases.Length, fixture.Cases.Select(c => c.Id).Distinct().Count());
    }

    private static Fixture LoadFixture()
    {
        string path = Path.Combine(AppContext.BaseDirectory, "Fixtures", "basic-ring-v1.json");
        return JsonSerializer.Deserialize<Fixture>(File.ReadAllText(path),
            new JsonSerializerOptions { PropertyNameCaseInsensitive = true })
            ?? throw new InvalidOperationException("Missing golden fixture.");
    }

    private sealed record Fixture(int SchemaVersion, string ModelVersion,
        Reference Reference, GoldenCase[] Cases);
    private sealed record Reference(string RepositoryCommit, string Source, string SourceSha256);
    private sealed record GoldenCase(string Id, int Entities, uint Places, int Steps, Snapshot Expected);
    private sealed record Snapshot(uint[] Position, Module[] Modules);
}
