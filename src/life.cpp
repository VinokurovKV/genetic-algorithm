#include "life.hpp"

namespace ga {

Genome Life::step(const Genome &board) {
    // отдельное поле обеспечивает одновременное обновление
    Genome next;
    for (int row = 0; row < static_cast<int>(Genome::height); ++row) {
        for (int column = 0; column < static_cast<int>(Genome::width); ++column) {
            int neighbours = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    // сама клетка не считается соседом
                    if (dy == 0 && dx == 0) continue;
                    const int y = row + dy;
                    const int x = column + dx;
                    // клетки за границами всегда пустые
                    if (y >= 0 && y < static_cast<int>(Genome::height) &&
                        x >= 0 && x < static_cast<int>(Genome::width)) {
                        neighbours += board.get(y * Genome::width + x);
                    }
                }
            }
            const auto position = row * Genome::width + column;
            // рождение при трёх соседях, выживание при двух или трёх
            next.set(position, neighbours == 3 || (neighbours == 2 && board.get(position)));
        }
    }
    return next;
}

Genome Life::advance(Genome board, std::size_t steps) {
    for (std::size_t i = 0; i < steps; ++i) board = step(board);
    return board;
}

} // пространство имён ga
