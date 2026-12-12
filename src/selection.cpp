#include "selection.hpp"
#include <stdexcept>

namespace ga {

Population RouletteSelection::select(const Population &population, std::mt19937_64 &random) const {
    if (population.empty()) throw std::invalid_argument("Cannot select from an empty population");
    std::vector<double> weights;
    weights.reserve(population.size());
    for (const auto &individual : population) {
        if (individual.fitness < 0 || individual.fitness > invalid_fitness)
            throw std::invalid_argument("Fitness must be in [0, 2501]");
        // меньшая оценка даёт больший шанс, штраф сохраняет ненулевой вес
        weights.push_back(1.0 / (1.0 + individual.fitness));
    }
    std::discrete_distribution<std::size_t> roulette(weights.begin(), weights.end());
    Population selected;
    selected.reserve(population.size());
    for (std::size_t i = 0; i < population.size(); ++i)
        selected.push_back(population[roulette(random)]);
    return selected;
}

} // пространство имён ga
