#include "mutation.hpp"
#include <cmath>
#include <stdexcept>

namespace ga {

void SwapMutation::mutate(Genome &genome, double probability, std::mt19937_64 &random) const {
    if (!std::isfinite(probability) || probability < 0 || probability > 1)
        throw std::invalid_argument("Mutation probability must be in [0, 1]");
    std::bernoulli_distribution trigger(probability);
    std::uniform_int_distribution<std::size_t> partner(0, Genome::size - 2);
    for (std::size_t i = 0; i < Genome::size; ++i) {
        // отдельной проверки вероятности на уровне особи нет
        if (!trigger(random)) continue;
        auto j = partner(random);
        // пропуск текущей позиции сохраняет равномерность выбора
        if (j >= i) ++j;
        const bool old = genome.get(i);
        genome.set(i, genome.get(j));
        genome.set(j, old);
    }
}

} // пространство имён ga
