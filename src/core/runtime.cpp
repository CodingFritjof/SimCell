#include "simcell/runtime.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <stdexcept>

namespace simcell {
namespace {
void add(Count& target, Count value) {
    require(value >= 0 && target >= 0 && target <= static_cast<Count>(max_integer) - value, "molecule counter overflow");
    target += value;
}
Tick later(Tick now, Tick delta) {
    require(delta <= max_integer - now, "simulation clock overflow");
    return now + delta;
}
Id allocate(Id& next) {
    require(next < max_integer, "entity ID budget exhausted");
    return next++;
}
} // namespace

Input parse_input(const Json& value) {
    require(value.is_object(), "input must be an object");
    Input result;
    if (value.contains("place")) {
        require(value.size() == 2 && value.contains("delta"), "invalid place input");
        result.place = value.at("place").get<std::string>();
        result.delta = integer(value.at("delta"), "input delta");
    } else {
        for (auto it = value.begin(); it != value.end(); ++it)
            require(it.key() == "domain" || it.key() == "species" || it.key() == "delta" || it.key() == "position", "unknown field input key");
        result.domain = value.at("domain").get<std::string>(); result.species = value.at("species").get<std::string>();
        require(!result.domain.empty() && !result.species.empty(), "field input needs domain and species");
        result.delta = quantize_molecules(finite_number(value.at("delta"), "field input molecules"));
        if (value.contains("position")) {
            require(value["position"].is_array() && value["position"].size() == 3, "field dose position requires three coordinates");
            Vec3 p{}; for (std::size_t d=0; d<3; ++d) p[d]=finite_number(value["position"][d], "field dose position"); result.position=p;
        }
    }
    return result;
}

// PCG functions adapted from pcg-c-basic, Copyright 2014 Melissa O'Neill.
// Apache-2.0; see third_party/PCG-LICENSE.txt and third_party/NOTICE.md.
std::uint32_t pcg32(std::uint64_t& state, std::uint64_t increment) {
    const auto old = state;
    state = old * 6364136223846793005ULL + increment;
    const auto x = static_cast<std::uint32_t>(((old >> 18U) ^ old) >> 27U);
    const auto rotation = static_cast<std::uint32_t>(old >> 59U);
    return (x >> rotation) | (x << ((0U - rotation) & 31U));
}
void seed_pcg(std::uint64_t& state, std::uint64_t& increment, std::uint64_t seed, std::uint64_t stream) {
    state = 0;
    increment = (stream << 1U) | 1U;
    pcg32(state, increment);
    state += seed;
    pcg32(state, increment);
}
double normal_pcg(std::uint64_t& state, std::uint64_t increment) {
    // Open interval avoids log(0). No cached variate: all RNG state is explicit.
    const double u = (static_cast<double>(pcg32(state, increment)) + 0.5) / 4294967296.0;
    const double v = (static_cast<double>(pcg32(state, increment)) + 0.5) / 4294967296.0;
    return std::sqrt(-2.0 * std::log(u)) * std::cos(2.0 * std::numbers::pi * v);
}
double reflect(double value, double low, double high) {
    require(std::isfinite(value), "nonfinite particle coordinate");
    const double width = high - low;
    double folded = std::fmod(value - low, 2.0 * width);
    if (folded < 0) folded += 2.0 * width;
    return low + (folded <= width ? folded : 2.0 * width - folded);
}

Runtime::Runtime(std::shared_ptr<const Model> model, std::uint64_t seed, ExecutionMode mode)
    : model_(std::move(model)), seed_(seed), mode_(mode) {
    require(model_ != nullptr, "model is required");
    require(seed <= max_integer, "seed out of supported range");
    reset();
}
void Runtime::reset() {
    tick_ = 0;
    failed_ = false;
    next_module_ = model_->initial_modules.empty() ? 1 : model_->initial_modules.back().id + 1;
    next_particle_ = next_event_ = 1;
    marking_.clear();
    for (const auto& p : model_->places) marking_.push_back(p.initial);
    reacting_.assign(model_->species.size(), 0);
    produced_ = consumed_ = external_in_ = external_out_ = reacting_;
    next_ready_.assign(model_->transitions.size(), 0);
    firing_counts_.assign(model_->transitions.size(), 0);
    modules_ = model_->initial_modules;
    module_buffer_.clear();
    particles_.clear();
    events_ = {};
    statistics_ = {};
    fields_.reset(model_.get());
    total_quanta_ = model_->spatial ? measure_total_quanta() : 0;
    if (model_->spatial) check_invariants();
    invalidate_cache();
}
void Runtime::invalidate_cache() {
    enabled_.clear();
    dirty_.assign(model_->transitions.size(), false);
    dirty_list_.clear();
    for (std::size_t i = 0; i < dirty_.size(); ++i) dirty_transition(i);
}
void Runtime::dirty_transition(std::size_t transition) {
    if (!dirty_[transition]) { dirty_[transition] = true; dirty_list_.push_back(transition); }
}
void Runtime::dirty_place(std::size_t place) {
    for (auto t : model_->place_dependencies[place]) dirty_transition(t);
}
void Runtime::dirty_compartment(std::size_t compartment) {
    for (auto t : model_->module_dependencies[compartment]) dirty_transition(t);
}
bool Runtime::guards(const std::vector<Arc>& reads, const std::vector<Arc>& inhibitors,
                     const std::vector<ConcentrationGuard>& concentrations) const {
    for (const auto& a : reads) if (marking_[a.place] < a.weight) return false;
    for (const auto& a : inhibitors) if (marking_[a.place] >= a.weight) return false;
    for (const auto& g : concentrations) if (!fields_.accepts(g)) return false;
    return true;
}
bool Runtime::enabled(const Transition& transition) const {
    for (const auto& a : transition.inputs) if (marking_[a.place] < a.weight) return false;
    for (const auto& a : transition.field_inputs) if (!fields_.available(a)) return false;
    if (!guards(transition.reads, transition.inhibitors, transition.concentrations)) return false;
    if (transition.required_symbol != no_index) {
        return std::any_of(modules_.begin(), modules_.end(), [&transition](const Module& m) {
            return m.compartment == transition.compartment && m.symbol == transition.required_symbol;
        });
    }
    return true;
}
void Runtime::rewrite_modules(Id& next_id) {
    module_buffer_.clear();
    for (const auto& module : modules_) {
        const Rule* selected = nullptr;
        for (auto r : model_->rules_by_symbol[module.symbol]) {
            const auto& rule = model_->rules[r];
            if ((rule.compartment == no_index || rule.compartment == module.compartment) &&
                module.age >= rule.min_age && module.age <= rule.max_age &&
                module.value >= rule.min_value && module.value <= rule.max_value && guards(rule.reads, rule.inhibitors, rule.concentrations)) {
                selected = &rule;
                break;
            }
        }
        if (selected == nullptr) module_buffer_.push_back(module);
        else {
            bool first = true;
            for (const auto& successor : selected->successors) {
                Module output = module;
                output.id = first ? module.id : allocate(next_id);
                first = false;
                output.symbol = successor.symbol;
                output.value = successor.fixed_value ? successor.value : module.value + successor.value_delta;
                require(output.value >= -static_cast<Count>(max_integer) && output.value <= static_cast<Count>(max_integer), "L parameter overflow");
                output.age = successor.fixed_age ? successor.age : later(module.age, successor.age_delta);
                module_buffer_.push_back(output);
            }
        }
        require(module_buffer_.size() <= model_->max_modules, "L module budget exhausted");
    }
    std::sort(module_buffer_.begin(), module_buffer_.end(), [](const Module& a, const Module& b) { return a.id < b.id; });
}
void Runtime::step() {
    const Tick end = later(tick_, 1);
    Id next_module = next_module_;
    const bool rewrite = end % model_->rewrite_interval == 0;
    if (rewrite) rewrite_modules(next_module); // All rules read the old marking and modules.

    if (mode_ == ExecutionMode::reference) {
        enabled_.clear();
        for (std::size_t i = 0; i < model_->transitions.size(); ++i) {
            ++statistics_.guard_evaluations;
            if (enabled(model_->transitions[i])) enabled_.insert(i);
        }
    } else {
        for (auto i : dirty_list_) {
            ++statistics_.guard_evaluations;
            if (enabled(model_->transitions[i])) enabled_.insert(i);
            else enabled_.erase(i);
            dirty_[i] = false;
        }
    }
    dirty_list_.clear();
    if (mode_ == ExecutionMode::reference) std::fill(dirty_.begin(), dirty_.end(), false);
    for (auto i : enabled_) {
        const auto& transition = model_->transitions[i];
        if (next_ready_[i] > tick_) continue;
        bool available = true;
        for (const auto& a : transition.inputs) if (marking_[a.place] < a.weight) { available = false; break; }
        for (const auto& a : transition.field_inputs) if (!fields_.available(a)) { available = false; break; }
        if (!available) continue;
        const auto due = later(tick_, transition.delay);
        const auto ready = later(tick_, transition.period);
        const auto event_id = allocate(next_event_);
        for (const auto& a : transition.inputs) {
            marking_[a.place] -= a.weight;
            add(reacting_[model_->places[a.place].species], a.weight);
            dirty_place(a.place);
        }
        for (const auto& a : transition.field_inputs) {
            fields_.reserve(a);
            add(reacting_[model_->field_layout.fields[a.field].species], a.weight);
        }
        events_.push({due, event_id, i});
        next_ready_[i] = ready;
        ++firing_counts_[i];
        ++statistics_.firings;
    }
    move_particles(end);
    statistics_.field_flux_updates += fields_.advance();
    while (!events_.empty() && events_.top().due <= end) {
        auto event = events_.top();
        events_.pop();
        complete(event);
    }
    for (auto i : model_->field_dependencies) dirty_transition(i);
    if (rewrite) {
        const bool same_topology = modules_.size() == module_buffer_.size() &&
            std::equal(modules_.begin(), modules_.end(), module_buffer_.begin(), [](const Module& a, const Module& b) {
                return a.id == b.id && a.compartment == b.compartment && a.symbol == b.symbol;
            });
        if (!same_topology) {
            // Topology is committed at the barrier; dependent guards are reevaluated next tick.
            for (const auto& m : modules_) dirty_compartment(m.compartment);
            for (const auto& m : module_buffer_) dirty_compartment(m.compartment);
        }
        modules_.swap(module_buffer_);
        next_module_ = next_module;
    }
    tick_ = end;
}
void Runtime::advance(Tick ticks) {
    require(!failed_, "failed run requires reset or checkpoint restore");
    try {
        later(tick_, ticks); // Reject overflow even for an otherwise empty model.
        for (Tick i = 0; i < ticks; ++i) step();
    } catch (...) {
        failed_ = true; // Resource limits halt a run; partial steps cannot be continued or checkpointed.
        throw;
    }
}
void Runtime::complete(const ReactionEvent& event) {
    const auto& transition = model_->transitions[event.transition];
    auto next_total = total_quanta_;
    if (model_->spatial) {
        // Check the combined budget before any completion changes pools. Transfers
        // and reservation conserve it; only actual reaction inputs/outputs change it.
        auto consume = [&](Count amount) {
            const auto q = amount * field_quantum;
            require(next_total >= q, "invalid total reaction quantity"); next_total -= q;
        };
        for (const auto& a : transition.inputs) consume(a.weight);
        for (const auto& a : transition.field_inputs) consume(a.weight);
        for (const auto& a : transition.outputs) add(next_total, a.weight * field_quantum);
        for (const auto& a : transition.field_outputs) add(next_total, a.weight * field_quantum);
    }
    for (const auto& a : transition.inputs) {
        auto species = model_->places[a.place].species;
        reacting_[species] -= a.weight;
        add(consumed_[species], a.weight);
    }
    for (const auto& a : transition.field_inputs) {
        auto species = model_->field_layout.fields[a.field].species;
        reacting_[species] -= a.weight; add(consumed_[species], a.weight);
    }
    for (const auto& a : transition.outputs) {
        add(produced_[model_->places[a.place].species], a.weight);
        if (a.route == no_index) {
            add(marking_[a.place], a.weight);
            dirty_place(a.place);
        } else launch(a, event.due);
    }
    for (const auto& a : transition.field_outputs) {
        fields_.produce(a, model_->compartments[transition.compartment].domain);
        add(produced_[model_->field_layout.fields[a.field].species], a.weight);
    }
    total_quanta_ = next_total;
}
void Runtime::launch(const Arc& arc, Tick departed) {
    const auto& route = model_->routes[arc.route];
    auto number = route.kind == TransportKind::directed ? Count{1} : arc.weight;
    require(number <= static_cast<Count>(model_->max_particles - particles_.size()), "particle budget exhausted");
    for (Count i = 0; i < number; ++i) {
        Particle particle;
        particle.id = allocate(next_particle_);
        particle.route = arc.route;
        particle.place = arc.place;
        particle.amount = route.kind == TransportKind::directed ? arc.weight : Count{1};
        particle.departed = departed;
        particle.arrival = route.kind == TransportKind::directed ? later(departed, route.travel_ticks) : 0;
        particle.position = model_->compartments[route.source].position;
        if (route.kind == TransportKind::diffusion) seed_pcg(particle.rng_state, particle.rng_increment, seed_, particle.id);
        particles_.push_back(particle);
    }
}
void Runtime::move_particles(Tick end) {
    std::size_t kept = 0;
    for (auto particle : particles_) {
        const auto& route = model_->routes[particle.route];
        bool arrived = false;
        if (route.kind == TransportKind::directed) {
            arrived = end >= particle.arrival;
            const double ratio = static_cast<double>(end - particle.departed) / static_cast<double>(route.travel_ticks);
            for (std::size_t d = 0; d < 3; ++d) {
                const double start = model_->compartments[route.source].position[d];
                particle.position[d] = start + std::min(1.0, ratio) * (model_->compartments[route.target].position[d] - start);
            }
        } else {
            double distance = 0;
            const double sigma = std::sqrt(2.0 * route.diffusion * model_->tick_seconds);
            for (std::size_t d = 0; d < 3; ++d) {
                particle.position[d] = reflect(particle.position[d] + sigma * normal_pcg(particle.rng_state, particle.rng_increment), model_->space_min[d], model_->space_max[d]);
                const double delta = particle.position[d] - model_->compartments[route.target].position[d];
                distance += delta * delta;
            }
            arrived = distance <= route.radius * route.radius;
        }
        ++statistics_.particle_steps;
        if (arrived) { add(marking_[particle.place], particle.amount); dirty_place(particle.place);
            fields_.transport_arrived(route, model_->places[particle.place].species, particle.amount); }
        else particles_[kept++] = particle;
    }
    particles_.resize(kept);
}
void Runtime::apply_inputs(const std::vector<Input>& batch) {
    require(!failed_, "failed run requires reset or checkpoint restore");
    auto next_marking = marking_;
    auto next_in = external_in_;
    auto next_out = external_out_;
    auto next_fields = fields_;
    std::vector<Count> delta(marking_.size(), 0);
    for (const auto& input : batch) {
        require(input.delta >= -static_cast<Count>(max_integer) && input.delta <= static_cast<Count>(max_integer), "input delta out of range");
        if (!input.domain.empty()) { require(input.place.empty(), "input cannot mix place and field"); next_fields.dose(input.domain, input.species, input.delta, input.position); continue; }
        auto& total = delta[model_->place_index(input.place)];
        require((input.delta >= 0 && total <= static_cast<Count>(max_integer) - input.delta) ||
                (input.delta < 0 && total >= -static_cast<Count>(max_integer) - input.delta), "input batch overflow");
        total += input.delta;
    }
    for (std::size_t i = 0; i < delta.size(); ++i) {
        const auto result = marking_[i] + delta[i];
        require(result >= 0 && result <= static_cast<Count>(max_integer), "input batch would create invalid marking");
        next_marking[i] = result;
        if (delta[i] >= 0) add(next_in[model_->places[i].species], delta[i]);
        else add(next_out[model_->places[i].species], -delta[i]);
    }
    auto next_total = total_quanta_;
    if (model_->spatial) {
        Count total=0; for(auto q:next_fields.totals()) add(total,q);
        for(auto q:next_marking) { require(q<=static_cast<Count>(max_integer)/field_quantum,"place exceeds v2 quantum range"); add(total,q*field_quantum); }
        for(auto q:reacting_) { require(q<=static_cast<Count>(max_integer)/field_quantum,"reaction exceeds v2 quantum range"); add(total,q*field_quantum); }
        for(const auto& p:particles_) { require(p.amount<=static_cast<Count>(max_integer)/field_quantum,"transport exceeds v2 quantum range"); add(total,p.amount*field_quantum); }
        next_total = total;
    }
    marking_.swap(next_marking); fields_ = std::move(next_fields);
    external_in_.swap(next_in);
    external_out_.swap(next_out);
    total_quanta_ = next_total;
    for (std::size_t i = 0; i < delta.size(); ++i) if (delta[i] != 0) dirty_place(i);
    for(auto i:model_->field_dependencies) dirty_transition(i);
}
Count Runtime::measure_total_quanta() const {
    Count total = 0;
    for (auto q : fields_.totals()) add(total, q);
    auto include = [&](Count amount) {
        require(amount >= 0 && amount <= static_cast<Count>(max_integer) / field_quantum, "v2 quantum range exceeded");
        add(total, amount * field_quantum);
    };
    for (auto amount : marking_) include(amount);
    for (auto amount : reacting_) include(amount);
    for (const auto& p : particles_) include(p.amount);
    return total;
}
void Runtime::check_invariants() const {
    std::vector<Count> initial(model_->species.size()), free(initial), transit(initial), pending(initial);
    for (std::size_t i = 0; i < marking_.size(); ++i) {
        require(marking_[i] >= 0, "negative marking");
        add(initial[model_->places[i].species], model_->places[i].initial);
        add(free[model_->places[i].species], marking_[i]);
    }
    for (const auto& particle : particles_) add(transit[model_->places.at(particle.place).species], particle.amount);
    auto queue = events_;
    while (!queue.empty()) {
        const auto& event = queue.top();
        require(event.due > tick_, "overdue reaction");
        for (const auto& arc : model_->transitions.at(event.transition).inputs) add(pending[model_->places[arc.place].species], arc.weight);
        for (const auto& arc : model_->transitions.at(event.transition).field_inputs) add(pending[model_->field_layout.fields[arc.field].species], arc.weight);
        queue.pop();
    }
    require(pending == reacting_, "reaction pool does not match pending events");
    const auto field_totals = fields_.totals();
    Count global_quanta=0;
    for (std::size_t i = 0; i < initial.size(); ++i) {
        const auto actual=free[i]+reacting_[i]+transit[i];
        const auto expected=initial[i]+produced_[i]+external_in_[i]-consumed_[i]-external_out_[i];
        if (!model_->spatial) require(actual==expected, "species balance violated: " + model_->species[i]);
        else {
            require(actual<=static_cast<Count>(max_integer)/field_quantum && std::abs(expected)<=static_cast<Count>(max_integer)/field_quantum,"v2 quantum range exceeded");
            const auto actual_q=actual*field_quantum+field_totals[i];
            const auto expected_q=expected*field_quantum+model_->field_layout.initial_species[i]+fields_.external_in()[i]-fields_.external_out()[i];
            require(actual_q==expected_q,"field species balance violated: "+model_->species[i]);add(global_quanta,actual_q);
        }
    }
    if (model_->spatial) require(global_quanta == total_quanta_, "derived total quantum cache mismatch");
}
} // namespace simcell
