#include "simcell/runtime.hpp"
#include <algorithm>
#include <charconv>
#include <iomanip>
#include <set>
#include <sstream>
#if defined(__GLIBC__)
#include <gnu/libc-version.h>
#endif

#ifndef SIMCELL_REVISION
#define SIMCELL_REVISION "unversioned"
#endif

namespace simcell {
namespace {
std::string hex64(std::uint64_t word) {
    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << word;
    return out.str();
}
std::uint64_t read_hex64(const Json& value) {
    require(value.is_string(), "RNG word must be a hexadecimal string");
    auto word = value.get<std::string>();
    std::uint64_t result{};
    auto parsed = std::from_chars(word.data(), word.data() + word.size(), result, 16);
    require(word.size() == 16 && parsed.ec == std::errc{} && parsed.ptr == word.data() + word.size(), "invalid RNG word");
    return result;
}
void exact_fields(const Json& object, std::initializer_list<const char*> fields) {
    require(object.is_object() && object.size() == fields.size(), "invalid checkpoint object fields");
    for (auto field : fields) require(object.contains(field), std::string("missing checkpoint field: ") + field);
}
template<class T>
std::vector<T> counters(const Json& value, std::size_t expected, const char* label) {
    require(value.is_array() && value.size() == expected, std::string(label) + ": incorrect array size");
    std::vector<T> result;
    for (const auto& entry : value) result.push_back(static_cast<T>(natural(entry, label)));
    return result;
}
std::size_t index(const Json& value, std::size_t size, const char* label) {
    auto result = natural(value, label);
    require(result < size, std::string(label) + ": invalid index");
    return static_cast<std::size_t>(result);
}
} // namespace

Json Runtime::state() const {
    Json modules = Json::array(), particles = Json::array(), events = Json::array();
    for (const auto& m : modules_)
        modules.push_back({{"id", m.id}, {"compartment", m.compartment}, {"symbol", m.symbol}, {"value", m.value}, {"age", m.age}});
    for (const auto& p : particles_)
        particles.push_back({{"id", p.id}, {"route", p.route}, {"place", p.place}, {"amount", p.amount},
            {"departed", p.departed}, {"arrival", p.arrival}, {"position", p.position},
            {"rng_state", hex64(p.rng_state)}, {"rng_increment", hex64(p.rng_increment)}});
    auto pending = events_;
    while (!pending.empty()) {
        const auto& e = pending.top();
        events.push_back({{"due", e.due}, {"id", e.id}, {"transition", e.transition}});
        pending.pop();
    }
    Json result{{"tick", tick_}, {"next_module", next_module_}, {"next_particle", next_particle_}, {"next_event", next_event_},
        {"marking", marking_}, {"next_ready", next_ready_}, {"firing_counts", firing_counts_},
        {"ledger", {{"reacting", reacting_}, {"produced", produced_}, {"consumed", consumed_},
                    {"external_in", external_in_}, {"external_out", external_out_}}},
        {"modules", modules}, {"particles", particles}, {"events", events}};
    if (model_->spatial) {
        result["field_state"] = fields_.state();
        Json sensors=Json::array();
        auto describe=[&](const auto& entry,const char*kind) {
            for(const auto&g:entry.concentrations) {
                const auto&l=model_->field_layout;
                const double volume=g.node==no_index?l.domains[g.domain].volume:l.node_volume[g.node];
                const double factor=static_cast<double>(field_quantum)*volume*l.concentration_factor;
                sensors.push_back({{"id",entry.id},{"kind",kind},{"compartment",entry.compartment},{"field",g.field},
                    {"domain",g.domain},{"sample",g.node==no_index?"mean":"local"},{"value",fields_.concentration(g)},
                    {"min",static_cast<double>(g.minimum)/factor},{"max",g.has_maximum?Json(static_cast<double>(g.maximum)/factor):Json(nullptr)},
                    {"passed",fields_.accepts(g)}});
            }
        };
        for(const auto&t:model_->transitions) describe(t,"transition");
        for(const auto&r:model_->rules) describe(r,"rule");
        result["sensors"]=std::move(sensors);
    }
    return result;
}
Json Runtime::manifest() const {
#ifdef _MSC_VER
    const std::string compiler = "MSVC " + std::to_string(_MSC_FULL_VER);
#else
    const std::string compiler = __VERSION__;
#endif
#if defined(__x86_64__) || defined(_M_X64)
    const std::string architecture = "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    const std::string architecture = "aarch64";
#else
    const std::string architecture = "other";
#endif
#if defined(__GLIBC__)
    const std::string math_runtime = std::string("glibc-") + gnu_get_libc_version();
#elif defined(_MSC_VER)
    const std::string math_runtime = "MSVC-CRT";
#else
    const std::string math_runtime = "system-libm";
#endif
#ifdef _WIN32
    const std::string platform = "windows";
#elif defined(__APPLE__)
    const std::string platform = "macos";
#else
    const std::string platform = "linux";
#endif
#ifdef NDEBUG
    const std::string build = "release";
#else
    const std::string build = "debug";
#endif
    Json transition_ids = Json::array();
    for (const auto& t : model_->transitions) transition_ids.push_back(t.id);
    Json result{{"engine", {{"version", model_->spatial ? "simcell-native-0.2.0" : engine_version}, {"revision", SIMCELL_REVISION}, {"compiler", compiler},
                        {"platform", platform}, {"architecture", architecture}, {"math_runtime", math_runtime},
                        {"build", build}, {"pointer_bits", sizeof(void*) * 8}}},
        {"profile", model_->spatial ? "conservative-fields-quanta-v1" : model_->has_diffusion() ? "brownian-pcg32-v1" : "discrete-ticks-v1"},
        {"model_hash", model_->hash}, {"tick_seconds", model_->tick_seconds}, {"seed", seed_},
        {"mode", mode_ == ExecutionMode::indexed ? "indexed" : "reference"},
        {"rng", model_->has_diffusion() ? "pcg-xsh-rr-64-32/box-muller-no-cache-v1" : "unused"},
        {"units", model_->document.at("units")}, {"transition_ids", transition_ids},
        {"equality", model_->has_diffusion() ? "exact within recorded engine profile" : "exact integer causal state; spatial doubles within recorded profile"}};
    if(model_->spatial) { result["field_layout"]=model_->field_layout.metadata; result["equality"]="exact quanta and saved flux residuals within recorded serial engine profile"; }
    return result;
}
Json Runtime::checkpoint() const {
    require(!failed_, "cannot checkpoint a failed run; reset or restore first");
    check_invariants();
    auto info = manifest();
    Json result{{"format", "simcell.checkpoint.v1"}, {"engine", info["engine"]},
        {"model_hash", model_->hash}, {"model", model_->document}, {"profile", info["profile"]},
        {"seed", seed_}, {"state", state()}};
    result["checksum"] = fingerprint(result);
    return result;
}
void Runtime::restore(const Json& checkpoint) {
    exact_fields(checkpoint, {"format", "engine", "model_hash", "model", "profile", "seed", "state", "checksum"});
    require(checkpoint["format"] == "simcell.checkpoint.v1", "unsupported checkpoint schema");
    auto body = checkpoint;
    body.erase("checksum");
    require(checkpoint["checksum"] == fingerprint(body), "checkpoint checksum mismatch");
    auto info = manifest();
    require(checkpoint["engine"] == info["engine"] && checkpoint["profile"] == info["profile"], "incompatible checkpoint engine profile");
    require(checkpoint["model_hash"] == model_->hash && checkpoint["model"] == model_->document, "checkpoint model mismatch");
    Runtime candidate(model_, natural(checkpoint.at("seed"), "checkpoint seed"), mode_);
    candidate.load_state(checkpoint.at("state"));
    candidate.check_invariants();
    candidate.invalidate_cache(); // Caches are derived, never authoritative continuation state.
    *this = std::move(candidate);
}
void Runtime::load_state(const Json& state) {
    if(model_->spatial) exact_fields(state, {"tick", "next_module", "next_particle", "next_event", "marking", "next_ready", "firing_counts", "ledger", "modules", "particles", "events", "field_state", "sensors"});
    else exact_fields(state, {"tick", "next_module", "next_particle", "next_event", "marking", "next_ready", "firing_counts", "ledger", "modules", "particles", "events"});
    tick_ = natural(state.at("tick"), "tick");
    next_module_ = natural(state.at("next_module"), "next_module", true);
    next_particle_ = natural(state.at("next_particle"), "next_particle", true);
    next_event_ = natural(state.at("next_event"), "next_event", true);
    if (!model_->initial_modules.empty()) require(next_module_ > model_->initial_modules.back().id, "module ID allocator moved backwards");
    marking_ = counters<Count>(state.at("marking"), model_->places.size(), "marking");
    next_ready_ = counters<Tick>(state.at("next_ready"), model_->transitions.size(), "next_ready");
    firing_counts_ = counters<std::uint64_t>(state.at("firing_counts"), model_->transitions.size(), "firing_counts");
    const auto& ledger = state.at("ledger");
    exact_fields(ledger, {"reacting", "produced", "consumed", "external_in", "external_out"});
    reacting_ = counters<Count>(ledger.at("reacting"), model_->species.size(), "reacting");
    produced_ = counters<Count>(ledger.at("produced"), model_->species.size(), "produced");
    consumed_ = counters<Count>(ledger.at("consumed"), model_->species.size(), "consumed");
    external_in_ = counters<Count>(ledger.at("external_in"), model_->species.size(), "external_in");
    external_out_ = counters<Count>(ledger.at("external_out"), model_->species.size(), "external_out");
    require(state.at("modules").is_array() && state["modules"].size() <= model_->max_modules, "invalid module array");
    modules_.clear();
    Id previous = 0;
    for (const auto& m : state["modules"]) {
        exact_fields(m, {"id", "compartment", "symbol", "value", "age"});
        Module module{natural(m.at("id"), "module ID", true), index(m.at("compartment"), model_->compartments.size(), "module compartment"),
            index(m.at("symbol"), model_->symbols.size(), "module symbol"), integer(m.at("value"), "module value"), natural(m.at("age"), "module age")};
        require(module.id > previous && module.id < next_module_, "module IDs must be unique, sorted and allocated");
        previous = module.id;
        modules_.push_back(module);
    }
    require(state.at("particles").is_array() && state["particles"].size() <= model_->max_particles, "invalid particle array");
    particles_.clear();
    previous = 0;
    for (const auto& p : state["particles"]) {
        exact_fields(p, {"id", "route", "place", "amount", "departed", "arrival", "position", "rng_state", "rng_increment"});
        Particle particle;
        particle.id = natural(p.at("id"), "particle ID", true);
        require(particle.id > previous && particle.id < next_particle_, "particle IDs must be unique, sorted and allocated");
        previous = particle.id;
        particle.route = index(p.at("route"), model_->routes.size(), "particle route");
        particle.place = index(p.at("place"), model_->places.size(), "particle place");
        particle.amount = static_cast<Count>(natural(p.at("amount"), "particle amount", true));
        particle.departed = natural(p.at("departed"), "departure", true);
        particle.arrival = natural(p.at("arrival"), "arrival");
        particle.rng_state = read_hex64(p.at("rng_state"));
        particle.rng_increment = read_hex64(p.at("rng_increment"));
        require(p.at("position").is_array() && p["position"].size() == 3, "invalid particle position");
        for (std::size_t d = 0; d < 3; ++d) {
            particle.position[d] = finite_number(p["position"][d], "particle coordinate");
            require(particle.position[d] >= model_->space_min[d] && particle.position[d] <= model_->space_max[d], "particle outside space");
        }
        const auto& route = model_->routes[particle.route];
        require(model_->places[particle.place].compartment == route.target && particle.departed <= tick_, "invalid particle destination/departure");
        if (route.kind == TransportKind::directed) {
            require(route.travel_ticks <= max_integer - particle.departed && particle.arrival == particle.departed + route.travel_ticks && particle.arrival > tick_, "invalid directed arrival");
            require(particle.rng_state == 0 && particle.rng_increment == 0, "directed particle has RNG state");
            const double ratio = static_cast<double>(tick_ - particle.departed) / static_cast<double>(route.travel_ticks);
            for (std::size_t d = 0; d < 3; ++d) {
                const double start = model_->compartments[route.source].position[d];
                require(particle.position[d] == start + ratio * (model_->compartments[route.target].position[d] - start), "directed position does not match clock");
            }
        } else {
            require(particle.amount == 1 && particle.arrival == 0 && particle.rng_increment == ((particle.id << 1U) | 1U), "invalid diffusive particle/RNG stream");
        }
        particles_.push_back(particle);
    }
    require(state.at("events").is_array(), "invalid event array");
    events_ = {};
    std::set<Id> event_ids;
    std::vector<std::uint64_t> pending(model_->transitions.size());
    for (const auto& e : state["events"]) {
        exact_fields(e, {"due", "id", "transition"});
        ReactionEvent event{natural(e.at("due"), "event due", true), natural(e.at("id"), "event ID", true), index(e.at("transition"), model_->transitions.size(), "event transition")};
        require(event.id < next_event_ && event_ids.insert(event.id).second, "invalid/repeated event ID");
        const auto delay = model_->transitions[event.transition].delay;
        require(event.due > tick_ && event.due >= delay && event.due - delay < tick_, "event time outside valid interval");
        ++pending[event.transition];
        events_.push(event);
    }
    std::uint64_t firings = 0;
    for (std::size_t i = 0; i < firing_counts_.size(); ++i) {
        require(firing_counts_[i] <= tick_ && pending[i] <= firing_counts_[i] && firing_counts_[i] <= max_integer - firings, "invalid firing count");
        firings += firing_counts_[i];
        const auto period = model_->transitions[i].period;
        if (firing_counts_[i] == 0) require(next_ready_[i] == 0, "unused transition has a cooldown");
        else require(next_ready_[i] >= period && next_ready_[i] - period < tick_, "invalid transition cooldown");
    }
    require(next_event_ == firings + 1, "event allocator disagrees with firing counts");
    if(model_->spatial) fields_.restore(state.at("field_state"));
    total_quanta_ = model_->spatial ? measure_total_quanta() : 0;
    require(this->state() == state, "noncanonical checkpoint state");
}
} // namespace simcell
