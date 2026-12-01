#include "simcell/runtime.hpp"
#include "simcell/live.hpp"
#include <charconv>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <stdexcept>

namespace {
std::string read_file(const std::string& path) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("cannot read " + path);
    simcell::require(std::filesystem::file_size(path) <= 100000000, "input file exceeds 100 MB");
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}
void write_file(const std::string& path, const simcell::Json& document) {
    std::ofstream stream(path, std::ios::binary);
    if (!stream) throw std::runtime_error("cannot write " + path);
    stream << document.dump(2) << '\n';
    stream.close();
    if (!stream) throw std::runtime_error("incomplete write: " + path);
}
simcell::Tick number(const std::string& text, bool positive = false) {
    std::uint64_t value{};
    auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    simcell::require(parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size(), "invalid integer option: " + text);
    return simcell::natural(simcell::Json(value), "integer option", positive);
}
} // namespace

int main(int argc, char** argv) {
    try {
        std::map<std::string, std::string> options;
        bool validate = false;
        bool serve = false;
        for (int i = 1; i < argc; ++i) {
            std::string option = argv[i];
            if (option == "--help" || option == "-h") {
                std::cout << "SimCell native core\n"
                    "simcell --model MODEL.json [--ticks N] [--seed N] [--mode indexed|reference]\n"
                    "        [--output RUN.json --sample-every N --max-frames N]\n"
                    "        [--checkpoint STATE.json] [--resume STATE.json] [--inputs BATCH.json]\n"
                    "        [--validate] [--serve --history-ticks N --checkpoint-every N --history-mb N]\n"
                    "--serve: persistent native control via NDJSON stdin/stdout; start/pause/stop/seek.\n";
                return 0;
            }
            if (option == "--validate") { validate = true; continue; }
            if (option == "--serve") { serve = true; continue; }
            simcell::require(option == "--model" || option == "--ticks" || option == "--seed" || option == "--mode" ||
                option == "--output" || option == "--sample-every" || option == "--max-frames" ||
                option == "--checkpoint" || option == "--resume" || option == "--inputs" || option == "--history-ticks" ||
                option == "--checkpoint-every" || option == "--history-mb", "unknown option: " + option);
            simcell::require(i + 1 < argc && options.emplace(option, argv[i + 1]).second, "missing or duplicate option: " + option);
            ++i;
        }
        simcell::require(options.contains("--model"), "--model is required (see --help)");
        simcell::require(!(options.contains("--resume") && options.contains("--seed")), "--resume uses the checkpoint seed; do not also specify --seed");
        auto model = simcell::Model::compile(simcell::parse_document(read_file(options.at("--model"))));
        if (validate) { std::cout << "valid " << model->hash << '\n'; return 0; }
        auto get = [&options](const std::string& key, const std::string& fallback) {
            auto found = options.find(key);
            return found == options.end() ? fallback : found->second;
        };
        if (serve) {
            for (auto key : {"--ticks", "--output", "--sample-every", "--max-frames", "--checkpoint", "--resume", "--inputs", "--mode"})
                simcell::require(!options.contains(key), "batch option cannot be combined with --serve");
            auto mb = number(get("--history-mb", "64"), true);
            simcell::require(mb <= 1024, "history budget exceeds 1024 MiB");
            return simcell::run_live_protocol(model, number(get("--seed", "42")),
                {number(get("--history-ticks", "4096"), true), number(get("--checkpoint-every", "128"), true), static_cast<std::size_t>(mb) * 1024 * 1024});
        }
        for (auto key : {"--history-ticks", "--checkpoint-every", "--history-mb"})
            simcell::require(!options.contains(key), "history options require --serve");
        auto ticks = number(get("--ticks", "120"));
        auto interval = number(get("--sample-every", "1"), true);
        auto max_frames = number(get("--max-frames", "1201"), true);
        auto mode = get("--mode", "indexed");
        simcell::require(mode == "indexed" || mode == "reference", "--mode must be indexed or reference");
        simcell::Runtime run(model, number(get("--seed", "42")), mode == "indexed" ? simcell::ExecutionMode::indexed : simcell::ExecutionMode::reference);
        if (options.contains("--resume")) run.restore(simcell::parse_document(read_file(options.at("--resume"))));
        if (options.contains("--inputs")) {
            auto document = simcell::parse_document(read_file(options.at("--inputs")));
            simcell::require(document.is_array(), "input batch must be an array");
            std::vector<simcell::Input> batch;
            for (const auto& input : document) {
                simcell::require(input.is_object() && input.size() == 2 && input.contains("place") && input.contains("delta"), "invalid input item");
                batch.push_back({input.at("place").get<std::string>(), simcell::integer(input.at("delta"), "input delta")});
            }
            run.apply_inputs(batch);
        }
        simcell::Json frames = simcell::Json::array();
        const bool record = options.contains("--output");
        if (record) {
            simcell::require(ticks / interval + (ticks % interval != 0 ? 1 : 0) + 1 <= max_frames, "too many frames; increase --sample-every or --max-frames");
            simcell::require(max_frames <= 100000, "max-frames exceeds 100000");
            frames.push_back(run.state());
        }
        const auto start_tick = run.tick();
        double elapsed = 0;
        simcell::Tick remaining = ticks;
        while (remaining > 0) {
            auto count = record ? std::min(interval, remaining) : remaining;
            auto begin = std::chrono::steady_clock::now();
            run.advance(count);
            elapsed += std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            remaining -= count;
            if (record) frames.push_back(run.state());
        }
        run.check_invariants();
        const auto& stats = run.statistics();
        simcell::Json metrics{{"start_tick", start_tick}, {"end_tick", run.tick()}, {"core_seconds", elapsed},
            {"guard_evaluations", stats.guard_evaluations}, {"firings", stats.firings}, {"particle_steps", stats.particle_steps},
            {"final_state_hash", simcell::fingerprint(run.state())}};
        if (record) write_file(options.at("--output"), {{"format", "simcell.run.v1"}, {"manifest", run.manifest()},
            {"model", model->document}, {"frames", frames}, {"metrics", metrics}});
        if (options.contains("--checkpoint")) write_file(options.at("--checkpoint"), run.checkpoint());
        std::cout << simcell::Json{{"manifest", run.manifest()}, {"metrics", metrics}}.dump(2) << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "SimCell: " << error.what() << '\n';
        return 2;
    }
}
