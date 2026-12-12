#pragma once

#include "genome.hpp"
#include <vector>

namespace ga {

// штраф больше любой допустимой оценки
inline constexpr int invalid_fitness = static_cast<int>(Genome::size) + 1;

// поле и его оценка хранятся по значению
struct Individual {
    Genome genome;
    int fitness = invalid_fitness;
};

// копирование популяции создаёт независимых особей
using Population = std::vector<Individual>;

} // пространство имён ga
