#pragma once
#include "simcell/model.hpp"
#include <optional>

namespace simcell {
class FieldRuntime {
  public:
    void reset(const Model *model);
    bool available(const FieldArc &arc) const;
    void reserve(const FieldArc &arc);
    void produce(const FieldArc &arc, std::size_t source_domain);
    void transport_arrived(const Route &route, std::size_t species, Count amount);
    bool accepts(const ConcentrationGuard &guard) const;
    Count sampled(const ConcentrationGuard &guard) const;
    double concentration(const ConcentrationGuard &guard) const;
    Count domain_amount(std::size_t field, std::size_t domain) const;
    void dose(const std::string &domain, const std::string &species, Count delta, const std::optional<Vec3> &position);
    std::uint64_t advance();
    std::vector<Count> totals() const;
    const std::vector<Count> &external_in() const { return external_in_; }
    const std::vector<Count> &external_out() const { return external_out_; }
    Json state() const;
    void restore(const Json &state);

  private:
    const Model *model_{};
    std::vector<std::vector<Count>> amounts_, membrane_net_;
    std::vector<std::vector<double>> residuals_;
    std::vector<Count> external_in_, external_out_;
    std::vector<Count> next_, available_; // Derived reusable work buffers, never checkpoint state.
    void record(std::size_t membrane, std::size_t field, Count delta);
};
} // namespace simcell
