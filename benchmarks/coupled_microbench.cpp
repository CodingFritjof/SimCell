// Exploratory benchmark, not a general Petri-net or L-system implementation.
// One token per ring net; one parametric, non-growing L-module per net.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <vector>

struct Module {
    std::uint32_t kind, age;
    bool operator==(const Module&) const = default;
};
struct State {
    std::vector<std::uint32_t> position;
    std::vector<Module> modules;
    bool operator==(const State&) const = default;
};
struct Result { State state; double milliseconds; };

State initial(std::uint32_t entities, std::uint32_t places) {
    State state;
    for (std::uint32_t i = 0; i < entities; ++i) {
        state.position.push_back((17 * i + 3) % places);
        state.modules.push_back({i % 2, i % 7});
    }
    return state;
}

// Both directions read the previous macrostep, independent of traversal order.
Module rewrite(Module old, std::uint32_t old_position) {
    return {(old.kind + (old_position % 3 == 0 ? 1u : 0u)) % 2,
            old.age + 1 + (old_position & 1)};
}
bool fire(Module old) { return (old.age + old.kind) % 4 != 0; }

Result full_scan(std::uint32_t entities, std::uint32_t places, std::uint32_t steps) {
    auto state = initial(entities, places);
    std::vector<std::uint8_t> marking(static_cast<std::size_t>(entities) * places, 0);
    for (std::uint32_t i = 0; i < entities; ++i)
        marking[static_cast<std::size_t>(i) * places + state.position[i]] = 1;
    std::vector<Module> next(entities);
    const auto begin = std::chrono::steady_clock::now();
    for (std::uint32_t step = 0; step < steps; ++step) {
        for (std::uint32_t i = 0; i < entities; ++i) {
            const auto offset = static_cast<std::size_t>(i) * places;
            std::uint32_t active = 0;
            for (std::uint32_t p = 0; p < places; ++p)
                if (marking[offset + p] != 0) active = p;
            next[i] = rewrite(state.modules[i], active);
            if (fire(state.modules[i])) {
                marking[offset + active] = 0;
                marking[offset + (active + 1) % places] = 1;
            }
        }
        state.modules.swap(next);
    }
    const auto end = std::chrono::steady_clock::now();
    for (std::uint32_t i = 0; i < entities; ++i) {
        std::uint32_t tokens = 0;
        for (std::uint32_t p = 0; p < places; ++p) {
            const auto value = marking[static_cast<std::size_t>(i) * places + p];
            tokens += value;
            if (value) state.position[i] = p;
        }
        if (tokens != 1) throw std::runtime_error("token invariant failed");
    }
    return {std::move(state), std::chrono::duration<double, std::milli>(end - begin).count()};
}

Result indexed(std::uint32_t entities, std::uint32_t places, std::uint32_t steps) {
    auto state = initial(entities, places);
    std::vector<Module> next(entities);
    const auto begin = std::chrono::steady_clock::now();
    for (std::uint32_t step = 0; step < steps; ++step) {
        for (std::uint32_t i = 0; i < entities; ++i) {
            const auto old_position = state.position[i];
            next[i] = rewrite(state.modules[i], old_position);
            if (fire(state.modules[i])) state.position[i] = (old_position + 1) % places;
        }
        state.modules.swap(next);
    }
    const auto end = std::chrono::steady_clock::now();
    return {std::move(state), std::chrono::duration<double, std::milli>(end - begin).count()};
}

void check(const State& lhs, const State& rhs) {
    if (!(lhs == rhs)) throw std::runtime_error("complete canonical states differ");
}
std::uint64_t checksum(const State& state) {
    std::uint64_t hash = 1469598103934665603ull;
    for (std::size_t i = 0; i < state.position.size(); ++i)
        for (auto value : {state.position[i], state.modules[i].kind, state.modules[i].age})
            hash = (hash ^ value) * 1099511628211ull;
    return hash;
}
double median(std::vector<double> samples) {
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

int main() {
    try {
        // Equality at many boundaries, including zero steps and wraparound.
        for (auto places : {2u, 3u, 32u, 128u})
            for (auto steps : {0u, 1u, 2u, 7u, 129u})
                check(full_scan(17, places, steps).state, indexed(17, places, steps).state);
        const auto one = indexed(1, 2, 1).state;
        if (one.position != std::vector<std::uint32_t>{1} ||
            one.modules != std::vector<Module>{{0, 2}})
            throw std::runtime_error("hand-calculated one-step fixture failed");
        std::cout << "places,entities,steps,repeats,full_scan_median_ms,indexed_median_ms,ratio,checksum\n";
        for (auto places : {2u, 32u, 128u}) {
            constexpr std::uint32_t entities = 512, steps = 2048, repeats = 7;
            check(full_scan(entities, places, 128).state, indexed(entities, places, 128).state);
            std::vector<double> full_times, index_times;
            std::uint64_t hash = 0;
            for (std::uint32_t repeat = 0; repeat < repeats; ++repeat) {
                Result full, fast;
                if (repeat % 2 == 0) {
                    full = full_scan(entities, places, steps);
                    fast = indexed(entities, places, steps);
                } else {
                    fast = indexed(entities, places, steps);
                    full = full_scan(entities, places, steps);
                }
                check(full.state, fast.state);
                hash = checksum(fast.state);
                full_times.push_back(full.milliseconds);
                index_times.push_back(fast.milliseconds);
            }
            const auto a = median(full_times), b = median(index_times);
            std::cout << places << ',' << entities << ',' << steps << ',' << repeats << ','
                      << std::fixed << std::setprecision(6) << a << ',' << b << ',' << a / b
                      << ',' << hash << '\n';
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
