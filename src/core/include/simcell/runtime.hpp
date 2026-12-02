#pragma once

#include "simcell/fields.hpp"
#include "simcell/model.hpp"
#include <optional>
#include <queue>
#include <set>

namespace simcell {
enum class ExecutionMode { indexed, reference };
struct Input {
    std::string place;
    Count delta{};
    std::string domain, species;
    std::optional<Vec3> position;
    Input() = default;
    Input(std::string name, Count change) : place(std::move(name)), delta(change) {}
};
Input parse_input(const Json &value);
struct Statistics {
    std::uint64_t guard_evaluations{}, firings{}, particle_steps{}, field_flux_updates{};
};
struct ReactionEvent {
    Tick due{};
    Id id{};
    std::size_t transition{};
    bool operator>(const ReactionEvent &other) const { return due != other.due ? due > other.due : id > other.id; }
};
struct Particle {
    Id id{};
    std::size_t route{}, place{};
    Count amount{};
    Tick departed{}, arrival{};
    Vec3 position{};
    std::uint64_t rng_state{}, rng_increment{};
};

class Runtime {
  public:
    explicit Runtime(std::shared_ptr<const Model> model, std::uint64_t seed = 42,
                     ExecutionMode mode = ExecutionMode::indexed);
    void advance(Tick ticks);
    void reset();
    void apply_inputs(const std::vector<Input> &batch); // Atomic at the current boundary.
    Tick tick() const { return tick_; }
    bool failed() const { return failed_; }
    Count amount(const std::string &place) const { return marking_.at(model_->place_index(place)); }
    const std::vector<Module> &modules() const { return modules_; }
    const std::vector<Particle> &particles() const { return particles_; }
    const Statistics &statistics() const { return statistics_; }
    const Model &model() const { return *model_; }
    const FieldRuntime &fields() const { return fields_; }
    Json state() const; // Complete causal state; diagnostic counters are excluded.
    Json manifest() const;
    Json checkpoint() const;
    void restore(const Json &checkpoint); // Strong guarantee: invalid input leaves this run untouched.
    void check_invariants() const;

  private:
    std::shared_ptr<const Model> model_;
    std::uint64_t seed_{};
    ExecutionMode mode_{};
    Tick tick_{};
    bool failed_{};
    Id next_module_{1}, next_particle_{1}, next_event_{1};
    std::vector<Count> marking_, reacting_, produced_, consumed_, external_in_, external_out_;
    std::vector<Tick> next_ready_;
    std::vector<std::uint64_t> firing_counts_;
    std::vector<Module> modules_, module_buffer_;
    std::vector<Particle> particles_;
    std::priority_queue<ReactionEvent, std::vector<ReactionEvent>, std::greater<>> events_;
    std::vector<bool> dirty_;
    std::vector<std::size_t> dirty_list_;
    std::set<std::size_t> enabled_;
    Statistics statistics_;
    FieldRuntime fields_;
    Count total_quanta_{}; // Derived budget cache, never an additional checkpoint authority.

    void step();
    bool guards(const std::vector<Arc> &reads, const std::vector<Arc> &inhibitors,
                const std::vector<ConcentrationGuard> &concentrations = {}) const;
    bool enabled(const Transition &transition) const;
    void dirty_place(std::size_t place);
    void dirty_compartment(std::size_t compartment);
    void dirty_transition(std::size_t transition);
    void invalidate_cache();
    void rewrite_modules(Id &next_id);
    void complete(const ReactionEvent &event);
    void launch(const Arc &arc, Tick departed);
    void move_particles(Tick end);
    void load_state(const Json &state);
    Count measure_total_quanta() const;
};

// Fully specified PCG XSH-RR 64/32; also exposed to verify published reference words.
std::uint32_t pcg32(std::uint64_t &state, std::uint64_t increment);
void seed_pcg(std::uint64_t &state, std::uint64_t &increment, std::uint64_t seed, std::uint64_t stream);
double normal_pcg(std::uint64_t &state, std::uint64_t increment);
double reflect(double value, double low, double high);
} // namespace simcell
