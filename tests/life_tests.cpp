#include "genome.hpp"
#include "life.hpp"

#include <array>
#include <functional>
#include <initializer_list>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// ожидает исключение при выходе за границы
template <typename Action>
void require_out_of_range(Action action) {
    try { action(); }
    catch (const std::out_of_range &) { return; }
    throw std::runtime_error("Expected std::out_of_range");
}

// создаёт поле по координатам живых клеток
ga::Genome pattern(std::initializer_list<std::pair<int, int>> cells) {
    ga::Genome board;
    for (const auto &[row, column] : cells)
        board.set(row * ga::Genome::width + column, true);
    return board;
}

// создаёт неподвижный блок 2×2
ga::Genome block(int row, int column) {
    return pattern({{row, column}, {row, column + 1},
                    {row + 1, column}, {row + 1, column + 1}});
}

// создаёт планер, движущийся вниз и вправо
ga::Genome glider(int row, int column) {
    return pattern({{row, column + 1}, {row + 1, column + 2},
                    {row + 2, column}, {row + 2, column + 1}, {row + 2, column + 2}});
}

// эталонный шаг: живые клетки увеличивают счётчики соседей
ga::Genome reference_step(const ga::Genome &board) {
    // рамка позволяет считать соседей без выхода за границы
    constexpr auto stride = ga::Genome::width + 2;
    std::array<int, stride * (ga::Genome::height + 2)> counts{};
    for (std::size_t row = 0; row < ga::Genome::height; ++row) {
        for (std::size_t column = 0; column < ga::Genome::width; ++column) {
            if (!board.get(row * ga::Genome::width + column)) continue;
            const auto centre = (row + 1) * stride + column + 1;
            ++counts[centre - stride - 1];
            ++counts[centre - stride];
            ++counts[centre - stride + 1];
            ++counts[centre - 1];
            ++counts[centre + 1];
            ++counts[centre + stride - 1];
            ++counts[centre + stride];
            ++counts[centre + stride + 1];
        }
    }
    ga::Genome next;
    for (std::size_t i = 0; i < ga::Genome::size; ++i) {
        const auto count = counts[(i / ga::Genome::width + 1) * stride + i % ga::Genome::width + 1];
        next.set(i, board.get(i) ? count == 2 || count == 3 : count == 3);
    }
    return next;
}

// проверяет хранение, копирование и границы индексов
void genome_storage() {
    ga::Genome original;
    require(original.alive_count() == 0, "New board must be empty");
    original.set(0, true);
    original.set(ga::Genome::size - 1, true);
    require(original.get(0) && original.get(2499), "First and last bit must be writable");
    auto copy = original;
    copy.set(0, false);
    require(original.get(0) && copy.alive_count() == 1, "Copies must own independent bit vectors");
    require(original != copy, "Equality must compare cell values");
    require_out_of_range([&] { original.get(ga::Genome::size); });
    require_out_of_range([&] { original.set(ga::Genome::size, true); });
}

// проверяет пустое поле и гибель одиночной клетки
void empty_and_single_cell() {
    const ga::Genome empty;
    require(ga::Life::advance(empty, 100) == empty, "Empty board must remain empty");
    for (const auto &cell : {pattern({{25, 25}}), pattern({{0, 0}}), pattern({{49, 49}})})
        require(ga::Life::step(cell) == empty, "Isolated cell must die");
}

// проверяет неподвижные блоки в центре, на краях и в углах
void stationary_blocks() {
    for (const auto &[row, column] : {std::pair{20, 20}, {0, 0}, {0, 48}, {48, 0}, {48, 48},
                                    {0, 24}, {48, 24}, {24, 0}, {24, 48}}) {
        const auto board = block(row, column);
        require(ga::Life::advance(board, 100) == board, "Block must remain stationary, including at edges");
    }
}

// проверяет осциллятор с периодом два
void blinker() {
    const auto horizontal = pattern({{25, 24}, {25, 25}, {25, 26}});
    const auto vertical = pattern({{24, 25}, {25, 25}, {26, 25}});
    require(ga::Life::step(horizontal) == vertical, "Blinker must turn vertical after one step");
    require(ga::Life::step(vertical) == horizontal, "Blinker must return after two steps");
    require(ga::Life::advance(horizontal, 100) == horizontal, "Blinker has period two");
    require(ga::Life::advance(horizontal, 0) == horizontal, "Zero steps must preserve the board");
}

// проверяет смещение планера и сохранность исходного поля
void moving_glider() {
    const auto start = glider(10, 10);
    require(ga::Life::advance(start, 4) == glider(11, 11), "Glider must shift diagonally after four steps");
    require(ga::Life::advance(start, 100) == glider(35, 35), "Glider must shift 25 cells after 100 steps");
    require(start == glider(10, 10), "Evolution must not change its input");
}

// проверяет пустые границы и столкновение планера с краем
void boundaries_do_not_wrap() {
    const auto across_left = pattern({{24, 49}, {25, 49}, {26, 49}});
    require(!ga::Life::step(across_left).get(25 * ga::Genome::width), "Right edge must not wrap to left");
    const auto across_top = pattern({{49, 24}, {49, 25}, {49, 26}});
    require(!ga::Life::step(across_top).get(25), "Bottom edge must not wrap to top");
    const auto corner = pattern({{0, 0}, {0, 1}, {1, 0}});
    require(ga::Life::step(corner) == block(0, 0), "Corner must count only existing neighbours");
    auto board = glider(47, 47);
    auto expected = board;
    for (int i = 0; i < 20; ++i) {
        board = ga::Life::step(board);
        expected = reference_step(expected);
        require(board == expected, "Glider colliding with edges must match the reference");
    }
    require(board != glider(2, 2), "Glider must not reappear across the boundary");
}

// проверяет гибель клеток от перенаселения
void overcrowding() {
    ga::Genome full;
    for (std::size_t i = 0; i < ga::Genome::size; ++i) full.set(i, true);
    require(ga::Life::step(full) == pattern({{0, 0}, {0, 49}, {49, 0}, {49, 49}}),
            "On a full board only corners have exactly three neighbours");
    require(ga::Life::advance(full, 2).alive_count() == 0, "Isolated corners must die on the next step");
}

// сравнивает 100 шагов с эталоном при разных плотностях
void random_reference_comparison() {
    std::mt19937 random(23);
    for (double density : {0.05, 0.25, 0.5, 0.75, 0.95}) {
        std::bernoulli_distribution alive(density);
        ga::Genome board;
        for (std::size_t i = 0; i < ga::Genome::size; ++i) board.set(i, alive(random));
        auto expected = board;
        for (int step = 0; step < 100; ++step) {
            board = ga::Life::step(board);
            expected = reference_step(expected);
            require(board == expected, "Random evolution differs from the reference");
        }
    }
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"genome storage and copying", genome_storage},
        {"empty board and isolated cells", empty_and_single_cell},
        {"stationary blocks at centre and edges", stationary_blocks},
        {"blinker", blinker},
        {"moving glider", moving_glider},
        {"boundaries do not wrap", boundaries_do_not_wrap},
        {"overcrowding", overcrowding},
        {"random reference comparison", random_reference_comparison},
    };
    int failures = 0;
    for (const auto &[name, run] : tests) {
        try {
            run();
            std::cout << "PASS: " << name << '\n';
        } catch (const std::exception &error) {
            ++failures;
            std::cerr << "FAIL: " << name << ": " << error.what() << '\n';
        }
    }
    return failures ? 1 : 0;
}
