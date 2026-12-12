#include "fitness.hpp"
#include "life.hpp"

namespace ga {

void Fitness::evaluate_population(Population &population) const {
    for (auto &individual : population) individual.fitness = evaluate(individual.genome);
}

int LifeFitness::evaluate(const Genome &genome) const {
    const auto after100 = Life::advance(genome, 100);
    // ограничение проверяется именно между состояниями после 100 и 101 шага
    if (Life::step(after100) == after100) return invalid_fitness;
    return static_cast<int>(after100.alive_count());
}

} // пространство имён ga
