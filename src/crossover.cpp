#include "crossover.hpp"

namespace ga {

std::pair<Genome, Genome> UniformCrossover::cross(const Genome &first, const Genome &second,
                                               std::mt19937_64 &random) const {
    Genome child1, child2;
    std::bernoulli_distribution mask(0.5);
    for (std::size_t i = 0; i < Genome::size; ++i) {
        const bool from_first = mask(random);
        // второй потомок получает противоположный бит маски
        child1.set(i, from_first ? first.get(i) : second.get(i));
        child2.set(i, from_first ? second.get(i) : first.get(i));
    }
    return {std::move(child1), std::move(child2)};
}

} // пространство имён ga
