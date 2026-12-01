#include "simcell/live.hpp"
#include <algorithm>

namespace simcell {
namespace {
void fields(const Json& object, std::initializer_list<const char*> names) {
    require(object.is_object(), "command must be an object");
    for (auto it = object.begin(); it != object.end(); ++it)
        require(std::find(names.begin(), names.end(), it.key()) != names.end(), "unknown command field: " + it.key());
}
} // namespace

LiveSession::LiveSession(std::shared_ptr<const Model> model, std::uint64_t seed, HistoryOptions options)
    : model_(std::move(model)), seed_(seed), runtime_(model_, seed), options_(options) {
    require(options.ticks >= 1 && options.ticks <= 1000000 && options.checkpoint_every >= 1 &&
        options.checkpoint_every <= options.ticks && options.bytes >= 16384, "invalid history configuration");
    remember();
}
void LiveSession::require_paused() const {
    require(!running(), "pause the native simulation before editing, stepping or loading a model");
    require(!runtime_.failed() && error_.empty(), "reset the failed live session first");
}
void LiveSession::remember() {
    auto checkpoint = runtime_.checkpoint();
    const auto bytes = checkpoint.dump().size();
    if (!checkpoints_.empty() && checkpoints_.back().tick == runtime_.tick()) {
        checkpoint_bytes_ -= checkpoints_.back().bytes;
        checkpoints_.pop_back();
    }
    checkpoint_bytes_ += bytes;
    checkpoints_.push_back({runtime_.tick(), cursor_, std::move(checkpoint), bytes});
    prune();
}
void LiveSession::prune() {
    const Tick threshold = frontier_ > options_.ticks ? frontier_ - options_.ticks : 0;
    auto drop_front = [this] {
        checkpoint_bytes_ -= checkpoints_.front().bytes;
        checkpoints_.pop_front();
        while (!changes_.empty() && changes_.front().id <= checkpoints_.front().cursor) {
            change_bytes_ -= changes_.front().bytes;
            changes_.pop_front();
        }
    };
    while (checkpoints_.size() > 1 && (checkpoints_[1].tick <= threshold || checkpoint_bytes_ + change_bytes_ > options_.bytes)) drop_front();
    while (!changes_.empty() && changes_.front().id <= checkpoints_.front().cursor) {
        change_bytes_ -= changes_.front().bytes;
        changes_.pop_front();
    }
}
void LiveSession::reset_history() {
    checkpoints_.clear(); changes_.clear(); checkpoint_bytes_ = change_bytes_ = 0;
    cursor_ = 0; next_change_ = 1; frontier_ = 0; ++generation_;
    error_.clear(); status_ = "ready"; remember();
}
void LiveSession::branch() {
    if (runtime_.tick() == frontier_) return;
    while (!checkpoints_.empty() && checkpoints_.back().tick > runtime_.tick()) {
        checkpoint_bytes_ -= checkpoints_.back().bytes; checkpoints_.pop_back();
    }
    while (!changes_.empty() && changes_.back().id > cursor_) {
        change_bytes_ -= changes_.back().bytes; changes_.pop_back();
    }
    frontier_ = runtime_.tick(); ++generation_; remember();
}
void LiveSession::seek(Tick target) {
    require(error_.empty() && !runtime_.failed(), "reset the failed live session first");
    require(target >= checkpoints_.front().tick && target <= frontier_, "tick is outside retained native history");
    auto saved = checkpoints_.begin();
    for (auto it = checkpoints_.begin(); it != checkpoints_.end() && it->tick <= target; ++it) saved = it;
    Runtime candidate(model_, seed_); candidate.restore(saved->checkpoint);
    Id cursor = saved->cursor;
    for (const auto& change : changes_) {
        if (change.id <= cursor || change.tick > target) continue;
        candidate.advance(change.tick - candidate.tick()); candidate.apply_inputs(change.inputs); cursor = change.id;
    }
    candidate.advance(target - candidate.tick()); candidate.check_invariants();
    runtime_ = std::move(candidate); cursor_ = cursor; status_ = "paused";
}
void LiveSession::advance(Tick ticks) {
    require(error_.empty() && !runtime_.failed(), "reset the failed live session first");
    for (Tick i = 0; i < ticks; ++i) {
        const auto old_frontier = frontier_;
        runtime_.advance(1);
        for (const auto& change : changes_) {
            if (change.id <= cursor_) continue;
            require(change.tick >= runtime_.tick(), "input replay cursor is inconsistent");
            if (change.tick > runtime_.tick()) break;
            runtime_.apply_inputs(change.inputs); cursor_ = change.id;
        }
        frontier_ = std::max(frontier_, runtime_.tick());
        if (runtime_.tick() > old_frontier && runtime_.tick() % options_.checkpoint_every == 0) remember();
    }
}
void LiveSession::fault(const std::string& message) { status_ = "error"; error_ = message; }

Json LiveSession::view(bool include_model) const {
    Json result{{"format", "simcell.live.v1"}, {"state", runtime_.state()}, {"manifest", runtime_.manifest()},
        {"session", {{"status", status_}, {"error", error_}, {"speed", speed_}, {"generation", generation_},
            {"earliest_tick", checkpoints_.front().tick}, {"frontier_tick", frontier_},
            {"checkpoint_count", checkpoints_.size()}, {"history_bytes", checkpoint_bytes_ + change_bytes_},
            {"history_budget_bytes", options_.bytes}, {"checkpoint_every", options_.checkpoint_every}}}};
    if (include_model) result["model"] = model_->document;
    return result;
}
Json LiveSession::command(const Json& command) {
    require(command.is_object() && command.at("op").is_string(), "op must be a string");
    const auto op = command.at("op").get<std::string>();
    if (op == "status" || op == "checkpoint") {
        fields(command, {"id", "op"});
        if (op == "checkpoint") return {{"checkpoint", runtime_.checkpoint()}};
    } else if (op == "start") {
        fields(command, {"id", "op"}); require(error_.empty() && !runtime_.failed(), "reset the failed live session first");
        status_ = "running";
    } else if (op == "pause" || op == "stop") {
        fields(command, {"id", "op"}); if (error_.empty()) status_ = op == "pause" ? "paused" : "stopped";
    } else if (op == "reset") {
        fields(command, {"id", "op"}); runtime_.reset(); reset_history();
    } else if (op == "seek") {
        fields(command, {"id", "op", "tick"}); seek(natural(command.at("tick"), "seek tick"));
    } else if (op == "step") {
        fields(command, {"id", "op", "ticks"}); require_paused();
        const auto ticks = natural(command.value("ticks", Json(1)), "step ticks", true);
        require(ticks <= options_.ticks, "step exceeds history window");
        advance(ticks); status_ = "paused";
    } else if (op == "speed") {
        fields(command, {"id", "op", "speed"});
        const auto speed = finite_number(command.at("speed"), "speed");
        require(speed >= 0.01 && speed <= 1024, "speed must be between 0.01 and 1024"); speed_ = speed;
    } else if (op == "inputs") {
        fields(command, {"id", "op", "inputs"}); require_paused();
        const auto& values = command.at("inputs");
        require(values.is_array() && !values.empty() && values.size() <= 256, "input batch must contain 1..256 deltas");
        std::vector<Input> inputs;
        for (const auto& value : values) {
            fields(value, {"place", "delta"});
            inputs.push_back({value.at("place").get<std::string>(), integer(value.at("delta"), "input delta")});
        }
        Runtime candidate = runtime_; candidate.apply_inputs(inputs); candidate.check_invariants();
        require(next_change_ < max_integer, "input journal ID budget exhausted");
        branch(); runtime_ = std::move(candidate);
        const auto bytes = values.dump().size();
        cursor_ = next_change_++; changes_.push_back({cursor_, runtime_.tick(), std::move(inputs), bytes}); change_bytes_ += bytes;
        remember(); status_ = "paused";
    } else if (op == "model") {
        fields(command, {"id", "op", "model", "model_text"}); require_paused();
        require(command.contains("model") != command.contains("model_text"), "provide exactly one model or model_text");
        auto document = command.contains("model_text") ? parse_document(command.at("model_text").get<std::string>()) : command.at("model");
        auto candidate_model = Model::compile(std::move(document)); Runtime candidate(candidate_model, seed_);
        model_ = std::move(candidate_model); runtime_ = std::move(candidate); reset_history();
    } else if (op == "shutdown") {
        fields(command, {"id", "op"}); quitting_ = true; if (error_.empty()) status_ = "stopped";
    } else require(false, "unknown operation: " + op);
    return Json::object();
}
} // namespace simcell
