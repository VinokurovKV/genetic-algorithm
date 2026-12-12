#include "experiment.hpp"
#include "board_io.hpp"
#include "life.hpp"
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sys/resource.h>

namespace ga {
namespace {

// проверяет диапазоны серии и прогона
void check_indices(int series, int run) {
    if (series < 0 || series > 9 || run < 1 || run > 10)
        throw std::invalid_argument("Series must be 0..9 and run must be 1..10");
}

// возвращает пользовательское и системное процессорное время
double cpu_seconds() {
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage)) throw std::runtime_error("getrusage failed");
    return static_cast<double>(usage.ru_utime.tv_sec) + usage.ru_stime.tv_sec +
        (usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e6;
}

// проверяет заголовок csv и отсутствие записи этого прогона
void check_csv(const std::filesystem::path &path, int series, int run) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open CSV: " + path.string());
    std::string line;
    if (!std::getline(input, line) || line != csv_header) throw std::runtime_error("Unexpected CSV header");
    const auto key = std::to_string(series) + "," + std::to_string(run) + ",";
    while (std::getline(input, line))
        if (line.rfind(key, 0) == 0) throw std::runtime_error("Run is already recorded in CSV");
    if (input.bad()) throw std::runtime_error("Cannot read CSV");
}

} // анонимное пространство имён

double mutation_probability(int series) {
    check_indices(series, 1);
    return std::pow(1.5, series) / Genome::size;
}

std::uint64_t experiment_seed(std::uint64_t base_seed, int series, int run) {
    check_indices(series, run);
    // сложение без знака сохраняет уникальность и при переполнении
    return base_seed + static_cast<std::uint64_t>(series * 10 + run - 1);
}

bool run_experiment(GeneticAlgorithm &algorithm, int series, int run, std::uint64_t seed,
                    const std::filesystem::path &directory) {
    check_indices(series, run);
    std::filesystem::create_directories(directory);
    const auto prefix = "series_" + std::to_string(series) + "_run_" + std::to_string(run);
    const auto solution_path = directory / (prefix + "_sol.txt");
    const auto after_path = directory / (prefix + "_sol_after100.txt");
    if (std::filesystem::exists(solution_path) || std::filesystem::exists(after_path))
        throw std::runtime_error("Result files already exist; choose another --out directory or run number");
    const auto csv_path = directory / "runs.csv";
    const bool existing_csv = std::filesystem::exists(csv_path);
    if (existing_csv) check_csv(csv_path, series, run);
    std::ofstream csv(csv_path, std::ios::app);
    if (!csv) throw std::runtime_error("Cannot create CSV: " + csv_path.string());

    const auto probability = mutation_probability(series);
    algorithm.set_mutation_probability(probability);
    std::cout << "series=" << series << " run=" << run << " seed=" << seed
              << " Pmut=" << probability << std::endl;
    const auto start = cpu_seconds();
    const auto result = algorithm.run(seed);
    // запись файлов и вывод сообщений не входят в замер
    const auto elapsed = cpu_seconds() - start;
    if (result.best) {
        save_board(result.best->genome, solution_path);
        save_board(Life::advance(result.best->genome, 100), after_path);
    }
    if (!existing_csv) csv << csv_header << '\n';
    csv << std::setprecision(17) << series << ',' << run << ',' << probability << ',';
    // пустая оценка явно обозначает отсутствие допустимого решения
    if (result.best) csv << result.best->fitness;
    csv << ',' << elapsed << ',' << result.generations << ',' << result.invalid_ratio() << ',' << seed << '\n';
    csv.close();
    if (!csv) throw std::runtime_error("Cannot write CSV: " + csv_path.string());
    if (result.best) {
        std::cout << "best_fitness=" << result.best->fitness << " generations=" << result.generations
                  << " cpu_time=" << elapsed << " invalid_ratio=" << result.invalid_ratio() << '\n'
                  << "Solution: " << solution_path << '\n'
                  << "After 100 steps: " << after_path << std::endl;
    } else std::cout << "No admissible solution found after " << result.generations << " generations" << std::endl;
    return result.best.has_value();
}

bool run_study(GeneticAlgorithm &algorithm, std::uint64_t base_seed,
               const std::filesystem::path &directory) {
    if (std::filesystem::exists(directory) && !std::filesystem::is_empty(directory))
        throw std::runtime_error("Study requires a new or empty --out directory");
    std::size_t failed = 0;
    std::cout << "Study: 10 series x 10 runs, base_seed=" << base_seed << std::endl;
    for (int series = 0; series < 10; ++series)
        for (int run = 1; run <= 10; ++run)
            if (!run_experiment(algorithm, series, run, experiment_seed(base_seed, series, run), directory)) ++failed;
    std::cout << "Study complete: 100 runs, " << failed << " without an admissible solution\n"
              << "CSV: " << directory / "runs.csv" << std::endl;
    return failed == 0;
}

} // пространство имён ga
