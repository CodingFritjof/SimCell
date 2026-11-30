#include "simcell/runtime.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <stdexcept>

using namespace simcell;
#define CHECK(condition) do { if (!(condition)) throw std::runtime_error(std::string("check failed: ") + #condition + " at line " + std::to_string(__LINE__)); } while (false)

namespace {
Json basic() {
    return parse_document(R"({
      "schema":"simcell.model.v1", "name":"Hand case", "tick_seconds":1,
      "units":{"time":"s","length":"um","amount":"molecule"},
      "space":{"min":[-100,-100,-100],"max":[100,100,100]},
      "species":["x"],"symbols":[],
      "compartments":[{"id":"A","position":[0,0,0],"volume_um3":1}],
      "places":[{"id":"A.x","compartment":"A","species":"x","initial":2},
                {"id":"A.y","compartment":"A","species":"x","initial":0}],
      "transitions":[{"id":"move","compartment":"A","delay_ticks":2,
          "inputs":[{"place":"A.x","weight":1}],"outputs":[{"place":"A.y","weight":1}]}]
    })");
}
void rejects(const std::function<void()>& action) {
    bool rejected = false;
    try { action(); } catch (const std::exception&) { rejected = true; }
    CHECK(rejected);
}
Json file_json(const std::string& path) {
    std::ifstream file(std::string(SIMCELL_SOURCE_DIR) + "/" + path);
    CHECK(file.good());
    return parse_document({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()});
}
Json transport(bool diffuse = false, Count molecules = 2) {
    auto doc = basic();
    doc["places"][0]["initial"] = molecules;
    doc["places"][1]["id"] = "B.x";
    doc["places"][1]["compartment"] = "B";
    doc["compartments"].push_back({{"id", "B"}, {"position", {4, 0, 0}}, {"volume_um3", 1}});
    doc["routes"] = Json::array({{{"id", "ab"}, {"source", "A"}, {"target", "B"}, {"kind", "directed"}, {"speed_um_s", 2}}});
    auto& t = doc["transitions"][0];
    t["inputs"][0]["weight"] = molecules;
    t["outputs"][0] = {{"place", "B.x"}, {"weight", molecules}, {"route", "ab"}};
    if (diffuse) {
        t["delay_ticks"] = 1;
        doc["tick_seconds"] = 0.1;
        doc["space"] = {{"min", {-1000000, -1000000, -1000000}}, {"max", {1000000, 1000000, 1000000}}};
        doc["compartments"][1]["position"] = {500000, 0, 0};
        doc["routes"][0] = {{"id", "ab"}, {"source", "A"}, {"target", "B"}, {"kind", "diffusion"}, {"diffusion_um2_s", 2}, {"capture_radius_um", 0.1}};
    }
    return doc;
}
void resign(Json& checkpoint) {
    checkpoint.erase("checksum");
    checkpoint["checksum"] = fingerprint(checkpoint);
}
double mean_square(const Runtime& run) {
    double result = 0;
    for (const auto& p : run.particles()) for (double coordinate : p.position) result += coordinate * coordinate;
    return result / static_cast<double>(run.particles().size());
}
} // namespace

