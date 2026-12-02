#include "simcell/runtime.hpp"
#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace simcell;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x))                                                                                                      \
            throw std::runtime_error(std::string("check failed: ") + #x + " at " + std::to_string(__LINE__));          \
    } while (false)
namespace {
Json basic(std::size_t n = 4, bool mixed = false, double length = 4) {
    return {{"schema", "simcell.model.v2"},
            {"name", "Field hand case"},
            {"units", {{"time", "s"}, {"length", "um"}, {"amount", "molecule"}, {"concentration", "molecule/um3"}}},
            {"tick_seconds", .01},
            {"space", {{"min", {0, 0, 0}}, {"max", {length, 1, 1}}}},
            {"species", {"x", "y"}},
            {"symbols", {"off", "on"}},
            {"field_grid", {{"shape", {n, 1, 1}}}},
            {"fields",
             Json::array({{{"species", "x"}, {"diffusion_um2_s", .1}}, {{"species", "y"}, {"diffusion_um2_s", .2}}})},
            {"domains", Json::array({{{"id", "world"},
                                      {"mode", mixed ? "mixed" : "spatial"},
                                      {"min", {0, 0, 0}},
                                      {"max", {length, 1, 1}},
                                      {"initial", Json::array({{{"species", "x"}, {"amount", 4}}})}}})},
            {"membranes", Json::array()},
            {"compartments",
             Json::array({{{"id", "A"}, {"domain", "world"}, {"position", {.125, .5, .5}}, {"volume_um3", 1}}})},
            {"places", Json::array()},
            {"transitions", Json::array()},
            {"rules", Json::array()},
            {"modules", Json::array()},
            {"routes", Json::array()}};
}
Json two_rooms(bool permeable = true) {
    auto d = basic(4, true);
    d["domains"][0]["initial"] = Json::array();
    d["domains"].push_back(
        {{"id", "cell"},
         {"parent", "world"},
         {"mode", "mixed"},
         {"min", {1, 0, 0}},
         {"max", {3, 1, 1}},
         {"initial", Json::array({{{"species", "x"}, {"amount", 1}}, {{"species", "y"}, {"amount", 1}}})}});
    Json permeability{{"species", "x"}, {"um_s", permeable ? .25 : 0}};
    Json membrane{{"id", "surface"}, {"inside", "cell"}, {"outside", "world"}};
    membrane["permeability"] = Json::array({permeability});
    d["membranes"] = Json::array({membrane});
    d["compartments"][0]["domain"] = "cell";
    d["compartments"][0]["position"] = {1.5, .5, .5};
    return d;
}
Json source(const char *name, const char *comp = "A") {
    return {{"id", name},
            {"compartment", comp},
            {"delay_ticks", 1},
            {"field_outputs", Json::array({{{"domain", "world"}, {"species", "x"}, {"weight", 1}}})}};
}
void rejects(const std::function<void()> &f) {
    bool bad = false;
    try {
        f();
    } catch (const std::exception &) {
        bad = true;
    }
    CHECK(bad);
}
std::size_t field(const Runtime &r, const char *s = "x") {
    return r.model().field_layout.field_index(s, r.model().species);
}
std::size_t domain(const Runtime &r, const char *d = "world") { return r.model().field_layout.domain_index(d); }
void resign(Json &v) {
    v.erase("checksum");
    v["checksum"] = fingerprint(v);
}
} // namespace
int main() {
    int failures = 0, passed = 0;
    auto test = [&](const char *name, const std::function<void()> &f) {
        try {
            f();
            ++passed;
            std::cout << "PASS " << name << '\n';
        } catch (const std::exception &e) {
            ++failures;
            std::cerr << "FAIL " << name << ": " << e.what() << '\n';
        }
    };
    test("accessible volumes exclude children and mixed nodes share amounts", [] {
        auto m = Model::compile(two_rooms());
        CHECK(m->field_layout.domains[m->field_layout.domain_index("cell")].volume == 2);
        CHECK(m->field_layout.domains[m->field_layout.domain_index("world")].volume == 2);
        CHECK(m->field_layout.node_volume.size() == 2);
        Runtime r(m);
        CHECK(r.fields().domain_amount(field(r), domain(r, "cell")) == field_quantum);
        r.check_invariants();
    });
    test("volume doubling halves concentration and uM conversion has exact boundary", [] {
        Runtime a(Model::compile(basic(4, true))), b(Model::compile(basic(4, true, 8)));
        ConcentrationGuard g;
        g.field = field(a);
        g.domain = domain(a);
        CHECK(a.fields().concentration(g) == 1);
        CHECK(b.fields().concentration(g) == .5);
        auto doc = basic(1, true, 1);
        doc["units"]["concentration"] = "uM";
        doc["domains"][0]["initial"][0]["amount"] = 602.214076;
        doc["transitions"].push_back(source("make"));
        doc["transitions"][0]["concentrations"] = Json::array({{{"domain", "world"}, {"species", "x"}, {"min", 1.0}}});
        Runtime r(Model::compile(doc));
        CHECK(std::abs(r.fields().concentration(r.model().transitions[0].concentrations[0]) - 1) < 1e-12);
        r.advance(1);
        CHECK(r.state()["firing_counts"][0] == 1);
    });
    test("two independent producers feed unaddressed sensor with old-state L barrier", [] {
        auto doc = basic(4, true);
        doc["domains"][0]["initial"] = Json::array();
        doc["compartments"].push_back(
            {{"id", "B"}, {"domain", "world"}, {"position", {3.5, .5, .5}}, {"volume_um3", 1}});
        doc["transitions"] = Json::array({source("p1"), source("p2", "B")});
        doc["modules"] = Json::array({{{"id", 1}, {"compartment", "A"}, {"symbol", "off"}}});
        doc["rules"] =
            Json::array({{{"id", "sense"},
                          {"compartment", "A"},
                          {"symbol", "off"},
                          {"concentrations", Json::array({{{"domain", "world"}, {"species", "x"}, {"min", .5}}})},
                          {"successors", Json::array({{{"symbol", "on"}}})}}});
        Runtime r(Model::compile(doc));
        r.advance(1);
        CHECK(r.fields().domain_amount(field(r), domain(r)) == 2 * field_quantum);
        CHECK(r.model().symbols[r.modules()[0].symbol] == "off");
        r.advance(1);
        CHECK(r.model().symbols[r.modules()[0].symbol] == "on");
        r.check_invariants();
    });
    test("field inputs reserve atomically and delayed conversion balances species", [] {
        auto doc = basic(1, true, 1);
        doc["domains"][0]["initial"][0]["amount"] = 1;
        auto t = source("convert");
        t.erase("field_outputs");
        t["delay_ticks"] = 3;
        t["field_inputs"] = Json::array({{{"domain", "world"}, {"species", "x"}, {"weight", 1}}});
        t["field_outputs"] = Json::array({{{"domain", "world"}, {"species", "y"}, {"weight", 1}}});
        doc["transitions"] = Json::array({t});
        auto other = t;
        other["id"] = "other";
        doc["transitions"].push_back(other);
        Runtime r(Model::compile(doc));
        r.advance(1);
        CHECK(r.state()["ledger"]["reacting"][0] == 1);
        CHECK(r.state()["firing_counts"] == Json::array({1, 0}));
        CHECK(r.fields().domain_amount(field(r), domain(r)) == 0);
        r.advance(2);
        CHECK(r.fields().domain_amount(field(r, "y"), domain(r)) == field_quantum);
        r.check_invariants();
    });
    test("impermeable and species-selective membrane conserves exact quanta", [] {
        Runtime closed(Model::compile(two_rooms(false))), open(Model::compile(two_rooms()));
        closed.advance(200);
        open.advance(200);
        CHECK(closed.fields().domain_amount(field(closed), domain(closed, "cell")) == field_quantum);
        CHECK(open.fields().domain_amount(field(open, "y"), domain(open, "cell")) == field_quantum);
        CHECK(open.fields().domain_amount(field(open), domain(open, "cell")) < field_quantum);
        CHECK(open.fields().totals() == std::vector<Count>({field_quantum, field_quantum}));
        open.check_invariants();
    });
    test("two-room exchange agrees with analytic exponential below one percent", [] {
        Runtime r(Model::compile(two_rooms()));
        r.advance(200);
        double amount = static_cast<double>(r.fields().domain_amount(field(r), domain(r, "cell"))) / field_quantum;
        double expected = .5 * (1 + std::exp(-.5 * 2));
        CHECK(std::abs(amount - expected) / expected < .01);
        std::cout << "  two-room relative error " << std::abs(amount - expected) / expected << '\n';
    });
    test("spatial Neumann diffusion converges for a cosine profile", [] {
        std::vector<double> errors;
        for (std::size_t n : {4U, 8U, 16U}) {
            auto d = basic(n, false, 1);
            d["tick_seconds"] = .0001;
            d["domains"][0]["initial"] = Json::array();
            d["field_seeds"] = Json::array();
            for (std::size_t i = 0; i < n; ++i) {
                double x = (static_cast<double>(i) + .5) / static_cast<double>(n);
                d["field_seeds"].push_back(
                    {{"domain", "world"},
                     {"species", "x"},
                     {"position", {x, .5, .5}},
                     {"amount", (1 + .25 * std::cos(std::numbers::pi * x)) / static_cast<double>(n)}});
            }
            Runtime r(Model::compile(d));
            const auto initial = r.fields().totals();
            r.advance(1000);
            CHECK(r.fields().totals() == initial);
            double error = 0;
            auto q = r.state()["field_state"]["amounts"][0];
            for (std::size_t i = 0; i < n; ++i) {
                double x = (static_cast<double>(i) + .5) / static_cast<double>(n),
                       expected = 1 + .25 * std::cos(std::numbers::pi * x) *
                                          std::exp(-.1 * std::numbers::pi * std::numbers::pi * .1);
                double c = q[i].get<double>() / field_quantum * static_cast<double>(n);
                error += (c - expected) * (c - expected);
            }
            errors.push_back(std::sqrt(error / static_cast<double>(n)));
        }
        CHECK(errors[1] < errors[0]);
        CHECK(errors[2] < errors[1]);
        CHECK(errors[2] < .02);
        std::cout << "  cosine L2 errors " << errors[0] << ' ' << errors[1] << ' ' << errors[2] << '\n';
    });
    test("time refinement reduces analytic two-room exchange error", [] {
        std::vector<double> errors;
        const double expected = .5 * (1 + std::exp(-1.0));
        for (auto ticks : {50U, 100U, 200U}) {
            auto d = two_rooms();
            d["tick_seconds"] = 2.0 / ticks;
            Runtime r(Model::compile(d));
            r.advance(ticks);
            const double amount =
                static_cast<double>(r.fields().domain_amount(field(r), domain(r, "cell"))) / field_quantum;
            errors.push_back(std::abs(amount - expected));
            CHECK(r.fields().totals() == std::vector<Count>({field_quantum, field_quantum}));
        }
        CHECK(errors[1] < errors[0]);
        CHECK(errors[2] < errors[1]);
        std::cout << "  time errors " << errors[0] << ' ' << errors[1] << ' ' << errors[2] << '\n';
    });
    test("cosine time refinement converges to the exact fixed-grid diffusion mode", [] {
        const std::size_t n = 16;
        const double scale = 10000;
        const double discrete_rate = 4 * .1 * n * n * std::pow(std::sin(std::numbers::pi / (2 * n)), 2);
        std::vector<double> errors;
        for (auto ticks : {50U, 100U, 200U}) {
            auto d = basic(n, false, 1);
            d["tick_seconds"] = .1 / ticks;
            d["domains"][0]["initial"] = Json::array();
            d["field_seeds"] = Json::array();
            for (std::size_t i = 0; i < n; ++i) {
                const double x = (static_cast<double>(i) + .5) / n;
                d["field_seeds"].push_back({{"domain", "world"},
                                            {"species", "x"},
                                            {"position", {x, .5, .5}},
                                            {"amount", scale * (1 + .25 * std::cos(std::numbers::pi * x)) / n}});
            }
            Runtime r(Model::compile(d));
            CHECK(r.model().field_layout.substeps == 1);
            r.advance(ticks);
            const auto amounts = r.state()["field_state"]["amounts"][0];
            double error = 0;
            for (std::size_t i = 0; i < n; ++i) {
                const double x = (static_cast<double>(i) + .5) / n;
                const double expected = 1 + .25 * std::cos(std::numbers::pi * x) * std::exp(-discrete_rate * .1);
                const double c = amounts[i].get<double>() / field_quantum * n / scale;
                error += (c - expected) * (c - expected);
            }
            errors.push_back(std::sqrt(error / n));
        }
        CHECK(errors[1] < errors[0]);
        CHECK(errors[2] < errors[1]);
        CHECK(errors[2] < .02);
        std::cout << "  cosine time normalized L2 errors " << errors[0] << ' ' << errors[1] << ' ' << errors[2] << '\n';
    });
    test("subquantum membrane flux accumulates and resumes without losing residuals", [] {
        auto d = two_rooms();
        d["membranes"][0]["permeability"][0]["um_s"] = 1e-7;
        auto m = Model::compile(d);
        Runtime a(m), b(m);
        a.advance(731);
        b.restore(a.checkpoint());
        a.advance(1269);
        b.advance(1269);
        CHECK(a.state() == b.state());
        const auto transferred = a.fields().domain_amount(field(a), domain(a, "world"));
        CHECK(transferred >= 1 && transferred <= 2);
        CHECK(a.fields().totals() == std::vector<Count>({field_quantum, field_quantum}));
    });
    test("sensor minimum is inclusive and maximum exclusive at quantum precision", [] {
        auto d = basic(1, true, 1);
        d["domains"][0]["initial"][0]["amount"] = 1;
        auto t = source("sense");
        t["concentrations"] = Json::array({{{"domain", "world"}, {"species", "x"}, {"min", 1.0}, {"max", 2.0}}});
        d["transitions"] = Json::array({t});
        Runtime r(Model::compile(d));
        const auto &g = r.model().transitions[0].concentrations[0];
        CHECK(r.fields().accepts(g));
        r.apply_inputs({parse_input({{"domain", "world"}, {"species", "x"}, {"delta", -.000001}})});
        CHECK(!r.fields().accepts(g));
        r.apply_inputs({parse_input({{"domain", "world"}, {"species", "x"}, {"delta", 1.000001}})});
        CHECK(!r.fields().accepts(g));
        r.apply_inputs({parse_input({{"domain", "world"}, {"species", "x"}, {"delta", -.000001}})});
        CHECK(r.fields().accepts(g));
    });
    test("constant spatial concentration remains stationary and substeps prevent negative amounts", [] {
        auto d = basic(16, false, 4);
        d["tick_seconds"] = 1;
        Runtime r(Model::compile(d));
        auto before = r.fields().state()["amounts"];
        CHECK(r.model().field_layout.substeps > 1);
        r.advance(100);
        CHECK(r.fields().state()["amounts"] == before);
        r.check_invariants();
    });
    test("L concentration hysteresis holds state between separate thresholds", [] {
        auto d = basic(1, true, 1);
        d["domains"][0]["initial"][0]["amount"] = 1.2;
        d["modules"] = Json::array({{{"id", 1}, {"compartment", "A"}, {"symbol", "off"}}});
        d["rules"] =
            Json::array({{{"id", "close"},
                          {"compartment", "A"},
                          {"symbol", "off"},
                          {"concentrations", Json::array({{{"domain", "world"}, {"species", "x"}, {"min", 1.2}}})},
                          {"successors", Json::array({{{"symbol", "on"}}})}},
                         {{"id", "open"},
                          {"compartment", "A"},
                          {"symbol", "on"},
                          {"concentrations", Json::array({{{"domain", "world"}, {"species", "x"}, {"max", .6}}})},
                          {"successors", Json::array({{{"symbol", "off"}}})}}});
        Runtime r(Model::compile(d));
        auto symbol = [&] { return r.model().symbols[r.modules()[0].symbol]; };
        r.advance(1);
        CHECK(symbol() == "on");
        for (auto amount : {-.3, -.3}) {
            r.apply_inputs({parse_input({{"domain", "world"}, {"species", "x"}, {"delta", amount}})});
            r.advance(1);
            CHECK(symbol() == "on");
        }
        r.apply_inputs({parse_input({{"domain", "world"}, {"species", "x"}, {"delta", -.000001}})});
        r.advance(1);
        CHECK(symbol() == "off");
    });
    test("active membrane export preserves inside plus outside and records flux", [] {
        auto d = two_rooms(false);
        auto t = source("export");
        t["field_inputs"] = Json::array({{{"domain", "cell"}, {"species", "x"}, {"weight", 1}}});
        t["field_outputs"] =
            Json::array({{{"domain", "world"}, {"species", "x"}, {"weight", 1}, {"membrane", "surface"}}});
        d["transitions"] = Json::array({t});
        Runtime r(Model::compile(d));
        r.advance(1);
        CHECK(r.fields().domain_amount(field(r), domain(r, "cell")) == 0);
        CHECK(r.fields().domain_amount(field(r), domain(r)) == field_quantum);
        CHECK(r.state()["field_state"]["membrane_net"][0][0] == field_quantum);
        r.check_invariants();
    });
    test("repeat split reference canonical order and checkpoint retain complete field trajectory", [] {
        auto d = two_rooms(), reversed = d;
        std::reverse(reversed["domains"].begin(), reversed["domains"].end());
        std::reverse(reversed["fields"].begin(), reversed["fields"].end());
        auto m = Model::compile(d), n = Model::compile(reversed);
        CHECK(m->hash == n->hash);
        Runtime a(m), b(n), c(m, 42, ExecutionMode::reference);
        a.advance(131);
        b.advance(7);
        b.advance(124);
        c.advance(131);
        CHECK(a.state() == b.state());
        CHECK(a.state() == c.state());
        auto cp = a.checkpoint();
        a.advance(169);
        b.restore(cp);
        b.advance(169);
        CHECK(a.state() == b.state());
        b.reset();
        b.advance(300);
        CHECK(a.state() == b.state());
        auto broken = cp;
        broken["state"]["field_state"]["amounts"][0][0] = 42;
        resign(broken);
        auto old = b.state();
        rejects([&] { b.restore(broken); });
        CHECK(b.state() == old);
    });
    test("fractional external doses are exact atomic and checkpointed", [] {
        Runtime r(Model::compile(two_rooms(false)));
        auto old = r.state();
        auto add = parse_input({{"domain", "cell"}, {"species", "x"}, {"delta", .125}});
        r.apply_inputs({add});
        CHECK(r.fields().domain_amount(field(r), domain(r, "cell")) == 1125000);
        r.check_invariants();
        auto after = r.state();
        rejects([&] { r.apply_inputs({add, parse_input({{"domain", "cell"}, {"species", "x"}, {"delta", -100}})}); });
        CHECK(r.state() == after);
        auto cp = r.checkpoint();
        r.advance(20);
        r.restore(cp);
        CHECK(r.state() == after);
        CHECK(old != after);
    });
    test("invalid geometry units stability references and quantities reject", [] {
        auto d = two_rooms();
        d["domains"][1]["min"][0] = 1.25;
        rejects([&] { Model::compile(d); });
        d = two_rooms();
        d["domains"][1]["parent"] = "cell";
        rejects([&] { Model::compile(d); });
        d = basic();
        d["field_grid"]["shape"][0] = 129;
        rejects([&] { Model::compile(d); });
        d = basic();
        d["fields"][0]["diffusion_um2_s"] = 1e20;
        rejects([&] { Model::compile(d); });
        d = basic();
        d["domains"][0]["initial"][0]["amount"] = -1;
        rejects([&] { Model::compile(d); });
        d = basic();
        d["units"]["concentration"] = "mg/L";
        rejects([&] { Model::compile(d); });
        d = basic();
        d["compartments"][0]["domain"] = "missing";
        rejects([&] { Model::compile(d); });
        d = two_rooms();
        auto overlapping = d["domains"][1];
        overlapping["id"] = "overlap";
        d["domains"].push_back(overlapping);
        rejects([&] { Model::compile(d); });
        d = two_rooms();
        d["domains"][1]["min"] = d["space"]["min"];
        d["domains"][1]["max"] = d["space"]["max"];
        rejects([&] { Model::compile(d); }); // Parent loses all accessible volume.
        d = two_rooms();
        d["membranes"][0]["inside"] = "missing";
        rejects([&] { Model::compile(d); });
        d = basic();
        d["field_grid"]["shape"] = {128, 128, 8};
        rejects([&] { Model::compile(d); });
        d = basic();
        d["field_grid"]["shape"] = {128, 64, 8};
        d["fields"] = Json::array();
        d["species"] = Json::array();
        d["domains"][0]["initial"] = Json::array();
        for (int i = 0; i < 9; ++i) {
            auto name = "s" + std::to_string(i);
            d["species"].push_back(name);
            d["fields"].push_back({{"species", name}, {"diffusion_um2_s", 0}});
        }
        rejects([&] { Model::compile(d); }); // 589824 amount entries exceed the budget.
        d = two_rooms(false);
        d["transitions"] = Json::array(
            {{{"id", "large.source"},
              {"compartment", "A"},
              {"delay_ticks", 1},
              {"field_outputs", Json::array({{{"domain", "cell"}, {"species", "x"}, {"weight", 4503599627LL}},
                                             {{"domain", "cell"}, {"species", "y"}, {"weight", 4503599627LL}}})}}});
        Runtime r(Model::compile(d));
        rejects([&] { r.advance(1); }); // Each field fits, their combined amount exceeds 2^53-1 quanta.
        CHECK(r.failed());
        rejects([&] { r.checkpoint(); });
        r.reset();
        r.check_invariants();
    });
    test("cross-domain vesicles require a complete ordered membrane chain", [] {
        auto d = two_rooms(false);
        d["compartments"].push_back({{"id", "B"}, {"domain", "world"}, {"position", {3.5, .5, .5}}, {"volume_um3", 1}});
        d["places"] = Json::array({{{"id", "A.x"}, {"compartment", "A"}, {"species", "x"}, {"initial", 1}},
                                   {{"id", "B.x"}, {"compartment", "B"}, {"species", "x"}, {"initial", 0}}});
        d["routes"] = Json::array(
            {{{"id", "export"}, {"kind", "directed"}, {"source", "A"}, {"target", "B"}, {"speed_um_s", 100}}});
        rejects([&] { Model::compile(d); });
        d["routes"][0]["membranes"] = {"surface", "surface"};
        rejects([&] { Model::compile(d); });
        d["routes"][0]["membranes"] = {"surface"};
        d["transitions"] =
            Json::array({{{"id", "ship"},
                          {"compartment", "A"},
                          {"delay_ticks", 1},
                          {"inputs", Json::array({{{"place", "A.x"}, {"weight", 1}}})},
                          {"outputs", Json::array({{{"place", "B.x"}, {"weight", 1}, {"route", "export"}}})}}});
        Runtime r(Model::compile(d));
        r.advance(3);
        CHECK(r.state()["field_state"]["membrane_net"][0][0] == field_quantum);
        CHECK(r.state()["marking"][1] == 1);
        r.check_invariants();
    });
    std::cout << passed << " field groups passed, " << failures << " failed\n";
    return failures ? 1 : 0;
}
