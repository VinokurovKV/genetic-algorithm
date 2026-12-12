#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

namespace ga {

// клетки по строкам: позиция = строка * ширина + столбец
class Genome {
public:
    static constexpr std::size_t width = 50;
    static constexpr std::size_t height = 50;
    static constexpr std::size_t size = width * height;

    // создаёт пустое поле
    Genome() : cells_(size, false) {}

    // читает клетку с проверкой границ
    bool get(std::size_t position) const { return cells_.at(position); }
    // меняет клетку с проверкой границ
    void set(std::size_t position, bool alive) { cells_.at(position) = alive; }

    // считает живые клетки
    std::size_t alive_count() const {
        return static_cast<std::size_t>(std::count(cells_.begin(), cells_.end(), true));
    }

    // сравнивает все клетки
    bool operator==(const Genome &other) const { return cells_ == other.cells_; }
    // проверяет различие полей
    bool operator!=(const Genome &other) const { return !(*this == other); }

private:
    std::vector<bool> cells_;
};

} // пространство имён ga
