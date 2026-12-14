#include "experiment.hpp"
#include "genetic_algorithm.hpp"
#include "plotter.hpp"
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {

// печатает параметры запуска, исследования и графиков
void help() {
    std::cout << "Usage: life_ga --series 0..9 --run 1..10 [--seed N] [--out results]\n"
              << "       life_ga study [--seed BASE] [--out results]\n"
              << "       life_ga plot [--csv results/runs.csv] [--out results]\n"
              << "Variant 23: roulette S3, uniform crossover C4, swap mutation M2\n";
}

// читает неотрицательное целое без лишних символов
std::uint64_t unsigned_number(const std::string &text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::invalid_argument("Expected unsigned integer: " + text);
    return std::stoull(text);
}

// создаёт операции варианта и передаёт их алгоритму
ga::GeneticAlgorithm make_algorithm() {
    ga::GeneticAlgorithm algorithm;
    algorithm.set_selection(std::make_unique<ga::RouletteSelection>());
    algorithm.set_crossover(std::make_unique<ga::UniformCrossover>());
    algorithm.set_mutation(std::make_unique<ga::SwapMutation>());
    algorithm.set_fitness(std::make_unique<ga::LifeFitness>());
    return algorithm;
}

} // анонимное пространство имён

// запускает прогон, исследование или построение графиков
int main(int argc, char **argv) {
    try {
        if (argc == 1 || (argc == 2 && std::string(argv[1]) == "--help")) {
            help();
            return 0;
        }
        const bool study = std::string(argv[1]) == "study";
        const bool plot = std::string(argv[1]) == "plot";
        std::map<std::string, std::string> options;
        for (int i = study || plot ? 2 : 1; i < argc; i += 2) {
            const std::string key = argv[i];
            const bool allowed = key == "--out" || (plot ? key == "--csv" :
                key == "--seed" || (!study && (key == "--series" || key == "--run")));
            if (!allowed)
                throw std::invalid_argument("Unknown option: " + key);
            if (i + 1 >= argc || !options.emplace(key, argv[i + 1]).second)
                throw std::invalid_argument("Missing value or duplicate option: " + key);
        }
        const std::filesystem::path directory = options.count("--out") ? options.at("--out") : "results";
        if (plot) {
            const auto csv = options.count("--csv") ? std::filesystem::path(options.at("--csv")) : directory / "runs.csv";
            ga::plot_results(csv, directory);
            std::cout << "Plots and summary: " << directory << '\n';
            return 0;
        }
        const auto seed = options.count("--seed") ? unsigned_number(options.at("--seed")) :
            (static_cast<std::uint64_t>(std::random_device{}()) << 32) ^ std::random_device{}();
        auto algorithm = make_algorithm();
        if (study) return ga::run_study(algorithm, seed, directory) ? 0 : 2;
        if (!options.count("--series") || !options.count("--run"))
            throw std::invalid_argument("Both --series and --run are required");
        const auto series = unsigned_number(options.at("--series"));
        const auto run = unsigned_number(options.at("--run"));
        if (series > 9 || run < 1 || run > 10)
            throw std::invalid_argument("Series must be 0..9 and run must be 1..10");
        return ga::run_experiment(algorithm, static_cast<int>(series), static_cast<int>(run), seed, directory) ? 0 : 2;
    } catch (const std::exception &error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
