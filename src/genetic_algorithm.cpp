#include "genetic_algorithm.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace ga {
namespace {

// отклоняет неверные вероятности, включая nan и бесконечность
void check_probability(double probability) {
    if (!std::isfinite(probability) || probability < 0 || probability > 1)
        throw std::invalid_argument("Probability must be in [0, 1]");
}

} // анонимное пространство имён

void GeneticAlgorithm::set_selection(std::unique_ptr<Selection> operation) {
    if (!operation) throw std::invalid_argument("Null selection");
    selection_ = std::move(operation);
}

void GeneticAlgorithm::set_crossover(std::unique_ptr<Crossover> operation) {
    if (!operation) throw std::invalid_argument("Null crossover");
    crossover_ = std::move(operation);
}

void GeneticAlgorithm::set_mutation(std::unique_ptr<Mutation> operation) {
    if (!operation) throw std::invalid_argument("Null mutation");
    mutation_ = std::move(operation);
}

void GeneticAlgorithm::set_fitness(std::unique_ptr<Fitness> operation) {
    if (!operation) throw std::invalid_argument("Null fitness");
    fitness_ = std::move(operation);
}

void GeneticAlgorithm::set_mutation_probability(double probability) {
    check_probability(probability);
    mutation_probability_ = probability;
}

void GeneticAlgorithm::set_crossover_probability(double probability) {
    check_probability(probability);
    crossover_probability_ = probability;
}

void GeneticAlgorithm::set_population_size(std::size_t size) {
    if (size < 2 || size % 2) throw std::invalid_argument("Population size must be even and at least 2");
    population_size_ = size;
}

void GeneticAlgorithm::set_stagnation_limit(std::size_t generations) {
    if (!generations) throw std::invalid_argument("Stagnation limit must be positive");
    stagnation_limit_ = generations;
}

bool GeneticAlgorithm::evaluate(RunResult &result) {
    fitness_->evaluate_population(population_);
    bool improved = false;
    for (const auto &individual : population_) {
        if (individual.fitness < 0 || individual.fitness > invalid_fitness)
            throw std::logic_error("Fitness must be in [0, 2501]");
        ++result.evaluations;
        if (individual.fitness == invalid_fitness) {
            ++result.invalid_evaluations;
            continue;
        }
        // лучшее решение хранится отдельно и не вставляется в популяцию
        if (!result.best || individual.fitness < result.best->fitness) {
            result.best = individual;
            improved = true;
        }
    }
    return improved;
}

RunResult GeneticAlgorithm::run(std::uint64_t seed) {
    if (!selection_ || !crossover_ || !mutation_ || !fitness_)
        throw std::logic_error("Set all four operations before running GA");
    std::mt19937_64 random(seed);
    std::bernoulli_distribution alive(0.75), cross(crossover_probability_);
    population_.assign(population_size_, Individual{});
    for (auto &individual : population_)
        for (std::size_t i = 0; i < Genome::size; ++i) individual.genome.set(i, alive(random));

    RunResult result;
    evaluate(result);
    std::size_t stagnant = 0;
    while (stagnant < stagnation_limit_) {
        auto next = selection_->select(population_, random);
        if (next.size() != population_size_) throw std::logic_error("Selection changed population size");
        for (std::size_t i = 0; i < next.size(); i += 2) {
            if (!cross(random)) continue;
            auto children = crossover_->cross(next[i].genome, next[i + 1].genome, random);
            next[i].genome = std::move(children.first);
            next[i + 1].genome = std::move(children.second);
        }
        // мутация вызывается для каждой особи без дополнительной проверки вероятности
        for (auto &individual : next) mutation_->mutate(individual.genome, mutation_probability_, random);
        population_ = std::move(next);
        ++result.generations;
        if (evaluate(result)) stagnant = 0;
        else ++stagnant;
    }
    return result;
}

} // пространство имён ga
