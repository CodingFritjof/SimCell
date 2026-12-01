#include "simcell/live.hpp"
#include <chrono>
#include <condition_variable>
#include <future>
#include <iostream>
#include <mutex>
#include <optional>
#include <thread>

namespace simcell {
namespace {
// Only this thread writes stdout. Reliable replies may block the command reader;
// snapshots overwrite one slot. Neither queue ever blocks the simulation owner.
class Output {
    std::mutex mutex_;
    std::condition_variable changed_;
    std::deque<Json> replies_;
    std::optional<Json> snapshot_;
    bool finished_{};
    std::thread writer_;
public:
    Output() : writer_([this] {
        for (;;) {
            Json message;
            {
                std::unique_lock lock(mutex_);
                changed_.wait(lock, [this] { return finished_ || !replies_.empty() || snapshot_.has_value(); });
                if (!replies_.empty()) { message = std::move(replies_.front()); replies_.pop_front(); }
                else if (snapshot_) { message = std::move(*snapshot_); snapshot_.reset(); }
                else break;
            }
            changed_.notify_all();
            std::cout << message.dump() << '\n' << std::flush;
        }
    }) {}
    void snapshot(Json value) {
        { std::lock_guard lock(mutex_); snapshot_ = std::move(value); }
        changed_.notify_all();
    }
    void reply(Json value) {
        { std::unique_lock lock(mutex_); changed_.wait(lock, [this] { return replies_.size() < 8; }); replies_.push_back(std::move(value)); }
        changed_.notify_all();
    }
    void finish() {
        { std::lock_guard lock(mutex_); finished_ = true; }
        changed_.notify_all(); writer_.join();
    }
};
struct Task { Json command; std::promise<Json> reply; };
} // namespace

int run_live_protocol(std::shared_ptr<const Model> model, std::uint64_t seed, HistoryOptions options) {
    std::ios::sync_with_stdio(false); std::cin.tie(nullptr);
    LiveSession session(std::move(model), seed, options);
    Output output;
    std::mutex mutex; std::condition_variable changed;
    std::optional<std::shared_ptr<Task>> pending;
    auto request = [&](Json command) {
        auto task = std::make_shared<Task>(); task->command = std::move(command);
        auto result = task->reply.get_future();
        { std::lock_guard lock(mutex); pending = task; }
        changed.notify_one(); return result.get();
    };
    std::thread owner([&] {
        using Clock = std::chrono::steady_clock;
        auto now = Clock::now(), next_tick = now, last_snapshot = now;
        std::uint64_t serial = 0;
        auto event = [&](bool model_info) { auto value = session.view(model_info); value["serial"] = ++serial; return value; };
        auto ready = event(true); ready["type"] = "ready"; output.snapshot(std::move(ready));
        while (!session.quitting()) {
            std::shared_ptr<Task> task;
            {
                std::unique_lock lock(mutex);
                if (session.running()) changed.wait_until(lock, next_tick, [&] { return pending.has_value(); });
                else changed.wait(lock, [&] { return pending.has_value(); });
                if (pending) { task = std::move(*pending); pending.reset(); }
            }
            if (task) {
                const bool was_running = session.running(); const auto old_period = session.seconds_per_tick();
                Json extra; std::string error;
                try { extra = session.command(task->command); } catch (const std::exception& failure) { error = failure.what(); }
                if (session.running() && (!was_running || session.seconds_per_tick() != old_period))
                    next_tick = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(session.seconds_per_tick()));
                auto reply = event(true); reply["type"] = "reply"; reply["id"] = task->command.at("id");
                reply["ok"] = error.empty();
                if (!error.empty()) reply["error"] = error;
                if (extra.is_object()) for (auto it = extra.begin(); it != extra.end(); ++it) reply[it.key()] = std::move(it.value());
                task->reply.set_value(std::move(reply));
            }
            now = Clock::now();
            if (session.running() && now >= next_tick) {
                try { session.advance(); } catch (const std::exception& failure) { session.fault(failure.what()); }
                next_tick += std::max(Clock::duration{1}, std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(session.seconds_per_tick())));
                if (!session.running() || now - last_snapshot >= std::chrono::milliseconds(100)) {
                    auto value = event(false); value["type"] = "snapshot"; output.snapshot(std::move(value)); last_snapshot = now;
                }
            }
        }
    });
    bool shutdown = false;
    std::string line;
    // Read a bounded line even if a local protocol client sends no newline.
    for (;;) {
        line.clear(); bool oversized = false; char c{}; bool read = false;
        while (std::cin.get(c)) { read = true; if (c == '\n') break; if (line.size() < 2 * 1024 * 1024) line += c; else oversized = true; }
        if (!read) break;
        if (line.empty() && !oversized) continue;
        try {
            require(!oversized, "command exceeds 2 MiB");
            auto command = parse_document(line); natural(command.at("id"), "command id");
            auto reply = request(command); shutdown = command.value("op", Json()) == "shutdown" && reply.value("ok", false);
            output.reply(std::move(reply)); if (shutdown) break;
        } catch (const std::exception& failure) { output.reply({{"type", "reply"}, {"id", 0}, {"ok", false}, {"error", failure.what()}}); }
        if (!std::cin) break;
    }
    if (!shutdown) output.reply(request({{"id", 0}, {"op", "shutdown"}}));
    owner.join(); output.finish(); return 0;
}
} // namespace simcell
