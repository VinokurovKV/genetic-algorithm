#pragma once

#include "population.hpp"
#include <random>

namespace ga {

class Selection {
public:
    // позволяет удалять наследников через базовый класс
    virtual ~Selection() = default;

    // выбирает копии особей, сохраняя размер популяции
    virtual Population select(const Population &population, std::mt19937_64 &random) const = 0;
};

class RouletteSelection final : public Selection {
public:
    // выбирает особей с весами 1 / (1 + оценка)
    Population select(const Population &population, std::mt19937_64 &random) const override;
};

} // пространство имён ga
