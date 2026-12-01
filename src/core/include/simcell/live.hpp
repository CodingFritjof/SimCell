#pragma once
#include "simcell/runtime.hpp"
#include <deque>

namespace simcell {
struct HistoryOptions {
    Tick ticks{4096};
    Tick checkpoint_every{128};
    std::size_t bytes{64 * 1024 * 1024};
};

// Used by one native owner thread. HTTP and observer threads never access Runtime.
class LiveSession {
public:
    LiveSession(std::shared_ptr<const Model> model, std::uint64_t seed, HistoryOptions options = {});
    Json command(const Json& command);
    Json view(bool include_model = true) const;
    void advance(Tick ticks = 1);
    void fault(const std::string& message);
    bool running() const { return status_ == "running"; }
    bool quitting() const { return quitting_; }
    double seconds_per_tick() const { return model_->tick_seconds / speed_; }

private:
    struct Saved { Tick tick{}; Id cursor{}; Json checkpoint; std::size_t bytes{}; };
    struct Change { Id id{}; Tick tick{}; std::vector<Input> inputs; std::size_t bytes{}; };
    std::shared_ptr<const Model> model_;
    std::uint64_t seed_{};
    Runtime runtime_;
    HistoryOptions options_;
    std::deque<Saved> checkpoints_;
    std::deque<Change> changes_;
    std::size_t checkpoint_bytes_{}, change_bytes_{};
    Tick frontier_{};
    Id cursor_{}, next_change_{1}, generation_{1};
    std::string status_{"ready"}, error_;
    double speed_{1};
    bool quitting_{};

    void remember();
    void prune();
    void branch();
    void seek(Tick tick);
    void reset_history();
    void require_paused() const;
};

// Persistent NDJSON control channel. Simulation continues independently of stdin reads
// and stdout writes; EOF/shutdown releases the native worker and output thread.
int run_live_protocol(std::shared_ptr<const Model> model, std::uint64_t seed, HistoryOptions options);
} // namespace simcell
