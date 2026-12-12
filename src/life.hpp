#pragma once

#include "genome.hpp"

namespace ga {

class Life {
public:
    // возвращает следующее состояние, не меняя исходное
    static Genome step(const Genome &board);
    // выполняет шаги на копии поля
    static Genome advance(Genome board, std::size_t steps);
};

} // пространство имён ga
