#pragma once

#include "genome.hpp"
#include <random>

namespace ga {

class Mutation {
public:
    // позволяет удалять наследников через базовый класс
    virtual ~Mutation() = default;

    // изменяет поле с заданной вероятностью для каждой позиции
    virtual void mutate(Genome &genome, double probability, std::mt19937_64 &random) const = 0;
};

class SwapMutation final : public Mutation {
public:
    // меняет выбранный бит с другой случайной позицией
    void mutate(Genome &genome, double probability, std::mt19937_64 &random) const override;
};

} // пространство имён ga
