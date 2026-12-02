#include "simcell/model.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace simcell {
void require(bool condition, std::string_view message) {
    if (!condition) throw std::invalid_argument(std::string(message));
}
std::uint64_t natural(const Json& value, const std::string& context, bool positive) {
    require(value.is_number_integer(), context + ": expected an integer");
    require(value.is_number_unsigned() || value.get<std::int64_t>() >= 0, context + ": negative integer");
    const auto result = value.get<std::uint64_t>();
    require(result <= max_integer && (!positive || result > 0), context + ": integer out of range");
    return result;
}
std::int64_t integer(const Json& value, const std::string& context) {
    require(value.is_number_integer(), context + ": expected an integer");
    if (value.is_number_unsigned()) {
        require(value.get<std::uint64_t>() <= max_integer, context + ": integer out of range");
    }
    auto result = value.get<std::int64_t>();
    require(result >= -static_cast<Count>(max_integer) && result <= static_cast<Count>(max_integer),
            context + ": integer out of range");
    return result;
}
double finite_number(const Json& value, const std::string& context) {
    require(value.is_number(), context + ": expected a number");
    auto result = value.get<double>();
    require(std::isfinite(result), context + ": nonfinite number");
    return result;
}
Json parse_document(const std::string& text) {
    std::vector<std::set<std::string>> keys;
    return Json::parse(text, [&keys](int, Json::parse_event_t event, Json& value) {
        if (event == Json::parse_event_t::object_start) keys.emplace_back();
        else if (event == Json::parse_event_t::key)
            require(keys.back().insert(value.get<std::string>()).second, "duplicate JSON key: " + value.get<std::string>());
        else if (event == Json::parse_event_t::object_end) keys.pop_back();
        return true;
    });
}
std::string fingerprint(const Json& value) {
    std::uint64_t hash = 14695981039346656037ULL;
    for (unsigned char byte : value.dump()) { hash ^= byte; hash *= 1099511628211ULL; }
    std::ostringstream out;
    out << "fnv1a64:" << std::hex << std::setfill('0') << std::setw(16) << hash;
    return out.str();
}

