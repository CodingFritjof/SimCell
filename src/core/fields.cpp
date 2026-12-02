#include "simcell/fields.hpp"
#include <algorithm>
#include <cmath>

namespace simcell {
namespace {
void add(Count &target, Count amount) {
    require(amount >= 0 && target <= static_cast<Count>(max_integer) - amount, "field quantity budget exceeded");
    target += amount;
}
void exact(const Json &value, std::initializer_list<const char *> names) {
    require(value.is_object() && value.size() == names.size(), "invalid field checkpoint keys");
    for (auto name : names)
        require(value.contains(name), "missing field checkpoint data");
}
} // namespace
void FieldRuntime::reset(const Model *model) {
    model_ = model;
    amounts_.clear();
    residuals_.clear();
    membrane_net_.clear();
    external_in_.clear();
    external_out_.clear();
    if (!model || !model->spatial)
        return;
    const auto &l = model->field_layout;
    amounts_ = l.initial;
    residuals_.assign(l.fields.size(), std::vector<double>(l.edges.size()));
    membrane_net_.assign(l.membranes.size(), std::vector<Count>(l.fields.size()));
    external_in_.assign(model->species.size(), 0);
    external_out_ = external_in_;
}
bool FieldRuntime::available(const FieldArc &arc) const {
    return amounts_[arc.field][arc.node] >= arc.weight * field_quantum;
}
void FieldRuntime::reserve(const FieldArc &arc) {
    require(available(arc), "insufficient field molecules");
    amounts_[arc.field][arc.node] -= arc.weight * field_quantum;
}
void FieldRuntime::record(std::size_t membrane, std::size_t field, Count delta) {
    auto &target = membrane_net_[membrane][field];
    require((delta >= 0 && target <= static_cast<Count>(max_integer) - delta) ||
                (delta < 0 && target >= -static_cast<Count>(max_integer) - delta),
            "membrane flux counter overflow");
    target += delta;
}
void FieldRuntime::produce(const FieldArc &arc, std::size_t source_domain) {
    add(amounts_[arc.field][arc.node], arc.weight * field_quantum);
    if (arc.membrane != no_index)
        record(arc.membrane, arc.field,
               source_domain == model_->field_layout.membranes[arc.membrane].inside ? arc.weight * field_quantum
                                                                                    : -arc.weight * field_quantum);
}
Count FieldRuntime::domain_amount(std::size_t field, std::size_t domain) const {
    Count total = 0;
    for (auto n : model_->field_layout.domains[domain].nodes)
        add(total, amounts_[field][n]);
    return total;
}
void FieldRuntime::transport_arrived(const Route &route, std::size_t species, Count amount) {
    if (!model_ || !model_->spatial || route.membranes.empty())
        return;
    const auto &l = model_->field_layout;
    auto it = std::find_if(l.fields.begin(), l.fields.end(), [&](const FieldSpec &f) { return f.species == species; });
    if (it == l.fields.end())
        return;
    require(amount <= static_cast<Count>(max_integer) / field_quantum, "vesicular amount exceeds quantum range");
    const auto field = static_cast<std::size_t>(it - l.fields.begin());
    auto domain = model_->compartments[route.source].domain;
    for (auto index : route.membranes) {
        const auto &membrane = l.membranes[index];
        record(index, field, domain == membrane.inside ? amount * field_quantum : -amount * field_quantum);
        domain = domain == membrane.inside ? membrane.outside : membrane.inside;
    }
}
Count FieldRuntime::sampled(const ConcentrationGuard &g) const {
    return g.node == no_index ? domain_amount(g.field, g.domain) : amounts_[g.field][g.node];
}
bool FieldRuntime::accepts(const ConcentrationGuard &g) const {
    auto q = sampled(g);
    return q >= g.minimum && (!g.has_maximum || q < g.maximum);
}
double FieldRuntime::concentration(const ConcentrationGuard &g) const {
    const auto &l = model_->field_layout;
    double v = g.node == no_index ? l.domains[g.domain].volume : l.node_volume[g.node];
    return static_cast<double>(sampled(g)) / (static_cast<double>(field_quantum) * v * l.concentration_factor);
}
void FieldRuntime::dose(const std::string &domain, const std::string &species, Count delta,
                        const std::optional<Vec3> &position) {
    require(model_ && model_->spatial, "field dose requires v2");
    const auto &l = model_->field_layout;
    auto d = l.domain_index(domain), f = l.field_index(species, model_->species);
    auto nodes = l.domains[d].nodes;
    if (position) {
        auto v = l.voxel(*position);
        require(l.voxel_domain[v] == d, "field dose position outside domain");
        nodes = {l.voxel_node[v]};
    }
    Count total = 0;
    for (auto n : nodes)
        add(total, amounts_[f][n]);
    require(delta >= 0 || total >= -delta, "field dose would create negative amounts");
    if (delta >= 0) {
        const auto count = static_cast<Count>(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i)
            add(amounts_[f][nodes[i]], delta / count + (static_cast<Count>(i) < delta % count ? 1 : 0));
        add(external_in_[l.fields[f].species], delta);
    } else {
        Count left = -delta;
        const auto original = left;
        for (auto n : nodes) {
            const auto share = total == 0 ? Count{0}
                                          : static_cast<Count>(std::floor(static_cast<long double>(original) *
                                                                          static_cast<long double>(amounts_[f][n]) /
                                                                          static_cast<long double>(total)));
            const auto take = std::min({share, left, amounts_[f][n]});
            amounts_[f][n] -= take;
            left -= take;
        }
        for (auto n : nodes) {
            auto take = std::min(left, amounts_[f][n]);
            amounts_[f][n] -= take;
            left -= take;
        }
        require(left == 0, "incomplete field withdrawal");
        add(external_out_[l.fields[f].species], original);
    }
    (void)totals();
}
std::uint64_t FieldRuntime::advance() {
    if (!model_ || !model_->spatial)
        return 0;
    const auto &l = model_->field_layout;
    const double dt = model_->tick_seconds / static_cast<double>(l.substeps);
    std::uint64_t updates = 0;
    for (std::size_t sub = 0; sub < l.substeps; ++sub)
        for (std::size_t f = 0; f < l.fields.size(); ++f) {
            next_ = amounts_[f];
            available_ = amounts_[f];
            auto &next = next_;
            auto &available = available_;
            for (std::size_t i = 0; i < l.edges.size(); ++i) {
                const auto &e = l.edges[i];
                if (e.conductance[f] == 0)
                    continue;
                ++updates;
                const double raw = e.conductance[f] * dt *
                                       (static_cast<double>(amounts_[f][e.a]) / l.node_volume[e.a] -
                                        static_cast<double>(amounts_[f][e.b]) / l.node_volume[e.b]) +
                                   residuals_[f][i];
                require(std::isfinite(raw) && std::abs(raw) <= static_cast<double>(max_integer),
                        "nonfinite field flux");
                const auto requested = static_cast<Count>(std::trunc(raw));
                residuals_[f][i] = raw - static_cast<double>(requested);
                Count flux = 0;
                if (requested >= 0) {
                    flux = std::min(requested, available[e.a]);
                    available[e.a] -= flux;
                    next[e.a] -= flux;
                    add(next[e.b], flux);
                } else {
                    auto take = std::min(-requested, available[e.b]);
                    flux = -take;
                    available[e.b] -= take;
                    next[e.b] -= take;
                    add(next[e.a], take);
                }
                if (e.membrane != no_index) {
                    const bool forward = l.node_domain[e.a] == l.membranes[e.membrane].inside;
                    record(e.membrane, f, forward ? flux : -flux);
                }
            }
            amounts_[f].swap(next);
        }
    return updates;
}
std::vector<Count> FieldRuntime::totals() const {
    if (!model_ || !model_->spatial)
        return {};
    std::vector<Count> result(model_->species.size());
    Count global = 0;
    for (std::size_t f = 0; f < amounts_.size(); ++f)
        for (auto q : amounts_[f]) {
            require(q >= 0, "negative field amount");
            add(result[model_->field_layout.fields[f].species], q);
            add(global, q);
        }
    return result;
}
Json FieldRuntime::state() const {
    return {{"amounts", amounts_},
            {"residuals", residuals_},
            {"membrane_net", membrane_net_},
            {"external_in", external_in_},
            {"external_out", external_out_}};
}
void FieldRuntime::restore(const Json &value) {
    require(model_ && model_->spatial, "field checkpoint requires v2");
    exact(value, {"amounts", "residuals", "membrane_net", "external_in", "external_out"});
    const auto &l = model_->field_layout;
    auto matrix = [&](const char *key, std::size_t rows, std::size_t columns, bool signed_values) {
        const auto &a = value.at(key);
        require(a.is_array() && a.size() == rows, "incorrect field checkpoint rows");
        std::vector<std::vector<Count>> result;
        for (const auto &row : a) {
            require(row.is_array() && row.size() == columns, "incorrect field checkpoint columns");
            std::vector<Count> v;
            for (const auto &q : row)
                v.push_back(signed_values ? integer(q, "signed field counter")
                                          : static_cast<Count>(natural(q, "field amount")));
            result.push_back(std::move(v));
        }
        return result;
    };
    amounts_ = matrix("amounts", l.fields.size(), l.node_volume.size(), false);
    membrane_net_ = matrix("membrane_net", l.membranes.size(), l.fields.size(), true);
    const auto &res = value.at("residuals");
    require(res.is_array() && res.size() == l.fields.size(), "incorrect residual rows");
    residuals_.clear();
    for (const auto &row : res) {
        require(row.is_array() && row.size() == l.edges.size(), "incorrect residual columns");
        std::vector<double> r;
        for (const auto &q : row) {
            double v = finite_number(q, "field residual");
            require(std::abs(v) < 1, "field residual outside fractional range");
            r.push_back(v);
        }
        residuals_.push_back(std::move(r));
    }
    auto counts = [&](const char *key) {
        const auto &a = value.at(key);
        require(a.is_array() && a.size() == model_->species.size(), "incorrect field external ledger");
        std::vector<Count> v;
        for (const auto &q : a)
            v.push_back(static_cast<Count>(natural(q, "external quantum ledger")));
        return v;
    };
    external_in_ = counts("external_in");
    external_out_ = counts("external_out");
    (void)totals();
}
} // namespace simcell