int main() {
    int failures = 0, passed = 0;
    auto test = [&](const char* name, const std::function<void()>& body) {
        try { body(); ++passed; std::cout << "PASS " << name << '\n'; }
        catch (const std::exception& e) { ++failures; std::cerr << "FAIL " << name << ": " << e.what() << '\n'; }
    };
    test("weighted delayed hand case and zero advance", [] {
        Runtime run(Model::compile(basic()));
        auto initial = run.state();
        run.advance(0); CHECK(run.state() == initial);
        run.advance(1); CHECK(run.tick() == 1); CHECK(run.amount("A.x") == 1); CHECK(run.amount("A.y") == 0);
        CHECK(run.state()["ledger"]["reacting"] == Json::array({1}));
        run.advance(1); CHECK(run.amount("A.x") == 0); CHECK(run.amount("A.y") == 1);
        run.advance(1); CHECK(run.amount("A.y") == 2); run.check_invariants();
    });
    test("step decomposition, reset and independent instances", [] {
        auto model = Model::compile(basic()); Runtime a(model), b(model);
        a.advance(12); b.advance(3); b.advance(0); b.advance(9); CHECK(a.state() == b.state());
        a.reset(); CHECK(a.amount("A.x") == 2); CHECK(b.amount("A.x") == 0);
        a.advance(12); CHECK(a.state() == b.state());
    });
    test("model rejects invalid declarations and zero delays", [] {
        auto doc = basic(); doc["transitions"][0]["delay_ticks"] = 0; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["places"].push_back(doc["places"][0]); rejects([&] { Model::compile(doc); });
        doc = basic(); doc["places"][0]["initial"] = -1; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["transitions"][0]["inputs"][0]["place"] = "missing"; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["tick_second"] = 1; rejects([&] { Model::compile(doc); });
        rejects([] { parse_document(R"({"a":1,"a":2})"); });
    });
    test("canonical model order and execution path", [] {
        auto doc = basic(), reversed = doc;
        std::reverse(reversed["places"].begin(), reversed["places"].end());
        auto model = Model::compile(doc), reordered = Model::compile(reversed);
        CHECK(model->hash == reordered->hash);
        Runtime indexed(model), reference(reordered, 42, ExecutionMode::reference);
        for (int i = 0; i < 100; ++i) { indexed.advance(1); reference.advance(1); CHECK(indexed.state() == reference.state()); }
        CHECK(indexed.statistics().guard_evaluations < reference.statistics().guard_evaluations);
    });
    test("checkpoint continues pending reactions exactly", [] {
        auto model = Model::compile(basic()); Runtime a(model), b(model);
        a.advance(1); auto saved = parse_document(a.checkpoint().dump()); b.restore(saved);
        CHECK(a.state() == b.state()); a.advance(20); b.advance(20); CHECK(a.state() == b.state());
        auto before = b.state(); saved["state"]["tick"] = 9;
        rejects([&] { b.restore(saved); }); CHECK(b.state() == before);
    });
    test("published PCG32 words", [] {
        std::uint64_t state{}, increment{}; seed_pcg(state, increment, 42, 54);
        for (auto word : {0xa15c02b7U, 0x7b47f409U, 0xba1d3330U, 0x83d2f293U, 0xbfa4784bU, 0xcbed606eU}) CHECK(pcg32(state, increment) == word);
    });
    test("complete manually derived golden states at every prefix", [] {
        auto fixture = file_json("tests/native/fixtures/delayed-transfer-v1.json");
        for (auto mode : {ExecutionMode::indexed, ExecutionMode::reference}) {
            Runtime run(Model::compile(basic()), 42, mode);
            for (const auto& expected : fixture["states"]) {
                CHECK(run.state() == expected);
                run.check_invariants(); run.advance(1);
            }
        }
    });
    test("model validates units, numeric types and bounds", [] {
        auto doc = basic(); doc["units"]["time"] = "ms"; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["places"][0]["initial"] = 1.5; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["places"][0]["initial"] = max_integer + 1; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["compartments"][0]["volume_um3"] = 0; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["transitions"][0]["inputs"][0]["weight"] = 0; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["transitions"][0]["inputs"].push_back(doc["transitions"][0]["inputs"][0]); rejects([&] { Model::compile(doc); });
        doc = basic(); doc["transitions"][0]["requires_symbol"] = "missing"; rejects([&] { Model::compile(doc); });
        doc = basic(); doc["space"]["max"][0] = -100; rejects([&] { Model::compile(doc); });
        doc = transport(); doc["routes"][0]["speed_um_s"] = 0; rejects([&] { Model::compile(doc); });
        doc = transport(); doc["routes"][0]["target"] = "A"; rejects([&] { Model::compile(doc); });
        doc = transport(); doc["transitions"][0]["outputs"][0].erase("route"); rejects([&] { Model::compile(doc); });
    });
    test("weighted resource conflict follows priority, never double consumes", [] {
        auto doc = basic(); doc["places"][0]["initial"] = 3;
        auto& first = doc["transitions"][0]; first["inputs"][0]["weight"] = 2;
        first["id"] = "z-first"; first["priority"] = -1;
        auto second = first; second["id"] = "a-second"; second["priority"] = 0;
        doc["transitions"].push_back(second);
        Runtime run(Model::compile(doc)); run.advance(1);
        CHECK(run.amount("A.x") == 1);
        CHECK(run.state()["firing_counts"] == Json::array({1, 0})); run.check_invariants();
    });
    test("read guards see frozen marking after competing consumption", [] {
        auto doc = basic(); doc["places"][0]["initial"] = 1;
        doc["transitions"][0]["id"] = "a-consume";
        doc["transitions"].push_back({{"id", "b-read"}, {"compartment", "A"}, {"delay_ticks", 1},
            {"reads", Json::array({{{"place", "A.x"}, {"weight", 1}}})},
            {"outputs", Json::array({{{"place", "A.y"}, {"weight", 3}}})}});
        Runtime run(Model::compile(doc)); run.advance(1);
        CHECK(run.amount("A.x") == 0); CHECK(run.amount("A.y") == 3);
        CHECK(run.state()["firing_counts"] == Json::array({1, 1}));
        run.advance(1); CHECK(run.amount("A.y") == 4); run.check_invariants();
    });
    test("inhibitor threshold and cooldown have exact boundaries", [] {
        auto doc = basic(); auto& t = doc["transitions"][0];
        t["inputs"] = Json::array(); t["delay_ticks"] = 1; t["period_ticks"] = 3;
        t["inhibitors"] = Json::array({{{"place", "A.x"}, {"weight", 2}}});
        Runtime run(Model::compile(doc)); run.advance(2); CHECK(run.amount("A.y") == 0);
        run.apply_inputs({{"A.x", -1}}); run.advance(1); CHECK(run.amount("A.y") == 1);
        run.advance(2); CHECK(run.amount("A.y") == 1);
        run.advance(1); CHECK(run.amount("A.y") == 2); run.check_invariants();
    });
    test("PN and L-system mutually react only after the barrier", [] {
        auto doc = basic(); doc["symbols"] = {"idle", "active"};
        doc["modules"] = Json::array({{{"id", 1}, {"compartment", "A"}, {"symbol", "idle"}}});
        doc["rules"] = Json::array({{{"id", "activate"}, {"symbol", "idle"},
            {"reads", Json::array({{{"place", "A.x"}, {"weight", 1}}})},
            {"successors", Json::array({{{"symbol", "active"}, {"age", 0}}})}}});
        doc["transitions"][0]["requires_symbol"] = "active";
        Runtime run(Model::compile(doc));
        run.advance(1); CHECK(run.amount("A.x") == 2); CHECK(run.modules()[0].symbol == 0);
        run.advance(1); CHECK(run.amount("A.x") == 1); CHECK(run.amount("A.y") == 0);
        run.advance(1); CHECK(run.amount("A.y") == 1); run.check_invariants();
    });
    test("L derivation uses old generation and rule priority", [] {
        auto doc = basic(); doc["transitions"] = Json::array(); doc["symbols"] = {"a", "b", "c"};
        doc["modules"] = Json::array({{{"id", 7}, {"compartment", "A"}, {"symbol", "a"}, {"value", 4}}});
        doc["rules"] = Json::array({
            {{"id", "z-chosen"}, {"symbol", "a"}, {"priority", -1}, {"successors", Json::array({{{"symbol", "b"}, {"value_delta", 2}}})}},
            {{"id", "a-ignored"}, {"symbol", "a"}, {"successors", Json::array({{{"symbol", "c"}}})}},
            {{"id", "next-generation"}, {"symbol", "b"}, {"successors", Json::array({{{"symbol", "c"}, {"value", 0}, {"age", 0}}})}}
        });
        Runtime run(Model::compile(doc)); run.advance(1);
        CHECK(run.modules()[0] == (Module{7, 0, 1, 6, 1}));
        run.advance(1); CHECK(run.modules()[0] == (Module{7, 0, 2, 0, 0}));
    });
    test("variable successors, deletion, ID allocation and checkpoint", [] {
        auto doc = basic(); doc["transitions"] = Json::array(); doc["symbols"] = {"a", "b"};
        doc["modules"] = Json::array({{{"id", 1}, {"compartment", "A"}, {"symbol", "a"}}});
        doc["rules"] = Json::array({
            {{"id", "split"}, {"symbol", "a"}, {"max_age", 0}, {"successors", Json::array({{{"symbol", "a"}}, {{"symbol", "b"}}})}},
            {{"id", "delete"}, {"symbol", "b"}, {"successors", Json::array()}}
        });
        auto model = Model::compile(doc); Runtime a(model), b(model);
        a.advance(1); CHECK(a.modules().size() == 2); CHECK(a.modules()[1].id == 2);
        CHECK(a.state()["next_module"] == 3); b.restore(parse_document(a.checkpoint().dump()));
        a.advance(3); b.advance(3); CHECK(a.state() == b.state()); CHECK(a.modules().size() == 1);
        CHECK(a.modules()[0].id == 1); CHECK(a.state()["next_module"] == 3);
    });
    test("rewrite interval and module budget", [] {
        auto doc = basic(); doc["symbols"] = {"a"}; doc["rewrite_interval"] = 2;
        doc["limits"] = {{"modules", 1}};
        doc["modules"] = Json::array({{{"id", 1}, {"compartment", "A"}, {"symbol", "a"}}});
        doc["rules"] = Json::array({{{"id", "split"}, {"symbol", "a"}, {"successors", Json::array({{{"symbol", "a"}}, {{"symbol", "a"}}})}}});
        rejects([&] { Model::compile(doc); }); // An impossible production is rejected before a run.
        doc["limits"]["modules"] = 2;
        Runtime run(Model::compile(doc)); run.advance(1); CHECK(run.modules().size() == 1);
        run.advance(1); CHECK(run.modules().size() == 2);
        run.advance(1); auto before = run.state(); rejects([&] { run.advance(1); }); CHECK(run.state() == before);
        CHECK(run.failed()); rejects([&] { run.advance(0); }); rejects([&] { run.checkpoint(); });
        run.reset(); CHECK(!run.failed()); CHECK(run.tick() == 0);
    });
    test("directed transit has analytic arrival and no double counting", [] {
        Runtime run(Model::compile(transport()));
        run.advance(1); CHECK(run.particles().empty()); CHECK(run.amount("A.x") == 0);
        CHECK(run.state()["ledger"]["reacting"] == Json::array({2}));
        run.advance(1); CHECK(run.particles().size() == 1); CHECK(run.particles()[0].amount == 2);
        CHECK(run.amount("B.x") == 0); CHECK(run.particles()[0].arrival == 4);
        run.check_invariants(); run.advance(1); CHECK(run.particles()[0].position[0] == 2);
        run.advance(1); CHECK(run.amount("B.x") == 2); CHECK(run.particles().empty()); run.check_invariants();
    });
    test("transport rounds fractional travel up and zero distance to one tick", [] {
        auto doc = transport(); doc["routes"][0]["speed_um_s"] = 3;
        CHECK(Model::compile(doc)->routes[0].travel_ticks == 2);
        doc["compartments"][1]["position"] = {0, 0, 0};
        CHECK(Model::compile(doc)->routes[0].travel_ticks == 1);
    });
    test("feedback signal sequence and inhibitory return reduce emissions", [] {
        auto doc = file_json("examples/feedback.json"); Runtime run(Model::compile(doc));
        run.advance(7); CHECK(run.amount("B.signal") == 0);
        run.advance(1); CHECK(run.amount("B.signal") == 1);
        run.advance(9); CHECK(run.amount("C.protein") == 0);
        run.advance(1); CHECK(run.amount("C.protein") == 1);
        run.advance(9); CHECK(run.amount("A.inhibitor") == 0);
        run.advance(1); CHECK(run.amount("A.inhibitor") == 1);
        run.advance(1); CHECK(run.modules()[0].symbol == 1); // Alphabetical symbols: active, closed, open, resting.
        run.advance(211); run.check_invariants();
        auto coupled = run.state()["firing_counts"][1].get<std::uint64_t>();
        auto& rules = doc["rules"]; rules.erase(rules.begin()); // Remove A.close only.
        Runtime open(Model::compile(doc)); open.advance(240);
        CHECK(coupled < open.state()["firing_counts"][1].get<std::uint64_t>());
    });
    test("atomic input batches and net species ledger", [] {
        Runtime run(Model::compile(basic()));
        run.apply_inputs({{"A.x", -1}, {"A.y", 3}}); CHECK(run.tick() == 0);
        CHECK(run.amount("A.x") == 1); CHECK(run.amount("A.y") == 3); run.check_invariants();
        auto before = run.state(); rejects([&] { run.apply_inputs({{"A.y", 2}, {"A.x", -2}}); }); CHECK(run.state() == before);
        rejects([&] { run.apply_inputs({{"unknown", 2}}); }); CHECK(run.state() == before);
    });
    test("clock overflow is rejected before mutation", [] {
        auto doc = basic(); doc["transitions"] = Json::array(); Runtime run(Model::compile(doc));
        auto cp = run.checkpoint(); cp["state"]["tick"] = max_integer; resign(cp); run.restore(cp);
        auto before = run.state(); rejects([&] { run.advance(1); }); CHECK(run.state() == before);
    });
    test("complete checkpoint with reactions and travelling particles", [] {
        auto doc = transport(false, 4); doc["transitions"][0]["inputs"][0]["weight"] = 1;
        doc["transitions"][0]["outputs"][0]["weight"] = 1; doc["transitions"][0]["delay_ticks"] = 3;
        auto model = Model::compile(doc); Runtime a(model), b(model, 99, ExecutionMode::reference);
        a.advance(4); CHECK(!a.particles().empty()); CHECK(!a.state()["events"].empty());
        b.restore(parse_document(a.checkpoint().dump()));
        for (int i = 0; i < 20; ++i) { a.advance(1); b.advance(1); CHECK(a.state() == b.state()); a.check_invariants(); }
    });
    test("checkpoint rejects mismatched model and profile without replacement", [] {
        auto doc = basic(); Runtime source(Model::compile(doc)); source.advance(1); auto cp = source.checkpoint();
        doc["name"] = "different model"; Runtime target(Model::compile(doc)); auto before = target.state();
        rejects([&] { target.restore(cp); }); CHECK(target.state() == before);
        Runtime same(Model::compile(basic())); before = same.state();
        cp["engine"]["version"] = "future-engine"; resign(cp); rejects([&] { same.restore(cp); }); CHECK(same.state() == before);
        cp = source.checkpoint(); cp["format"] = "unknown"; resign(cp); rejects([&] { same.restore(cp); }); CHECK(same.state() == before);
    });
    test("checkpoint validates causal state beyond checksum", [] {
        Runtime run(Model::compile(basic())); run.advance(1); auto original = run.checkpoint(); auto before = run.state();
        std::vector<std::function<void(Json&)>> corruptions = {
            [](Json& cp) { cp["state"]["marking"][0] = -1; },
            [](Json& cp) { cp["state"]["ledger"]["reacting"][0] = 0; },
            [](Json& cp) { cp["state"]["events"][0]["due"] = 1; },
            [](Json& cp) { cp["state"]["events"][0]["transition"] = 999; },
            [](Json& cp) { cp["state"]["events"].push_back(cp["state"]["events"][0]); },
            [](Json& cp) { cp["state"]["next_event"] = 1; },
            [](Json& cp) { cp["state"]["unknown"] = true; },
            [](Json& cp) { cp["state"]["firing_counts"][0] = 7; }
        };
        for (const auto& corrupt : corruptions) { auto cp = original; corrupt(cp); resign(cp); rejects([&] { run.restore(cp); }); CHECK(run.state() == before); }
    });
    test("diffusion streams are reproducible, isolated and checkpointed", [] {
        auto model = Model::compile(transport(true, 16)); Runtime a(model, 42), b(model, 42), other(model, 43);
        a.advance(7); b.advance(2); b.advance(5); other.advance(7);
        CHECK(a.state() == b.state()); CHECK(a.state() != other.state());
        auto cp = parse_document(a.checkpoint().dump()); b.reset(); b.restore(cp);
        for (int i = 0; i < 30; ++i) { a.advance(1); b.advance(1); CHECK(a.state() == b.state()); }
        auto before = b.state(); cp["state"]["particles"][0]["rng_increment"] = "0000000000000000"; resign(cp);
        rejects([&] { b.restore(cp); }); CHECK(b.state() == before);
        Runtime larger(Model::compile(transport(true, 17)), 42); larger.advance(37);
        for (std::size_t i = 0; i < a.particles().size(); ++i) CHECK(a.particles()[i].position == larger.particles()[i].position);
    });
    test("free 3D diffusion follows mean squared displacement 6Dt", [] {
        Runtime run(Model::compile(transport(true, 8192)), 2026); run.advance(21); // launch, then 20 * 0.1 s.
        CHECK(run.particles().size() == 8192);
        const double analytic = 6 * 2 * 2;
        CHECK(std::abs(mean_square(run) / analytic - 1) < 0.05);
        for (std::size_t d = 0; d < 3; ++d) {
            double mean = 0; for (const auto& p : run.particles()) mean += p.position[d];
            CHECK(std::abs(mean / 8192) < 0.12);
        }
        run.check_invariants();
    });
    test("diffusion time refinement retains the analytic distribution", [] {
        auto doc = transport(true, 4096); Runtime coarse(Model::compile(doc), 312); coarse.advance(21);
        doc["tick_seconds"] = 0.05; Runtime fine(Model::compile(doc), 312); fine.advance(41);
        CHECK(std::abs(mean_square(coarse) / 24 - 1) < 0.07);
        CHECK(std::abs(mean_square(fine) / 24 - 1) < 0.07);
    });
    test("reflecting boundaries survive multiple wall crossings", [] {
        CHECK(reflect(5, -1, 1) == 1); CHECK(reflect(-6, -1, 1) == 0); CHECK(reflect(0.25, -1, 1) == 0.25);
        auto doc = transport(true, 512); doc["space"] = {{"min", {-3, -3, -3}}, {"max", {3, 3, 3}}};
        doc["compartments"][1]["position"] = {2, 0, 0}; doc["routes"][0]["diffusion_um2_s"] = 100;
        Runtime run(Model::compile(doc));
        for (int i = 0; i < 30; ++i) {
            run.advance(1); run.check_invariants();
            for (const auto& p : run.particles()) for (double coordinate : p.position) CHECK(coordinate >= -3 && coordinate <= 3);
        }
    });
    test("observer sampling, mode and definition order cannot change a trajectory", [] {
        auto doc = file_json("examples/feedback.json"), reordered = doc;
        for (auto key : {"places", "transitions", "compartments", "routes", "rules", "modules", "species", "symbols"})
            std::reverse(reordered[key].begin(), reordered[key].end());
        auto a_model = Model::compile(doc), b_model = Model::compile(reordered); CHECK(a_model->hash == b_model->hash);
        Runtime a(a_model), b(b_model, 42, ExecutionMode::reference);
        a.advance(500);
        for (int i = 0; i < 500; ++i) { auto ignored = b.state(); CHECK(!ignored.empty()); b.advance(1); }
        CHECK(a.state() == b.state()); CHECK(a.statistics().guard_evaluations < b.statistics().guard_evaluations);
        CHECK(a.manifest()["engine"].contains("revision")); CHECK(a.manifest()["model_hash"] == a_model->hash);
    });
    test("example model loads and stays balanced", [] {
        Runtime run(Model::compile(file_json("examples/feedback.json")));
        for (int i = 0; i < 200; ++i) { run.advance(1); run.check_invariants(); }
        CHECK(run.statistics().firings > 20);
    });
    std::cout << passed << " passed, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
