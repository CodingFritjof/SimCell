#include "simcell/model.hpp"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <tuple>

namespace simcell {
namespace {
void keys(const Json &value, std::initializer_list<const char *> names) {
    require(value.is_object(), "field definition must be an object");
    for (auto it = value.begin(); it != value.end(); ++it)
        require(std::find(names.begin(), names.end(), it.key()) != names.end(),
                "unknown field definition key: " + it.key());
}
std::string id(const Json &value) {
    require(value.is_string(), "field ID must be a string");
    auto s = value.get<std::string>();
    require(!s.empty() && s.size() <= 120, "invalid field ID length");
    for (unsigned char c : s)
        require((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
                    c == '.',
                "invalid field ID");
    return s;
}
Vec3 vector(const Json &value) {
    require(value.is_array() && value.size() == 3, "field coordinate must have three dimensions");
    Vec3 v{};
    for (std::size_t d = 0; d < 3; ++d) {
        v[d] = finite_number(value[d], "field coordinate");
        require(std::abs(v[d]) <= 1e9, "field coordinate out of range");
    }
    return v;
}
void sort_ids(Json &doc, const char *name, const char *key = "id") {
    if (!doc.contains(name))
        doc[name] = Json::array();
    auto &values = doc[name];
    require(values.is_array() && values.size() <= 65536, "field array budget exceeded");
    for (const auto &value : values)
        id(value.at(key));
    std::sort(values.begin(), values.end(), [key](const Json &a, const Json &b) { return a.at(key) < b.at(key); });
    for (std::size_t i = 1; i < values.size(); ++i)
        require(values[i - 1][key] != values[i][key], "duplicate field ID");
}
std::size_t species_index(const Model &model, const std::string &name) {
    auto it = std::find(model.species.begin(), model.species.end(), name);
    require(it != model.species.end(), "unknown field species: " + name);
    return static_cast<std::size_t>(it - model.species.begin());
}
bool contains(const Domain &domain, const Vec3 &p) {
    for (std::size_t d = 0; d < 3; ++d)
        if (p[d] < domain.min[d] || p[d] >= domain.max[d])
            return false;
    return true;
}
void add(Count &target, Count amount) {
    require(amount >= 0 && target <= static_cast<Count>(max_integer) - amount, "field quantity budget exceeded");
    target += amount;
}
void distribute(std::vector<Count> &amounts, const Domain &domain, const FieldLayout &layout, Count quantity) {
    // Nodes in a spatial domain have equal voxel volumes; a mixed domain has one node.
    const auto count = static_cast<Count>(domain.nodes.size());
    for (std::size_t i = 0; i < domain.nodes.size(); ++i)
        add(amounts[domain.nodes[i]], quantity / count + (static_cast<Count>(i) < quantity % count ? 1 : 0));
    (void)layout;
}
} // namespace
Count quantize_molecules(double value) {
    require(std::isfinite(value) &&
                std::abs(value) <= static_cast<double>(max_integer) / static_cast<double>(field_quantum),
            "field amount out of range");
    const double scaled = value * static_cast<double>(field_quantum);
    require(std::abs(scaled) <= static_cast<double>(max_integer), "field quantum budget exceeded");
    return static_cast<Count>(std::llround(scaled));
}
std::size_t FieldLayout::domain_index(const std::string &name) const {
    auto it = std::find_if(domains.begin(), domains.end(), [&](const Domain &d) { return d.id == name; });
    require(it != domains.end(), "unknown domain: " + name);
    return static_cast<std::size_t>(it - domains.begin());
}
std::size_t FieldLayout::field_index(const std::string &name, const std::vector<std::string> &names) const {
    auto it = std::find_if(fields.begin(), fields.end(), [&](const FieldSpec &f) { return names[f.species] == name; });
    require(it != fields.end(), "unknown field species: " + name);
    return static_cast<std::size_t>(it - fields.begin());
}
std::size_t FieldLayout::voxel(const Vec3 &p) const {
    std::array<std::size_t, 3> c{};
    for (std::size_t d = 0; d < 3; ++d) {
        require(std::isfinite(p[d]) && p[d] >= min[d] && p[d] < max[d],
                "field position outside grid (upper faces are exclusive)");
        c[d] = std::min(shape[d] - 1, static_cast<std::size_t>((p[d] - min[d]) / spacing[d]));
    }
    return (c[2] * shape[1] + c[1]) * shape[0] + c[0];
}
void compile_fields(Model &model, Json &doc) {
    auto &l = model.field_layout;
    const auto &grid = doc.at("field_grid");
    keys(grid, {"shape"});
    l.min = model.space_min;
    l.max = model.space_max;
    require(grid.at("shape").is_array() && grid["shape"].size() == 3, "grid shape requires three dimensions");
    std::size_t voxels = 1;
    for (std::size_t d = 0; d < 3; ++d) {
        l.shape[d] = static_cast<std::size_t>(natural(grid["shape"][d], "grid shape", true));
        require(l.shape[d] <= 128, "grid axis exceeds 128");
        voxels *= l.shape[d];
        l.spacing[d] = (l.max[d] - l.min[d]) / static_cast<double>(l.shape[d]);
    }
    require(voxels <= 65536, "grid exceeds 65536 voxels");
    l.voxel_volume = l.spacing[0] * l.spacing[1] * l.spacing[2];
    require(std::isfinite(l.voxel_volume) && l.voxel_volume > 1e-18 && l.voxel_volume <= 1e18, "invalid voxel volume");
    l.concentration_factor = doc["units"].at("concentration") == "uM" ? 602.214076 : 1;
    sort_ids(doc, "domains");
    sort_ids(doc, "fields", "species");
    sort_ids(doc, "membranes");
    require(!doc["domains"].empty() && doc["domains"].size() <= 128 && !doc["fields"].empty() &&
                doc["fields"].size() <= 16,
            "invalid domain/field count");
    for (const auto &value : doc["domains"]) {
        keys(value, {"id", "parent", "mode", "min", "max", "initial"});
        Domain d;
        d.id = id(value["id"]);
        d.min = vector(value.at("min"));
        d.max = vector(value.at("max"));
        const auto mode = value.at("mode").get<std::string>();
        require(mode == "mixed" || mode == "spatial", "domain mode must be mixed or spatial");
        d.mixed = mode == "mixed";
        for (std::size_t axis = 0; axis < 3; ++axis) {
            require(d.min[axis] >= l.min[axis] && d.max[axis] <= l.max[axis] && d.min[axis] < d.max[axis],
                    "invalid domain bounds");
            for (double v : {d.min[axis], d.max[axis]}) {
                const auto grid_pos = (v - l.min[axis]) / l.spacing[axis];
                require(std::abs(grid_pos - std::round(grid_pos)) < 1e-7,
                        "domain boundary must align with voxel faces");
            }
        }
        l.domains.push_back(std::move(d));
    }
    std::vector<std::size_t> depth(l.domains.size());
    std::size_t roots = 0;
    for (std::size_t i = 0; i < l.domains.size(); ++i) {
        const auto &value = doc["domains"][i];
        if (value.contains("parent"))
            l.domains[i].parent = l.domain_index(id(value["parent"]));
        else {
            ++roots;
            require(l.domains[i].min == l.min && l.domains[i].max == l.max, "root domain must cover grid");
        }
    }
    require(roots == 1, "exactly one root domain required");
    for (std::size_t i = 0; i < l.domains.size(); ++i) {
        std::set<std::size_t> chain;
        auto current = i;
        while (l.domains[current].parent != no_index) {
            require(chain.insert(current).second, "cyclic domain hierarchy");
            const auto parent = l.domains[current].parent;
            for (std::size_t d = 0; d < 3; ++d)
                require(l.domains[current].min[d] >= l.domains[parent].min[d] &&
                            l.domains[current].max[d] <= l.domains[parent].max[d],
                        "domain outside parent");
            current = parent;
            ++depth[i];
        }
    }
    for (std::size_t i = 0; i < l.domains.size(); ++i)
        for (std::size_t j = i + 1; j < l.domains.size(); ++j)
            if (l.domains[i].parent == l.domains[j].parent) {
                bool overlap = true;
                for (std::size_t d = 0; d < 3; ++d)
                    overlap = overlap && std::max(l.domains[i].min[d], l.domains[j].min[d]) <
                                             std::min(l.domains[i].max[d], l.domains[j].max[d]);
                require(!overlap, "sibling domains overlap");
            }
    std::vector<std::size_t> mixed_node(l.domains.size(), no_index);
    for (std::size_t z = 0; z < l.shape[2]; ++z)
        for (std::size_t y = 0; y < l.shape[1]; ++y)
            for (std::size_t x = 0; x < l.shape[0]; ++x) {
                Vec3 p{l.min[0] + (static_cast<double>(x) + .5) * l.spacing[0],
                       l.min[1] + (static_cast<double>(y) + .5) * l.spacing[1],
                       l.min[2] + (static_cast<double>(z) + .5) * l.spacing[2]};
                std::size_t owner = no_index;
                for (std::size_t i = 0; i < l.domains.size(); ++i)
                    if (contains(l.domains[i], p) && (owner == no_index || depth[i] > depth[owner]))
                        owner = i;
                require(owner != no_index, "unowned voxel");
                auto &d = l.domains[owner];
                auto node = d.mixed ? mixed_node[owner] : no_index;
                if (node == no_index) {
                    node = l.node_volume.size();
                    l.node_volume.push_back(0);
                    l.node_domain.push_back(owner);
                    d.nodes.push_back(node);
                    if (d.mixed)
                        mixed_node[owner] = node;
                }
                l.node_volume[node] += l.voxel_volume;
                d.volume += l.voxel_volume;
                l.voxel_domain.push_back(owner);
                l.voxel_node.push_back(node);
            }
    for (const auto &d : l.domains)
        require(d.volume > 0, "domain has no accessible voxel volume");
    for (const auto &f : doc["fields"]) {
        keys(f, {"species", "diffusion_um2_s", "display_max"});
        FieldSpec spec{species_index(model, id(f.at("species"))), finite_number(f.at("diffusion_um2_s"), "diffusion"),
                       finite_number(f.value("display_max", Json(1)), "display maximum")};
        require(spec.diffusion >= 0 && spec.display_max > 0, "invalid field parameters");
        l.fields.push_back(spec);
    }
    require(l.fields.size() * l.node_volume.size() <= 524288, "field state entry budget exceeded");
    std::set<std::pair<std::size_t, std::size_t>> pairs;
    for (const auto &value : doc["membranes"]) {
        keys(value, {"id", "inside", "outside", "permeability"});
        Membrane m;
        m.id = id(value["id"]);
        m.inside = l.domain_index(id(value.at("inside")));
        m.outside = l.domain_index(id(value.at("outside")));
        require(m.inside != m.outside, "membrane needs different domains");
        require(pairs.insert(std::minmax(m.inside, m.outside)).second, "duplicate membrane domain pair");
        m.permeability.assign(l.fields.size(), 0);
        if (value.contains("permeability")) {
            require(value["permeability"].is_array(), "permeability must be an array");
            std::set<std::size_t> seen;
            for (const auto &p : value["permeability"]) {
                keys(p, {"species", "um_s"});
                auto f = l.field_index(id(p.at("species")), model.species);
                require(seen.insert(f).second, "repeated permeability species");
                m.permeability[f] = finite_number(p.at("um_s"), "permeability");
                require(m.permeability[f] >= 0, "negative permeability");
            }
        }
        l.membranes.push_back(std::move(m));
    }
    using Key = std::tuple<std::size_t, std::size_t, std::size_t>;
    std::map<Key, std::size_t> edge_index;
    std::vector<bool> touching(l.membranes.size());
    const std::array<std::size_t, 3> stride{1, l.shape[0], l.shape[0] * l.shape[1]};
    for (std::size_t v = 0; v < voxels; ++v) {
        const std::array<std::size_t, 3> c{v % l.shape[0], (v / l.shape[0]) % l.shape[1],
                                           v / (l.shape[0] * l.shape[1])};
        for (std::size_t axis = 0; axis < 3; ++axis)
            if (c[axis] + 1 < l.shape[axis]) {
                const auto w = v + stride[axis], a = l.voxel_node[v], b = l.voxel_node[w];
                if (a == b)
                    continue;
                const auto da = l.voxel_domain[v], db = l.voxel_domain[w];
                std::size_t mem = no_index;
                if (da != db) {
                    for (std::size_t i = 0; i < l.membranes.size(); ++i)
                        if ((l.membranes[i].inside == da && l.membranes[i].outside == db) ||
                            (l.membranes[i].inside == db && l.membranes[i].outside == da)) {
                            mem = i;
                            break;
                        }
                    if (mem == no_index)
                        continue;
                    touching[mem] = true;
                    Vec3 center{};
                    for (std::size_t d = 0; d < 3; ++d)
                        center[d] = l.min[d] + (static_cast<double>(c[d]) + .5) * l.spacing[d];
                    center[axis] += .5 * l.spacing[axis];
                    Vec3 outward{};
                    outward[axis] = da == l.membranes[mem].inside ? 1 : -1;
                    l.boundaries.push_back({a, b, mem, center, outward});
                }
                const auto low = std::min(a, b), high = std::max(a, b);
                const Key key{low, high, mem};
                auto [it, inserted] = edge_index.emplace(key, l.edges.size());
                if (inserted)
                    l.edges.push_back({low, high, mem, std::vector<double>(l.fields.size(), 0)});
                auto &e = l.edges[it->second];
                const double area = l.voxel_volume / l.spacing[axis];
                for (std::size_t f = 0; f < l.fields.size(); ++f)
                    e.conductance[f] += mem == no_index ? l.fields[f].diffusion * area / l.spacing[axis]
                                                        : l.membranes[mem].permeability[f] * area;
            }
    }
    for (bool face : touching)
        require(face, "membrane domains do not share a face");
    double max_rate = 0;
    for (std::size_t f = 0; f < l.fields.size(); ++f) {
        std::vector<double> rates(l.node_volume.size());
        for (const auto &e : l.edges) {
            rates[e.a] += e.conductance[f] / l.node_volume[e.a];
            rates[e.b] += e.conductance[f] / l.node_volume[e.b];
        }
        for (double r : rates)
            max_rate = std::max(max_rate, r);
    }
    const double steps = std::ceil(model.tick_seconds * max_rate / .45);
    require(std::isfinite(steps) && steps <= 4096, "field stability requires more than 4096 substeps");
    l.substeps = static_cast<std::size_t>(std::max(1.0, steps));
    l.initial.assign(l.fields.size(), std::vector<Count>(l.node_volume.size()));
    for (std::size_t d = 0; d < l.domains.size(); ++d)
        if (doc["domains"][d].contains("initial")) {
            auto &array = doc["domains"][d]["initial"];
            require(array.is_array(), "domain initial must be an array");
            std::set<std::size_t> seen;
            for (const auto &value : array) {
                keys(value, {"species", "amount", "concentration"});
                const auto f = l.field_index(id(value.at("species")), model.species);
                require(seen.insert(f).second, "repeated initial species");
                require(value.contains("amount") != value.contains("concentration"),
                        "initial needs amount or concentration");
                const double amount = value.contains("amount")
                                          ? finite_number(value["amount"], "initial amount")
                                          : finite_number(value["concentration"], "initial concentration") *
                                                l.concentration_factor * l.domains[d].volume;
                require(amount >= 0, "negative field initial");
                distribute(l.initial[f], l.domains[d], l, quantize_molecules(amount));
            }
            std::sort(array.begin(), array.end(),
                      [](const Json &a, const Json &b) { return a.at("species") < b.at("species"); });
        }
    if (!doc.contains("field_seeds"))
        doc["field_seeds"] = Json::array();
    auto &seeds = doc["field_seeds"];
    require(seeds.is_array() && seeds.size() <= 65536, "too many field seeds");
    std::sort(seeds.begin(), seeds.end(), [](const Json &a, const Json &b) { return a.dump() < b.dump(); });
    for (const auto &seed : seeds) {
        keys(seed, {"domain", "species", "position", "amount"});
        auto d = l.domain_index(id(seed.at("domain"))), f = l.field_index(id(seed.at("species")), model.species),
             v = l.voxel(vector(seed.at("position")));
        require(l.voxel_domain[v] == d, "seed outside its domain");
        auto q = quantize_molecules(finite_number(seed.at("amount"), "seed amount"));
        require(q >= 0, "negative seed");
        add(l.initial[f][l.voxel_node[v]], q);
    }
    l.initial_species.assign(model.species.size(), 0);
    Count total = 0;
    for (std::size_t f = 0; f < l.fields.size(); ++f)
        for (auto q : l.initial[f]) {
            add(l.initial_species[l.fields[f].species], q);
            add(total, q);
        }
    Json domains = Json::array(), fields = Json::array(), membranes = Json::array();
    for (const auto &d : l.domains)
        domains.push_back({{"id", d.id},
                           {"parent", d.parent == no_index ? Json(nullptr) : Json(d.parent)},
                           {"min", d.min},
                           {"max", d.max},
                           {"mode", d.mixed ? "mixed" : "spatial"},
                           {"volume_um3", d.volume},
                           {"nodes", d.nodes}});
    for (const auto &f : l.fields)
        fields.push_back({{"species", f.species}, {"display_max", f.display_max}, {"diffusion_um2_s", f.diffusion}});
    for (std::size_t i = 0; i < l.membranes.size(); ++i) {
        const auto &m = l.membranes[i];
        const auto &inside = l.domains[m.inside];
        Vec3 preferred{inside.max[0], (inside.min[1] + inside.max[1]) * .5, (inside.min[2] + inside.max[2]) * .5};
        const BoundaryFace *representative = nullptr;
        double nearest = 1e300;
        for (const auto &face : l.boundaries)
            if (face.membrane == i) {
                double distance = 0;
                for (std::size_t d = 0; d < 3; ++d)
                    distance += std::pow(face.center[d] - preferred[d], 2);
                if (distance < nearest) {
                    nearest = distance;
                    representative = &face;
                }
            }
        require(representative != nullptr, "membrane has no representative face");
        membranes.push_back({{"id", m.id},
                             {"inside", m.inside},
                             {"outside", m.outside},
                             {"permeability", m.permeability},
                             {"face_center", representative->center},
                             {"face_normal", representative->outward}});
    }
    for (auto &value : doc["membranes"])
        if (value.contains("permeability"))
            std::sort(value["permeability"].begin(), value["permeability"].end(),
                      [](const Json &a, const Json &b) { return a.at("species") < b.at("species"); });
    l.metadata = {{"shape", l.shape},
                  {"min", l.min},
                  {"max", l.max},
                  {"spacing", l.spacing},
                  {"domains", domains},
                  {"fields", fields},
                  {"membranes", membranes},
                  {"voxel_node", l.voxel_node},
                  {"voxel_domain", l.voxel_domain},
                  {"node_volume_um3", l.node_volume},
                  {"node_domain", l.node_domain},
                  {"substeps", l.substeps},
                  {"edge_count", l.edges.size()},
                  {"quanta_per_molecule", field_quantum},
                  {"concentration_factor", l.concentration_factor},
                  {"initial_species_quanta", l.initial_species}};
}
std::vector<FieldArc> compile_field_arcs(const Model &model, Json &object, const char *key, std::size_t compartment,
                                         bool output) {
    if (!object.contains(key))
        return {};
    require(model.spatial, "field arcs require v2");
    auto &values = object[key];
    require(values.is_array(), "field arcs must be an array");
    std::vector<FieldArc> result;
    std::set<std::pair<std::size_t, std::size_t>> seen;
    const auto &l = model.field_layout;
    const auto &site = model.compartments[compartment];
    for (const auto &value : values) {
        keys(value, {"domain", "species", "weight", "membrane"});
        auto d = l.domain_index(id(value.at("domain"))), f = l.field_index(id(value.at("species")), model.species);
        auto node = l.voxel_node[l.voxel(site.position)];
        std::size_t membrane = no_index;
        if (d != site.domain) {
            require(output && value.contains("membrane"), "nonlocal field arc requires a membrane output");
            auto it = std::find_if(l.membranes.begin(), l.membranes.end(),
                                   [&](const Membrane &m) { return m.id == id(value["membrane"]); });
            require(it != l.membranes.end(), "unknown field membrane");
            membrane = static_cast<std::size_t>(it - l.membranes.begin());
            require((it->inside == site.domain && it->outside == d) || (it->outside == site.domain && it->inside == d),
                    "field membrane domain mismatch");
            double nearest = 1e300;
            std::size_t destination = no_index;
            for (const auto &face : l.boundaries)
                if (face.membrane == membrane) {
                    std::size_t source = l.node_domain[face.a] == site.domain ? face.a : face.b,
                                target = source == face.a ? face.b : face.a;
                    if (source != node)
                        continue;
                    double distance = 0;
                    for (std::size_t axis = 0; axis < 3; ++axis)
                        distance += std::pow(face.center[axis] - site.position[axis], 2);
                    if (distance < nearest) {
                        nearest = distance;
                        destination = target;
                    }
                }
            require(destination != no_index, "spatial membrane exporter must touch its membrane");
            node = destination;
        } else
            require(!value.contains("membrane"), "local field output must not name membrane");
        const auto weight = static_cast<Count>(natural(value.at("weight"), "field arc weight", true));
        require(weight <= static_cast<Count>(max_integer) / field_quantum, "field arc amount too large");
        require(seen.emplace(f, node).second, "duplicate field arc");
        result.push_back({f, node, membrane, weight});
    }
    std::sort(values.begin(), values.end(), [](const Json &a, const Json &b) { return a.dump() < b.dump(); });
    std::sort(result.begin(), result.end(), [](const FieldArc &a, const FieldArc &b) {
        return std::tie(a.field, a.node) < std::tie(b.field, b.node);
    });
    return result;
}
std::vector<ConcentrationGuard> compile_concentrations(const Model &model, Json &object, std::size_t compartment) {
    if (!object.contains("concentrations"))
        return {};
    require(model.spatial && compartment != no_index, "concentration sensor requires a v2 process location");
    const auto &l = model.field_layout;
    auto &values = object["concentrations"];
    require(values.is_array(), "concentrations must be an array");
    std::vector<ConcentrationGuard> result;
    for (const auto &value : values) {
        keys(value, {"domain", "species", "sample", "min", "max"});
        ConcentrationGuard g;
        g.domain = l.domain_index(id(value.at("domain")));
        g.field = l.field_index(id(value.at("species")), model.species);
        require(g.domain == model.compartments[compartment].domain, "concentration sensor must read its own domain");
        const auto sample = value.value("sample", std::string("local"));
        require(sample == "local" || sample == "mean", "sensor sample must be local or mean");
        g.node = sample == "mean" ? no_index : l.voxel_node[l.voxel(model.compartments[compartment].position)];
        const double volume = g.node == no_index ? l.domains[g.domain].volume : l.node_volume[g.node];
        require(value.contains("min") || value.contains("max"), "empty concentration guard");
        auto threshold = [&](const char *key) {
            double c = finite_number(value.at(key), "concentration threshold");
            require(c >= 0, "negative concentration threshold");
            double q = std::ceil(c * l.concentration_factor * volume * static_cast<double>(field_quantum));
            require(std::isfinite(q) && q <= static_cast<double>(max_integer), "concentration threshold out of range");
            return static_cast<Count>(q);
        };
        if (value.contains("min"))
            g.minimum = threshold("min");
        if (value.contains("max")) {
            g.maximum = threshold("max");
            g.has_maximum = true;
            require(g.minimum < g.maximum, "empty concentration interval");
        }
        result.push_back(g);
    }
    std::sort(values.begin(), values.end(), [](const Json &a, const Json &b) { return a.dump() < b.dump(); });
    std::sort(result.begin(), result.end(), [](const ConcentrationGuard &a, const ConcentrationGuard &b) {
        return std::tie(a.field, a.domain, a.node, a.minimum, a.maximum) <
               std::tie(b.field, b.domain, b.node, b.minimum, b.maximum);
    });
    return result;
}
} // namespace simcell
