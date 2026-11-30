// Independent oracle: compile the unchanged existing C++ model, not the C# port.
#define main simcell_original_benchmark_main
#include "../../benchmarks/coupled_microbench.cpp"
#undef main
#include <string>

int main(int argc, char** argv) {
    if (argc != 4) return 2;
    const auto entities = static_cast<std::uint32_t>(std::stoul(argv[1]));
    const auto places = static_cast<std::uint32_t>(std::stoul(argv[2]));
    const auto steps = static_cast<std::uint32_t>(std::stoul(argv[3]));
    if (places == 0) return 2;
    const auto state = full_scan(entities, places, steps).state;
    std::cout << "{\"position\":[";
    for (std::size_t i = 0; i < state.position.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << state.position[i];
    }
    std::cout << "],\"modules\":[";
    for (std::size_t i = 0; i < state.modules.size(); ++i) {
        if (i) std::cout << ',';
        std::cout << "{\"kind\":" << state.modules[i].kind
                  << ",\"age\":" << state.modules[i].age << '}';
    }
    std::cout << "]}\n";
}
