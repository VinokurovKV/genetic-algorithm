#pragma once

#include "crossover.hpp"
#include "fitness.hpp"
#include "mutation.hpp"
#include "selection.hpp"
#include <cstdint>
#include <memory>
#include <optional>

namespace ga {

// отсутствие лучшей особи означает, что допустимых решений не было
struct RunResult {
    std::optional<Individual> best;
    std::size_t generations = 0;
    std::size_t evaluations = 0;
    std::size_t invalid_evaluations = 0;

    // доля штрафных особей среди всех оцениваний, включая начальное
    double invalid_ratio() const {
        return evaluations ? static_cast<double>(invalid_evaluations) / evaluations : 0;
    }
};

class GeneticAlgorithm {
public:
    // передаёт владение селекцией
    void set_selection(std::unique_ptr<Selection> operation);
    // передаёт владение скрещиванием
    void set_crossover(std::unique_ptr<Crossover> operation);
    // передаёт владение мутацией
    void set_mutation(std::unique_ptr<Mutation> operation);
    // передаёт владение функцией оценки
    void set_fitness(std::unique_ptr<Fitness> operation);
    // задаёт вероятность мутации каждой позиции
    void set_mutation_probability(double probability);
    // задаёт вероятность скрещивания пары
    void set_crossover_probability(double probability);
    // задаёт чётный размер популяции
    void set_population_size(std::size_t size);
    // задаёт число поколений подряд без улучшения
    void set_stagnation_limit(std::size_t generations);
    // начинает новый прогон с заданным seed
    RunResult run(std::uint64_t seed);

private:
    Population population_;
    std::unique_ptr<Selection> selection_;
    std::unique_ptr<Crossover> crossover_;
    std::unique_ptr<Mutation> mutation_;
    std::unique_ptr<Fitness> fitness_;
    double mutation_probability_ = 1.0 / Genome::size;
    double crossover_probability_ = 0.8;
    std::size_t population_size_ = 100;
    std::size_t stagnation_limit_ = 50;

    // оценивает популяцию и сообщает об улучшении лучшего решения
    bool evaluate(RunResult &result);
};

} // пространство имён ga
