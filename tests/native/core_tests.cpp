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
    test("example model loads and stays balanced", [] {
        Runtime run(Model::compile(file_json("examples/feedback.json")));
        for (int i = 0; i < 200; ++i) { run.advance(1); run.check_invariants(); }
        CHECK(run.statistics().firings > 20);
    });
    std::cout << passed << " passed, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
