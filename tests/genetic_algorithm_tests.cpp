#include "genetic_algorithm.hpp"

#include <algorithm>
#include <functional>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// ожидает исключение заданного типа
template <typename Error, typename Action>
void require_exception(Action action) {
    try { action(); }
    catch (const Error &) { return; }
    throw std::runtime_error("Expected exception was not thrown");
}

// наблюдения за операциями тестового прогона
struct Probe {
    std::size_t selections = 0, crossovers = 0, mutations = 0, evaluations = 0;
    std::size_t initial_alive = 0;
    double mutation_probability = -1;
    bool reinserted = false;
};

class ProbeSelection final : public ga::Selection {
public:
    // сохраняет наблюдатель и режим очистки потомков
    ProbeSelection(Probe &probe, bool clear) : probe_(probe), clear_(clear) {}

    // копирует популяцию или заменяет её пустыми полями
    ga::Population select(const ga::Population &population, std::mt19937_64 &) const override {
        if (clear_ && probe_.selections > 0)
            for (const auto &individual : population)
                if (individual.genome.alive_count()) probe_.reinserted = true;
        ++probe_.selections;
        return clear_ ? ga::Population(population.size()) : population;
    }

private:
    Probe &probe_;
    bool clear_;
};

class ProbeCrossover final : public ga::Crossover {
public:
    // сохраняет наблюдатель вызовов
    explicit ProbeCrossover(Probe &probe) : probe_(probe) {}

    // считает скрещивания и возвращает копии родителей
    std::pair<ga::Genome, ga::Genome> cross(const ga::Genome &first, const ga::Genome &second,
                                          std::mt19937_64 &) const override {
        ++probe_.crossovers;
        return {first, second};
    }

private:
    Probe &probe_;
};

class ProbeMutation final : public ga::Mutation {
public:
    // сохраняет наблюдатель вызовов
    explicit ProbeMutation(Probe &probe) : probe_(probe) {}

    // фиксирует вызов и переданную вероятность без изменения поля
    void mutate(ga::Genome &, double probability, std::mt19937_64 &) const override {
        ++probe_.mutations;
        probe_.mutation_probability = probability;
    }

private:
    Probe &probe_;
};

class SequenceFitness final : public ga::Fitness {
public:
    // задаёт оценки поколений, последняя повторяется до остановки
    SequenceFitness(Probe &probe, std::vector<int> scores, std::size_t population_size)
        : probe_(probe), scores_(std::move(scores)), population_size_(population_size) {}

    // возвращает оценку текущего поколения и считает начальные клетки
    int evaluate(const ga::Genome &genome) const override {
        const auto generation = probe_.evaluations / population_size_;
        if (generation == 0) probe_.initial_alive += genome.alive_count();
        ++probe_.evaluations;
        return scores_[std::min(generation, scores_.size() - 1)];
    }

private:
    Probe &probe_;
    std::vector<int> scores_;
    std::size_t population_size_;
};

// собирает алгоритм с управляемыми оценками и наблюдаемыми операциями
ga::GeneticAlgorithm probe_algorithm(Probe &probe, std::vector<int> scores,
                                     std::size_t size = 100, bool clear = false) {
    ga::GeneticAlgorithm algorithm;
    algorithm.set_selection(std::make_unique<ProbeSelection>(probe, clear));
    algorithm.set_crossover(std::make_unique<ProbeCrossover>(probe));
    algorithm.set_mutation(std::make_unique<ProbeMutation>(probe));
    algorithm.set_fitness(std::make_unique<SequenceFitness>(probe, std::move(scores), size));
    if (size != 100) algorithm.set_population_size(size);
    return algorithm;
}

// проверяет ошибки настройки до запуска
void configuration_errors() {
    ga::GeneticAlgorithm algorithm;
    require_exception<std::logic_error>([&] { algorithm.run(23); });
    require_exception<std::invalid_argument>([&] { algorithm.set_selection(nullptr); });
    require_exception<std::invalid_argument>([&] { algorithm.set_crossover(nullptr); });
    require_exception<std::invalid_argument>([&] { algorithm.set_mutation(nullptr); });
    require_exception<std::invalid_argument>([&] { algorithm.set_fitness(nullptr); });
    for (double p : {-0.1, 1.1, std::numeric_limits<double>::quiet_NaN(),
                      std::numeric_limits<double>::infinity()}) {
        require_exception<std::invalid_argument>([&] { algorithm.set_mutation_probability(p); });
        require_exception<std::invalid_argument>([&] { algorithm.set_crossover_probability(p); });
    }
    for (std::size_t size : {0, 1, 3})
        require_exception<std::invalid_argument>([&] { algorithm.set_population_size(size); });
    require_exception<std::invalid_argument>([&] { algorithm.set_stagnation_limit(0); });
    algorithm.set_selection(std::make_unique<ga::RouletteSelection>());
    algorithm.set_crossover(std::make_unique<ga::UniformCrossover>());
    algorithm.set_mutation(std::make_unique<ga::SwapMutation>());
    require_exception<std::logic_error>([&] { algorithm.run(23); });
}

