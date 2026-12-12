#include "board_io.hpp"
#include "experiment.hpp"
#include "life.hpp"

#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// ожидает отказ при неверных параметрах или существующих результатах
template <typename Error, typename Action>
void require_error(Action action) {
    try { action(); }
    catch (const Error &) { return; }
    throw std::runtime_error("Expected error was not thrown");
}

class TempDirectory {
public:
    std::filesystem::path path;

    // создаёт отдельную папку проверки
    TempDirectory() {
        do {
            path = std::filesystem::temp_directory_path() /
                ("life_experiment_test_" + std::to_string(std::random_device{}()));
        } while (!std::filesystem::create_directory(path));
    }

    // удаляет только файлы текущей проверки
    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

class QuietOutput {
public:
    // скрывает сообщения отдельных прогонов во время проверки
    QuietOutput() : previous_(std::cout.rdbuf(buffer_.rdbuf())) {}
    // восстанавливает вывод, в том числе при исключении
    ~QuietOutput() { std::cout.rdbuf(previous_); }

private:
    std::ostringstream buffer_;
    std::streambuf *previous_;
};

class BlinkerSelection final : public ga::Selection {
public:
    // гарантирует допустимых потомков для проверки автоматизации
    ga::Population select(const ga::Population &population, std::mt19937_64 &) const override {
        ga::Genome board;
        for (std::size_t column = 24; column <= 26; ++column) board.set(25 * ga::Genome::width + column, true);
        return ga::Population(population.size(), {board, ga::invalid_fitness});
    }
};

class NoMutation final : public ga::Mutation {
public:
    // сохраняет проверочную конфигурацию
    void mutate(ga::Genome &, double, std::mt19937_64 &) const override {}
};

class InvalidFitness final : public ga::Fitness {
public:
    // имитирует прогон без допустимых решений
    int evaluate(const ga::Genome &) const override { return ga::invalid_fitness; }
};

// собирает короткий прогон с настоящей оценкой и управляемыми потомками
ga::GeneticAlgorithm make_algorithm() {
    ga::GeneticAlgorithm algorithm;
    algorithm.set_selection(std::make_unique<BlinkerSelection>());
    algorithm.set_crossover(std::make_unique<ga::UniformCrossover>());
    algorithm.set_mutation(std::make_unique<NoMutation>());
    algorithm.set_fitness(std::make_unique<ga::LifeFitness>());
    algorithm.set_population_size(2);
    algorithm.set_stagnation_limit(1);
    return algorithm;
}

// читает строки csv и проверяет заголовок
std::vector<std::string> csv_rows(const std::filesystem::path &directory) {
    std::ifstream input(directory / "runs.csv");
    std::string line;
    require(static_cast<bool>(std::getline(input, line)) && line == ga::csv_header, "CSV header must match ADR");
    std::vector<std::string> rows;
    while (std::getline(input, line)) rows.push_back(line);
    require(!input.bad(), "CSV must be readable");
    return rows;
}

// разбивает строку csv, сохраняя пустую оценку
std::vector<std::string> fields(const std::string &row) {
    std::istringstream input(row);
    std::vector<std::string> result;
    std::string field;
    while (std::getline(input, field, ',')) result.push_back(field);
    require(result.size() == 8, "CSV must have eight columns");
    return result;
}

// проверяет формулу мутации и уникальность seed, включая переполнение
void study_parameters() {
    require(std::abs(ga::mutation_probability(0) - 0.0004) < 1e-15, "Initial probability must be 0.0004");
    require(std::abs(ga::mutation_probability(3) - 0.00135) < 1e-15, "Series 3 probability must be 0.00135");
    for (auto base : {std::uint64_t{23}, std::numeric_limits<std::uint64_t>::max()}) {
        std::set<std::uint64_t> seeds;
        for (int series = 0; series < 10; ++series)
            for (int run = 1; run <= 10; ++run) seeds.insert(ga::experiment_seed(base, series, run));
        require(seeds.size() == 100, "All study seeds must be distinct");
    }
    require_error<std::invalid_argument>([] { ga::mutation_probability(-1); });
    require_error<std::invalid_argument>([] { ga::mutation_probability(10); });
    require_error<std::invalid_argument>([] { ga::experiment_seed(23, 0, 0); });
    require_error<std::invalid_argument>([] { ga::experiment_seed(23, 0, 11); });
}

// проверяет csv, поля и защиту от повторной записи
void single_experiment() {
    TempDirectory directory;
    QuietOutput quiet;
    auto algorithm = make_algorithm();
    require(ga::run_experiment(algorithm, 0, 1, 23, directory.path), "Run must find an admissible solution");
    const auto row = fields(csv_rows(directory.path).at(0));
    const auto initial = ga::load_board(directory.path / "series_0_run_1_sol.txt");
    const auto after = ga::load_board(directory.path / "series_0_run_1_sol_after100.txt");
    require(after == ga::Life::advance(initial, 100) && ga::Life::step(after) != after, "Saved boards must be admissible and consistent");
    require(std::stoi(row[3]) == static_cast<int>(after.alive_count()) && row[7] == "23", "CSV must match board and seed");
    require(std::stod(row[4]) >= 0, "CPU time must be nonnegative");
    require_error<std::runtime_error>([&] { ga::run_experiment(algorithm, 0, 1, 23, directory.path); });
    require(ga::run_experiment(algorithm, 0, 2, 24, directory.path), "Next run must append a row");
    require(csv_rows(directory.path).size() == 2, "CSV must have one row per run");
    // запись csv запрещает повтор прогона даже при удалённых матрицах
    std::filesystem::remove(directory.path / "series_0_run_1_sol.txt");
    std::filesystem::remove(directory.path / "series_0_run_1_sol_after100.txt");
    require_error<std::runtime_error>([&] { ga::run_experiment(algorithm, 0, 1, 23, directory.path); });
}

// проверяет запись неудачного прогона без фиктивной оценки и полей
void unsuccessful_experiment() {
    TempDirectory directory;
    QuietOutput quiet;
    auto algorithm = make_algorithm();
    algorithm.set_fitness(std::make_unique<InvalidFitness>());
    require(!ga::run_experiment(algorithm, 0, 1, 23, directory.path), "All-invalid run must report failure");
    const auto row = fields(csv_rows(directory.path).at(0));
    require(row[3].empty() && std::stod(row[6]) == 1, "Invalid run must have an empty score and invalid ratio 1");
    require(!std::filesystem::exists(directory.path / "series_0_run_1_sol.txt") &&
            !std::filesystem::exists(directory.path / "series_0_run_1_sol_after100.txt"), "Invalid solutions must not be saved");
}

// проверяет все 100 запусков на коротких прогонах
void complete_study() {
    TempDirectory directory;
    QuietOutput quiet;
    auto algorithm = make_algorithm();
    require(ga::run_study(algorithm, 23, directory.path), "Study must complete all admissible runs");
    const auto rows = csv_rows(directory.path);
    require(rows.size() == 100, "Study must record exactly 100 runs");
    std::set<std::uint64_t> seeds;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        const auto row = fields(rows[i]);
        const int series = static_cast<int>(i / 10), run = static_cast<int>(i % 10 + 1);
        require(std::stoi(row[0]) == series && std::stoi(row[1]) == run, "Series/run order must cover the entire study");
        require(std::abs(std::stod(row[2]) - ga::mutation_probability(series)) < 1e-15, "Mutation probability must follow series");
        require(std::stod(row[4]) >= 0 && std::stoull(row[7]) == 23 + i, "Time and seed must be recorded correctly");
        seeds.insert(std::stoull(row[7]));
        const auto prefix = "series_" + std::to_string(series) + "_run_" + std::to_string(run);
        require(std::filesystem::exists(directory.path / (prefix + "_sol.txt")) &&
                std::filesystem::exists(directory.path / (prefix + "_sol_after100.txt")), "Every admissible run must save both boards");
    }
    require(seeds.size() == 100, "Study must use distinct seeds");
    require_error<std::runtime_error>([&] { ga::run_study(algorithm, 23, directory.path); });
    require(csv_rows(directory.path) == rows, "Rejected study must preserve existing results");
}

// проверяет продолжение исследования после неудачных прогонов
void unsuccessful_study() {
    TempDirectory directory;
    QuietOutput quiet;
    auto algorithm = make_algorithm();
    algorithm.set_fitness(std::make_unique<InvalidFitness>());
    require(!ga::run_study(algorithm, 23, directory.path), "Study must report unsuccessful runs");
    const auto rows = csv_rows(directory.path);
    require(rows.size() == 100, "Invalid runs must not interrupt the study");
    for (const auto &row : rows) require(fields(row)[3].empty(), "Invalid scores must remain empty");
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"study parameters", study_parameters},
        {"single experiment CSV", single_experiment},
        {"unsuccessful experiment", unsuccessful_experiment},
        {"complete study", complete_study},
        {"unsuccessful study", unsuccessful_study},
    };
    int failures = 0;
    for (const auto &[name, run] : tests) {
        try {
            run();
            std::cout << "PASS: " << name << '\n';
        } catch (const std::exception &error) {
            ++failures;
            std::cerr << "FAIL: " << name << ": " << error.what() << '\n';
        }
    }
    return failures ? 1 : 0;
}
