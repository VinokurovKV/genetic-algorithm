#pragma once

#include "population.hpp"

namespace ga {

class Fitness {
public:
    // позволяет удалять наследников через базовый класс
    virtual ~Fitness() = default;

    // возвращает оценку особи, меньше — лучше
    virtual int evaluate(const Genome &genome) const = 0;

    // обновляет оценки всех особей
    void evaluate_population(Population &population) const;
};

class LifeFitness final : public Fitness {
public:
    // считает живые клетки через 100 шагов или назначает штраф
    int evaluate(const Genome &genome) const override;
};

} // пространство имён ga