// проверяет параметры задания и вызов мутации для каждой особи
void default_parameters() {
    Probe probe;
    auto algorithm = probe_algorithm(probe, {10});
    const auto result = algorithm.run(23);
    require(result.best && result.best->fitness == 10, "Initial valid solution must be remembered");
    require(result.generations == 50 && result.evaluations == 5100, "Defaults must use 100 individuals and 50 generations");
    require(probe.selections == 50 && probe.mutations == 5000, "Every generation must select and mutate every individual");
    require(probe.crossovers > 1800 && probe.crossovers < 2200, "Crossover probability must be about 0.8 per pair");
    require(probe.mutation_probability == 1.0 / ga::Genome::size, "Initial mutation probability must be 0.0004");
    const double density = static_cast<double>(probe.initial_alive) / (100 * ga::Genome::size);
    require(density > 0.74 && density < 0.76, "Initial cell density must be about 0.75");
    require(result.invalid_evaluations == 0 && result.invalid_ratio() == 0, "Valid scores must not count as penalties");
}

// проверяет сброс счётчика только при улучшении глобального результата
void stopping_rule() {
    Probe probe;
    auto algorithm = probe_algorithm(probe, {10, 11, 10, 9, 10, 9, 11}, 2);
    const auto result = algorithm.run(23);
    require(result.generations == 53, "Must stop 50 generations after improvement at generation 3");
    require(result.best && result.best->fitness == 9, "Equal and worse scores must not replace the best");
    require(result.evaluations == 108, "Initial evaluation must not count as a generation");
}

// проверяет сохранение лучшего решения без его возврата в популяцию
void best_without_elitism() {
    Probe probe;
    auto algorithm = probe_algorithm(probe, {5, 10}, 2, true);
    algorithm.set_crossover_probability(0);
    const auto result = algorithm.run(23);
    require(result.best && result.best->fitness == 5 && result.best->genome.alive_count() > 0,
            "Best genome must survive replacement of the entire population");
    require(!probe.reinserted, "Best genome must not be forced into later populations");
    require(probe.crossovers == 0 && probe.mutations == 100, "Mutation must still run when crossover is disabled");
}

// проверяет отсутствие результата при штрафах и появление первого допустимого
void invalid_solutions() {
    Probe invalid_probe;
    auto invalid_algorithm = probe_algorithm(invalid_probe, {ga::invalid_fitness}, 2);
    const auto invalid = invalid_algorithm.run(23);
    require(!invalid.best && invalid.generations == 50, "All-invalid run must stop without a best solution");
    require(invalid.invalid_evaluations == 102 && invalid.invalid_ratio() == 1, "All penalties must count in the statistics");
    Probe probe;
    auto algorithm = probe_algorithm(probe, {ga::invalid_fitness, ga::invalid_fitness, 7, ga::invalid_fitness}, 2);
    const auto result = algorithm.run(23);
    require(result.best && result.best->fitness == 7 && result.generations == 52,
            "First admissible solution must reset the stagnation counter");
    require(result.invalid_evaluations == result.evaluations - 2, "Only penalized evaluations must count as invalid");
}

// проверяет повторный прогон с настоящими операциями и движком жизни
void real_run_reproducibility() {
    ga::GeneticAlgorithm algorithm;
    algorithm.set_selection(std::make_unique<ga::RouletteSelection>());
    algorithm.set_crossover(std::make_unique<ga::UniformCrossover>());
    algorithm.set_mutation(std::make_unique<ga::SwapMutation>());
    algorithm.set_fitness(std::make_unique<ga::LifeFitness>());
    algorithm.set_population_size(6);
    algorithm.set_stagnation_limit(3);
    const auto first = algorithm.run(23);
    const auto second = algorithm.run(23);
    require(first.generations == second.generations && first.evaluations == second.evaluations &&
            first.invalid_evaluations == second.invalid_evaluations && first.best.has_value() == second.best.has_value(),
            "Repeated seed must reset population, counters and random generator");
    require(first.generations >= 3 && first.evaluations == 6 * (first.generations + 1), "Run statistics must match population size");
    if (first.best) {
        require(first.best->fitness == second.best->fitness && first.best->genome == second.best->genome,
                "Repeated seed must reproduce the best genome");
        require(ga::LifeFitness{}.evaluate(first.best->genome) == first.best->fitness && first.best->fitness < ga::invalid_fitness,
                "Returned solution must have a correct admissible score");
    }
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"configuration errors", configuration_errors},
        {"default parameters", default_parameters},
        {"stopping rule", stopping_rule},
        {"best without elitism", best_without_elitism},
        {"invalid solutions", invalid_solutions},
        {"real run reproducibility", real_run_reproducibility},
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