namespace {
void keys(const Json& object, std::initializer_list<const char*> allowed) {
    require(object.is_object(), "expected an object");
    for (auto it = object.begin(); it != object.end(); ++it) {
        require(std::find(allowed.begin(), allowed.end(), it.key()) != allowed.end(), "unknown field: " + it.key());
    }
}
std::string identifier(const Json& value) {
    require(value.is_string(), "ID must be a string");
    auto result = value.get<std::string>();
    require(!result.empty() && result.size() <= 120, "invalid ID length");
    for (unsigned char c : result)
        require((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                c == '_' || c == '-' || c == '.', "invalid ID: " + result);
    return result;
}
Vec3 vector3(const Json& value) {
    require(value.is_array() && value.size() == 3, "position must have three coordinates");
    Vec3 result{};
    for (std::size_t i = 0; i < 3; ++i) {
        result[i] = finite_number(value[i], "coordinate");
        require(std::abs(result[i]) <= 1e9, "coordinate exceeds supported range");
    }
    return result;
}
using Index = std::map<std::string, std::size_t>;
std::size_t lookup(const Index& table, const Json& id) {
    const auto name = identifier(id);
    auto it = table.find(name);
    require(it != table.end(), "missing reference: " + name);
    return it->second;
}
void canonical_array(Json& root, const char* key, bool numeric = false) {
    if (!root.contains(key)) root[key] = Json::array();
    auto& array = root[key];
    require(array.is_array() && array.size() <= 1000000, std::string(key) + ": invalid array");
    for (const auto& item : array) {
        if (numeric) natural(item.at("id"), "module ID", true);
        else identifier(item.at("id"));
    }
    std::sort(array.begin(), array.end(), [numeric](const Json& a, const Json& b) {
        if (numeric) return a.at("id").get<std::uint64_t>() < b.at("id").get<std::uint64_t>();
        return a.at("id").get<std::string>() < b.at("id").get<std::string>();
    });
    for (std::size_t i = 1; i < array.size(); ++i)
        require(array[i - 1].at("id") != array[i].at("id"), std::string(key) + ": duplicate ID");
}
void string_array(Json& root, const char* key, std::vector<std::string>& result, Index& index) {
    if (!root.contains(key)) root[key] = Json::array();
    auto& array = root[key];
    require(array.is_array(), std::string(key) + ": expected an array");
    for (const auto& entry : array) identifier(entry);
    std::sort(array.begin(), array.end());
    for (const auto& entry : array) {
        auto id = entry.get<std::string>();
        require(index.emplace(id, result.size()).second, "duplicate ID: " + id);
        result.push_back(id);
    }
}
std::vector<Arc> arcs(Json& object, const char* key, const Index& places, const Index& routes, bool output = false) {
    if (!object.contains(key)) return {};
    auto& array = object[key];
    require(array.is_array(), std::string(key) + ": expected an array");
    std::set<std::size_t> seen;
    std::vector<Arc> result;
    for (const auto& item : array) {
        keys(item, output ? std::initializer_list<const char*>{"place", "weight", "route"}
                          : std::initializer_list<const char*>{"place", "weight"});
        Arc arc{lookup(places, item.at("place")), static_cast<Count>(natural(item.at("weight"), "arc weight", true)), no_index};
        if (item.contains("route")) arc.route = lookup(routes, item.at("route"));
        require(seen.insert(arc.place).second, std::string(key) + ": repeated place (combine the weights)");
        result.push_back(arc);
    }
    std::sort(array.begin(), array.end(), [](const Json& a, const Json& b) { return a.at("place") < b.at("place"); });
    std::sort(result.begin(), result.end(), [](const Arc& a, const Arc& b) { return a.place < b.place; });
    return result;
}
} // namespace

std::shared_ptr<const Model> Model::compile(Json doc) {
    const bool spatial = doc.at("schema") == "simcell.model.v2";
    require(spatial || doc.at("schema") == "simcell.model.v1", "unsupported model schema");
    if (spatial) keys(doc, {"schema", "name", "units", "tick_seconds", "rewrite_interval", "space", "limits", "species",
               "symbols", "compartments", "places", "routes", "transitions", "modules", "rules", "field_grid", "domains", "fields", "membranes", "field_seeds"});
    else keys(doc, {"schema", "name", "units", "tick_seconds", "rewrite_interval", "space", "limits", "species",
               "symbols", "compartments", "places", "routes", "transitions", "modules", "rules"});
    auto units = doc.at("units");
    if (spatial) { require(units.contains("concentration") && (units["concentration"] == "molecule/um3" || units["concentration"] == "uM"), "unsupported concentration unit"); units.erase("concentration"); }
    require(units == Json{{"time", "s"}, {"length", "um"}, {"amount", "molecule"}}, "units must be s, um, molecule");
    auto m = std::make_shared<Model>();
    m->spatial = spatial;
    m->name = doc.at("name").get<std::string>();
    require(!m->name.empty() && m->name.size() <= 200, "invalid model name");
    m->tick_seconds = finite_number(doc.at("tick_seconds"), "tick_seconds");
    require(m->tick_seconds > 0 && m->tick_seconds <= 1e6, "tick_seconds must be in (0, 1e6]");
    m->rewrite_interval = natural(doc.value("rewrite_interval", Json(1)), "rewrite_interval", true);
    if (doc.contains("limits")) {
        keys(doc["limits"], {"modules", "particles"});
        m->max_modules = static_cast<std::size_t>(natural(doc["limits"].value("modules", Json(100000)), "module limit", true));
        m->max_particles = static_cast<std::size_t>(natural(doc["limits"].value("particles", Json(1000000)), "particle limit", true));
        require(m->max_modules <= 1000000 && m->max_particles <= 1000000, "entity limit exceeds 1000000");
    }
    keys(doc.at("space"), {"min", "max"});
    m->space_min = vector3(doc["space"].at("min"));
    m->space_max = vector3(doc["space"].at("max"));
    for (std::size_t d = 0; d < 3; ++d) require(m->space_min[d] < m->space_max[d], "empty spatial extent");
    Index species_index, symbol_index, compartment_index, place_index, route_index;
    string_array(doc, "species", m->species, species_index);
    string_array(doc, "symbols", m->symbols, symbol_index);
    require(!m->species.empty(), "at least one species is required");
    for (auto key : {"compartments", "places", "routes", "transitions", "rules"}) canonical_array(doc, key);
    canonical_array(doc, "modules", true);
    require(!doc["compartments"].empty() && (spatial || !doc["places"].empty()), "compartments and places are required");
    if (spatial) compile_fields(*m, doc);
    for (const auto& c : doc["compartments"]) {
        if (spatial) keys(c, {"id", "position", "volume_um3", "domain"});
        else keys(c, {"id", "position", "volume_um3"});
        Compartment entry{identifier(c.at("id")), vector3(c.at("position")), finite_number(c.at("volume_um3"), "volume_um3")};
        require(entry.volume > 0, "volume must be positive");
        if (spatial) {
            entry.domain = m->field_layout.domain_index(identifier(c.at("domain")));
            require(m->field_layout.voxel_domain[m->field_layout.voxel(entry.position)] == entry.domain, "process location outside its accessible domain");
        }
        for (std::size_t d = 0; d < 3; ++d)
            require(entry.position[d] >= m->space_min[d] && entry.position[d] <= m->space_max[d], "compartment outside space");
        compartment_index.emplace(entry.id, m->compartments.size());
        m->compartments.push_back(entry);
    }
    std::vector<Count> totals(m->species.size());
    for (const auto& p : doc["places"]) {
        keys(p, {"id", "compartment", "species", "initial"});
        Place entry{identifier(p.at("id")), lookup(compartment_index, p.at("compartment")), lookup(species_index, p.at("species")),
                    static_cast<Count>(natural(p.value("initial", Json(0)), "initial count"))};
        totals[entry.species] += entry.initial;
        require(totals[entry.species] <= static_cast<Count>(max_integer), "initial species total out of range");
        place_index.emplace(entry.id, m->places.size());
        m->places.push_back(entry);
    }
    for (const auto& r : doc["routes"]) {
        if (spatial) keys(r, {"id", "source", "target", "kind", "speed_um_s", "membranes"});
        else keys(r, {"id", "source", "target", "kind", "speed_um_s", "diffusion_um2_s", "capture_radius_um"});
        Route entry;
        entry.id = identifier(r.at("id"));
        entry.source = lookup(compartment_index, r.at("source"));
        entry.target = lookup(compartment_index, r.at("target"));
        require(entry.source != entry.target, "route must connect distinct compartments");
        if (spatial) {
            require(r.at("kind") == "directed", "v2 uses conservative field diffusion; unconfined particle diffusion belongs to v1");
            auto domain = m->compartments[entry.source].domain;
            if (r.contains("membranes")) {
                require(r["membranes"].is_array() && r["membranes"].size() <= m->field_layout.membranes.size(), "invalid vesicular membrane chain");
                std::set<std::size_t> seen;
                for (const auto& name : r["membranes"]) {
                    auto it = std::find_if(m->field_layout.membranes.begin(), m->field_layout.membranes.end(), [&](const Membrane& membrane) { return membrane.id == identifier(name); });
                    require(it != m->field_layout.membranes.end(), "unknown vesicular membrane");
                    const auto i = static_cast<std::size_t>(it - m->field_layout.membranes.begin());
                    require(seen.insert(i).second && (domain == it->inside || domain == it->outside), "disconnected or repeated vesicular membrane");
                    domain = domain == it->inside ? it->outside : it->inside; entry.membranes.push_back(i);
                }
            }
            require(domain == m->compartments[entry.target].domain, "vesicular route must name each crossed membrane");
        }
        double squared_distance = 0;
        for (std::size_t d = 0; d < 3; ++d) {
            double delta = m->compartments[entry.target].position[d] - m->compartments[entry.source].position[d];
            squared_distance += delta * delta;
        }
        if (r.at("kind") == "directed") {
            require(!r.contains("diffusion_um2_s") && !r.contains("capture_radius_um"), "directed route has diffusion fields");
            entry.kind = TransportKind::directed;
            entry.speed = finite_number(r.at("speed_um_s"), "speed_um_s");
            require(entry.speed > 0, "speed must be positive");
            double ticks = std::ceil(std::sqrt(squared_distance) / entry.speed / m->tick_seconds);
            require(std::isfinite(ticks) && ticks <= static_cast<double>(max_integer), "travel time out of range");
            entry.travel_ticks = std::max<Tick>(1, static_cast<Tick>(ticks));
        } else {
            require(r.at("kind") == "diffusion" && !r.contains("speed_um_s"), "unsupported route kind");
            entry.kind = TransportKind::diffusion;
            entry.diffusion = finite_number(r.at("diffusion_um2_s"), "diffusion_um2_s");
            entry.radius = finite_number(r.at("capture_radius_um"), "capture_radius_um");
            require(entry.diffusion > 0 && std::isfinite(2 * entry.diffusion * m->tick_seconds), "invalid diffusion coefficient");
            require(entry.radius > 0 && entry.radius < std::sqrt(squared_distance), "capture sphere includes source or is empty");
            for (std::size_t d = 0; d < 3; ++d) {
                double p = m->compartments[entry.target].position[d];
                require(p - entry.radius >= m->space_min[d] && p + entry.radius <= m->space_max[d], "capture sphere outside space");
            }
        }
        route_index.emplace(entry.id, m->routes.size());
        m->routes.push_back(entry);
    }
    for (auto& t : doc["transitions"]) {
        if (spatial) keys(t, {"id", "compartment", "priority", "delay_ticks", "period_ticks", "inputs", "outputs", "reads", "inhibitors", "requires_symbol", "field_inputs", "field_outputs", "concentrations"});
        else keys(t, {"id", "compartment", "priority", "delay_ticks", "period_ticks", "inputs", "outputs", "reads", "inhibitors", "requires_symbol"});
        Transition entry;
        entry.id = identifier(t.at("id"));
        entry.compartment = lookup(compartment_index, t.at("compartment"));
        entry.priority = integer(t.value("priority", Json(0)), "transition priority");
        entry.delay = natural(t.at("delay_ticks"), "delay_ticks", true);
        entry.period = natural(t.value("period_ticks", Json(1)), "period_ticks", true);
        if (t.contains("requires_symbol")) entry.required_symbol = lookup(symbol_index, t.at("requires_symbol"));
        entry.inputs = arcs(t, "inputs", place_index, route_index);
        entry.outputs = arcs(t, "outputs", place_index, route_index, true);
        entry.reads = arcs(t, "reads", place_index, route_index);
        entry.inhibitors = arcs(t, "inhibitors", place_index, route_index);
        entry.field_inputs = compile_field_arcs(*m, t, "field_inputs", entry.compartment, false);
        entry.field_outputs = compile_field_arcs(*m, t, "field_outputs", entry.compartment, true);
        entry.concentrations = compile_concentrations(*m, t, entry.compartment);
        require(!entry.inputs.empty() || !entry.outputs.empty() || !entry.field_inputs.empty() || !entry.field_outputs.empty(), "empty transition");
        for (const auto* list : {&entry.inputs, &entry.reads, &entry.inhibitors})
            for (const auto& arc : *list) require(m->places[arc.place].compartment == entry.compartment, "nonlocal input/guard");
        for (const auto& arc : entry.outputs) {
            if (arc.route == no_index) require(m->places[arc.place].compartment == entry.compartment, "nonlocal output requires a route");
            else {
                const auto& route = m->routes[arc.route];
                require(route.source == entry.compartment && route.target == m->places[arc.place].compartment, "route/output compartment mismatch");
            }
        }
        m->transitions.push_back(std::move(entry));
    }
    auto execution_order = [](const auto& a, const auto& b) { return a.priority != b.priority ? a.priority < b.priority : a.id < b.id; };
    std::sort(m->transitions.begin(), m->transitions.end(), execution_order);
    for (const auto& a : doc["modules"]) {
        keys(a, {"id", "compartment", "symbol", "value", "age"});
        auto id = natural(a.at("id"), "module ID", true);
        require(id < max_integer, "module ID leaves no successor ID");
        m->initial_modules.push_back({id, lookup(compartment_index, a.at("compartment")), lookup(symbol_index, a.at("symbol")),
            integer(a.value("value", Json(0)), "module value"), natural(a.value("age", Json(0)), "module age")});
    }
    require(m->initial_modules.size() <= m->max_modules, "initial modules exceed limit");
    for (auto& r : doc["rules"]) {
        if (spatial) keys(r, {"id", "symbol", "compartment", "priority", "min_age", "max_age", "min_value", "max_value", "reads", "inhibitors", "successors", "concentrations"});
        else keys(r, {"id", "symbol", "compartment", "priority", "min_age", "max_age", "min_value", "max_value", "reads", "inhibitors", "successors"});
        Rule entry;
        entry.id = identifier(r.at("id"));
        entry.symbol = lookup(symbol_index, r.at("symbol"));
        if (r.contains("compartment")) entry.compartment = lookup(compartment_index, r.at("compartment"));
        entry.priority = integer(r.value("priority", Json(0)), "rule priority");
        entry.min_age = natural(r.value("min_age", Json(0)), "min_age");
        entry.max_age = natural(r.value("max_age", Json(max_integer)), "max_age");
        entry.min_value = integer(r.value("min_value", Json(-static_cast<Count>(max_integer))), "min_value");
        entry.max_value = integer(r.value("max_value", Json(max_integer)), "max_value");
        require(entry.min_age <= entry.max_age && entry.min_value <= entry.max_value, "empty rule guard interval");
        entry.reads = arcs(r, "reads", place_index, route_index);
        entry.inhibitors = arcs(r, "inhibitors", place_index, route_index);
        entry.concentrations = compile_concentrations(*m, r, entry.compartment);
        require(r.at("successors").is_array(), "successors must be an array");
        for (const auto& s : r["successors"]) {
            keys(s, {"symbol", "value", "value_delta", "age", "age_delta"});
            Successor successor;
            successor.symbol = lookup(symbol_index, s.at("symbol"));
            successor.fixed_value = s.contains("value");
            successor.fixed_age = s.contains("age");
            require(!(successor.fixed_value && s.contains("value_delta")) && !(successor.fixed_age && s.contains("age_delta")), "fixed parameter and delta conflict");
            successor.value = integer(s.value("value", Json(0)), "successor value");
            successor.value_delta = integer(s.value("value_delta", Json(0)), "value_delta");
            successor.age = natural(s.value("age", Json(0)), "successor age");
            successor.age_delta = natural(s.value("age_delta", Json(1)), "age_delta");
            entry.successors.push_back(successor);
        }
        require(entry.successors.size() <= m->max_modules, "too many successors");
        m->rules.push_back(std::move(entry));
    }
    std::sort(m->rules.begin(), m->rules.end(), execution_order);
    m->place_dependencies.resize(m->places.size());
    m->module_dependencies.resize(m->compartments.size());
    m->rules_by_symbol.resize(m->symbols.size());
    for (std::size_t i = 0; i < m->transitions.size(); ++i) {
        const auto& t = m->transitions[i];
        if (!t.concentrations.empty() || !t.field_inputs.empty()) m->field_dependencies.push_back(i);
        for (const auto* list : {&t.inputs, &t.reads, &t.inhibitors})
            for (const auto& arc : *list) m->place_dependencies[arc.place].push_back(i);
        if (t.required_symbol != no_index) m->module_dependencies[t.compartment].push_back(i);
    }
    for (auto& list : m->place_dependencies) {
        std::sort(list.begin(), list.end());
        list.erase(std::unique(list.begin(), list.end()), list.end());
    }
    for (std::size_t i = 0; i < m->rules.size(); ++i) m->rules_by_symbol[m->rules[i].symbol].push_back(i);
    if (spatial) {
        Count total=0;
        for(auto q:m->field_layout.initial_species) { require(total<=static_cast<Count>(max_integer)-q,"initial field quantity budget exceeded"); total+=q; }
        for(const auto&p:m->places) { require(p.initial<=static_cast<Count>(max_integer)/field_quantum,"initial place exceeds v2 quantum range"); const auto q=p.initial*field_quantum; require(total<=static_cast<Count>(max_integer)-q,"combined v2 initial budget exceeded"); total+=q; }
        for(const auto&t:m->transitions) for(const auto*list:{&t.inputs,&t.outputs}) for(const auto&a:*list)
            require(a.weight<=static_cast<Count>(max_integer)/field_quantum,"arc exceeds v2 quantum range");
    }
    m->document = std::move(doc);
    m->hash = fingerprint(m->document);
    return m;
}
std::size_t Model::place_index(const std::string& id) const {
    auto it = std::lower_bound(places.begin(), places.end(), id, [](const Place& p, const std::string& name) { return p.id < name; });
    require(it != places.end() && it->id == id, "unknown place: " + id);
    return static_cast<std::size_t>(it - places.begin());
}
bool Model::has_diffusion() const {
    return std::any_of(routes.begin(), routes.end(), [](const Route& route) { return route.kind == TransportKind::diffusion; });
}
} // namespace simcell
