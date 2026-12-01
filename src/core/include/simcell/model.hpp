#pragma once

#include <nlohmann/json.hpp>
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace simcell {
using Json = nlohmann::json;
using Count = std::int64_t;
using Tick = std::uint64_t;
using Id = std::uint64_t;
using Vec3 = std::array<double, 3>;
inline constexpr std::uint64_t max_integer = 9007199254740991ULL;
inline constexpr const char* engine_version = "simcell-native-0.1.0";
inline constexpr std::size_t no_index = static_cast<std::size_t>(-1);

Json parse_document(const std::string& text);
std::string fingerprint(const Json& value); // FNV-1a64, deterministic, not cryptographic.
std::uint64_t natural(const Json& value, const std::string& context, bool positive = false);
std::int64_t integer(const Json& value, const std::string& context);
double finite_number(const Json& value, const std::string& context);
void require(bool condition, std::string_view message);

struct Compartment { std::string id; Vec3 position{}; double volume{}; };
struct Place { std::string id; std::size_t compartment{}, species{}; Count initial{}; };
struct Arc { std::size_t place{}; Count weight{}; std::size_t route{no_index}; };
struct Module {
    Id id{};
    std::size_t compartment{}, symbol{};
    Count value{};
    std::uint64_t age{};
    bool operator==(const Module&) const = default;
};
struct Transition {
    std::string id;
    std::size_t compartment{};
    std::int64_t priority{};
    Tick delay{1}, period{1};
    std::vector<Arc> inputs, outputs, reads, inhibitors;
    std::size_t required_symbol{no_index};
};
enum class TransportKind { directed, diffusion };
struct Route {
    std::string id;
    std::size_t source{}, target{};
    TransportKind kind{};
    double speed{}, diffusion{}, radius{};
    Tick travel_ticks{1};
};
struct Successor {
    std::size_t symbol{};
    bool fixed_value{}, fixed_age{};
    Count value{}, value_delta{};
    std::uint64_t age{}, age_delta{};
};
struct Rule {
    std::string id;
    std::size_t symbol{}, compartment{no_index};
    std::int64_t priority{};
    Count min_value{-static_cast<Count>(max_integer)}, max_value{static_cast<Count>(max_integer)};
    std::uint64_t min_age{}, max_age{max_integer};
    std::vector<Arc> reads, inhibitors;
    std::vector<Successor> successors;
};

// Instances only receive shared_ptr<const Model>. No run state lives in these tables.
struct Model {
    Json document;
    std::string hash, name;
    double tick_seconds{};
    Tick rewrite_interval{1};
    std::size_t max_modules{100000}, max_particles{1000000};
    Vec3 space_min{}, space_max{};
    std::vector<std::string> species, symbols;
    std::vector<Compartment> compartments;
    std::vector<Place> places;
    std::vector<Transition> transitions;
    std::vector<Route> routes;
    std::vector<Rule> rules;
    std::vector<Module> initial_modules;
    std::vector<std::vector<std::size_t>> place_dependencies, module_dependencies, rules_by_symbol;

    static std::shared_ptr<const Model> compile(Json document);
    std::size_t place_index(const std::string& id) const;
    bool has_diffusion() const;
};
} // namespace simcell
