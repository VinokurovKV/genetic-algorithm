#include "fitness.hpp"

#include <functional>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// создаёт поле по координатам живых клеток
ga::Genome pattern(std::initializer_list<std::pair<int, int>> cells) {
    ga::Genome board;
    for (const auto &[row, column] : cells)
        board.set(row * ga::Genome::width + column, true);
    return board;
}

// проверяет штраф для пустого поля и неподвижного блока
void stationary_penalty() {
    const ga::LifeFitness fitness;
    require(ga::invalid_fitness == 2501, "Penalty must exceed all possible live cell counts");
    require(fitness.evaluate(ga::Genome{}) == ga::invalid_fitness, "Empty board is stationary");
    const auto block = pattern({{20, 20}, {20, 21}, {21, 20}, {21, 21}});
    require(fitness.evaluate(block) == ga::invalid_fitness, "Block is stationary");
}

// проверяет штраф для изначально нестационарного, но вымирающего поля
void extinction_penalty() {
    const ga::LifeFitness fitness;
    const auto pair = pattern({{20, 20}, {20, 21}});
    require(fitness.evaluate(pair) == ga::invalid_fitness, "Extinction before step 100 must be penalized");
}

// проверяет допустимость периодического состояния
void oscillator_score() {
    const ga::LifeFitness fitness;
    const auto blinker = pattern({{25, 24}, {25, 25}, {25, 26}});
    require(fitness.evaluate(blinker) == 3, "Blinker must remain admissible with score 3");
}

// проверяет оценку движущегося планера
void glider_score() {
    const ga::LifeFitness fitness;
    const auto glider = pattern({{10, 11}, {11, 12}, {12, 10}, {12, 11}, {12, 12}});
    require(fitness.evaluate(glider) == 5, "Glider must remain admissible with score 5");
}

// отличает оценку после 100 шагов от оценок после 99 и 101
void exact_step_score() {
    const ga::LifeFitness fitness;
    const auto pentomino = pattern({{24, 25}, {24, 26}, {25, 24}, {25, 25}, {26, 25}});
    // независимый подсчёт даёт 72, 78 и 81 клетку на шагах 99, 100 и 101
    require(fitness.evaluate(pentomino) == 78, "R-pentomino must have score 78 after exactly 100 steps");
}

// проверяет обновление оценок через абстрактный интерфейс
void population_evaluation() {
    const auto blinker = pattern({{25, 24}, {25, 25}, {25, 26}});
    ga::Population population{{blinker, 123}, {ga::Genome{}, 123}};
    const std::unique_ptr<ga::Fitness> fitness = std::make_unique<ga::LifeFitness>();
    fitness->evaluate_population(population);
    require(population.size() == 2, "Evaluation must preserve population size");
    require(population[0].fitness == 3, "Valid score must be updated");
    require(population[1].fitness == ga::invalid_fitness, "Invalid individual must remain with a penalty");
    require(population[0].genome == blinker && population[1].genome == ga::Genome{},
            "Evaluation must preserve initial genomes");
    ga::Population empty;
    fitness->evaluate_population(empty);
    require(empty.empty(), "Empty population must remain empty");
}

// проверяет независимость особей при копировании популяции
void population_copy() {
    ga::Population original{{pattern({{0, 0}}), 10}};
    auto copy = original;
    copy[0].genome.set(0, false);
    copy[0].fitness = 20;
    require(original[0].genome.get(0) && original[0].fitness == 10,
            "Population copy must not share genomes or scores");
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"stationary penalty", stationary_penalty},
        {"extinction penalty", extinction_penalty},
        {"oscillator score", oscillator_score},
        {"glider score", glider_score},
        {"exact step score", exact_step_score},
        {"population evaluation", population_evaluation},
        {"population copy", population_copy},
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
