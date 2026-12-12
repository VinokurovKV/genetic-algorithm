#pragma once

#include "genetic_algorithm.hpp"
#include <filesystem>

namespace ga {

inline constexpr const char *csv_header =
    "series,run,mutation_probability,best_fitness,cpu_time,generations,invalid_ratio,seed";

// вычисляет вероятность мутации серии
double mutation_probability(int series);

// назначает отдельный seed каждой паре серия-прогон
std::uint64_t experiment_seed(std::uint64_t base_seed, int series, int run);

// сохраняет поля и строку csv, возвращает наличие допустимого решения
bool run_experiment(GeneticAlgorithm &algorithm, int series, int run, std::uint64_t seed,
                    const std::filesystem::path &directory);

// выполняет 10 серий по 10 прогонов в новой или пустой папке
bool run_study(GeneticAlgorithm &algorithm, std::uint64_t base_seed,
               const std::filesystem::path &directory);

} // пространство имён ga
