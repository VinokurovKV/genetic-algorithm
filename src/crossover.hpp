#pragma once

#include "genome.hpp"
#include <random>
#include <utility>

namespace ga {

class Crossover {
public:
    // позволяет удалять наследников через базовый класс
    virtual ~Crossover() = default;

    // создаёт двух потомков, не меняя родителей
    virtual std::pair<Genome, Genome> cross(const Genome &first, const Genome &second,
                                          std::mt19937_64 &random) const = 0;
};

class UniformCrossover final : public Crossover {
public:
    // распределяет родительские биты по случайной маске
    std::pair<Genome, Genome> cross(const Genome &first, const Genome &second,
                                  std::mt19937_64 &random) const override;
};

} // пространство имён ga
