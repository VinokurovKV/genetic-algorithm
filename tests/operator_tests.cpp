#include "crossover.hpp"
#include "mutation.hpp"
#include "selection.hpp"

#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// ожидает исключение при неверных параметрах
template <typename Action>
void require_invalid_argument(Action action) {
    try { action(); }
    catch (const std::invalid_argument &) { return; }
    throw std::runtime_error("Expected std::invalid_argument");
}

// создаёт поле с чередующимися битами
ga::Genome alternating() {
    ga::Genome board;
    for (std::size_t i = 0; i < ga::Genome::size; i += 2) board.set(i, true);
    return board;
}

// проверяет предпочтение лучших особей и копирование при отборе
void roulette_weights() {
    const std::unique_ptr<ga::Selection> selection = std::make_unique<ga::RouletteSelection>();
    const ga::Population population{{alternating(), 3}, {ga::Genome{}, 15}, {ga::Genome{}, ga::invalid_fitness}};
    std::mt19937_64 random(23);
    int best = 0, worst = 0, invalid = 0;
    for (int run = 0; run < 4000; ++run) {
        auto selected = selection->select(population, random);
        require(selected.size() == population.size(), "Selection must preserve population size");
        for (auto &individual : selected) {
            if (individual.fitness == 3) {
                ++best;
                require(individual.genome == population[0].genome, "Selection must copy the matching genome");
                individual.genome.set(0, false);
            } else if (individual.fitness == 15) ++worst;
            else if (individual.fitness == ga::invalid_fitness) ++invalid;
            else require(false, "Selection must only return source individuals");
        }
    }
    // веса 1/4 и 1/16 дают около 80% выборов лучшей особи
    require(best > 9000 && best < 10200 && worst > 1800, "Roulette must favor smaller fitness");
    require(invalid > 0 && invalid < 100, "Penalty must have a small nonzero chance");
    require(population[0].genome.get(0), "Selected copies must not change source genomes");
}

// проверяет рулетку при равных и штрафных оценках
void roulette_edge_cases() {
    const ga::RouletteSelection selection;
    std::mt19937_64 random(23);
    for (int score : {0, ga::invalid_fitness}) {
        const ga::Population population{{alternating(), score}, {ga::Genome{}, score}};
        const auto selected = selection.select(population, random);
        require(selected.size() == 2 && selected[0].fitness == score && selected[1].fitness == score,
                "Equal scores must be supported, including all penalties");
    }
    require_invalid_argument([&] { selection.select({}, random); });
    require_invalid_argument([&] { selection.select({{ga::Genome{}, -1}}, random); });
    require_invalid_argument([&] { selection.select({{ga::Genome{}, ga::invalid_fitness + 1}}, random); });
}

// проверяет наследование битов и взаимодополняющую маску
void crossover_inheritance() {
    const std::unique_ptr<ga::Crossover> crossover = std::make_unique<ga::UniformCrossover>();
    const auto first = alternating();
    ga::Genome second;
    for (std::size_t i = 0; i < ga::Genome::size; ++i) second.set(i, i % 3 == 0);
    const auto saved_second = second;
    std::mt19937_64 random(23);
    auto children = crossover->cross(first, second, random);
    int from_first = 0, from_second = 0;
    for (std::size_t i = 0; i < ga::Genome::size; ++i) {
        const bool a = first.get(i), b = second.get(i);
        const bool c = children.first.get(i), d = children.second.get(i);
        require((c == a && d == b) || (c == b && d == a), "Children must inherit corresponding parental bits");
        if (a != b) { if (c == a) ++from_first; else ++from_second; }
    }
    require(from_first > 400 && from_second > 400, "Mask must mix both parents");
    children.first.set(0, false);
    require(first == alternating() && second == saved_second, "Crossover must preserve parents");
    const auto identical = crossover->cross(first, first, random);
    require(identical.first == first && identical.second == first, "Identical parents must produce identical children");
}

// проверяет сохранение числа живых клеток и допустимость равных битов
void mutation_invariants() {
    const std::unique_ptr<ga::Mutation> mutation = std::make_unique<ga::SwapMutation>();
    std::mt19937_64 random(23);
    const auto original = alternating();
    auto board = original;
    mutation->mutate(board, 0, random);
    require(board == original, "Zero probability must preserve all positions");
    mutation->mutate(board, 1, random);
    require(board.alive_count() == original.alive_count(), "Swaps must preserve live cell count");
    require(board != original, "Full mutation must rearrange a mixed board");
    ga::Genome empty, full;
    for (std::size_t i = 0; i < ga::Genome::size; ++i) full.set(i, true);
    mutation->mutate(empty, 1, random);
    mutation->mutate(full, 1, random);
    require(empty.alive_count() == 0 && full.alive_count() == ga::Genome::size,
            "Swaps of equal bits must be allowed");
}

// отличает вероятность на позицию от вероятности на особь
void mutation_intensity() {
    const ga::SwapMutation mutation;
    const auto original = alternating();
    std::mt19937_64 random(23);
    int changed = 0;
    for (int run = 0; run < 512; ++run) {
        auto board = original;
        mutation.mutate(board, 1.0 / ga::Genome::size, random);
        require(board.alive_count() == original.alive_count(), "Mutation must preserve live cell count");
        for (std::size_t i = 0; i < ga::Genome::size; ++i) changed += board.get(i) != original.get(i);
    }
    // на смешанном поле ожидается около одного изменённого бита за вызов
    require(changed > 200 && changed < 850, "Mutation probability must apply independently to every position");
}

// проверяет отказ при неверной вероятности без изменения поля
void mutation_validation() {
    const ga::SwapMutation mutation;
    std::mt19937_64 random(23);
    auto board = alternating();
    for (double probability : {-0.1, 1.1, std::numeric_limits<double>::infinity(),
                               std::numeric_limits<double>::quiet_NaN()})
        require_invalid_argument([&] { mutation.mutate(board, probability, random); });
    require(board == alternating(), "Invalid probability must not change the genome");
}

// проверяет повторяемость всех операций при одинаковом seed
void reproducibility() {
    const ga::RouletteSelection selection;
    const ga::UniformCrossover crossover;
    const ga::SwapMutation mutation;
    std::mt19937_64 first_random(23), second_random(23);
    const ga::Population population{{alternating(), 3}, {ga::Genome{}, 15}};
    const auto first = selection.select(population, first_random);
    const auto second = selection.select(population, second_random);
    for (std::size_t i = 0; i < first.size(); ++i)
        require(first[i].genome == second[i].genome && first[i].fitness == second[i].fitness,
                "Selection must be reproducible");
    auto a = crossover.cross(population[0].genome, population[1].genome, first_random);
    auto b = crossover.cross(population[0].genome, population[1].genome, second_random);
    require(a == b, "Crossover must be reproducible");
    mutation.mutate(a.first, 0.01, first_random);
    mutation.mutate(b.first, 0.01, second_random);
    require(a.first == b.first, "Mutation must be reproducible");
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"roulette weights", roulette_weights},
        {"roulette edge cases", roulette_edge_cases},
        {"crossover inheritance", crossover_inheritance},
        {"mutation invariants", mutation_invariants},
        {"mutation intensity", mutation_intensity},
        {"mutation validation", mutation_validation},
        {"operator reproducibility", reproducibility},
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
