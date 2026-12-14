#pragma once

#include <array>
#include <filesystem>

namespace ga {

// показатели одной серии из десяти прогонов
struct SeriesSummary {
    int series = 0;
    double mutation_probability = 0;
    int stability = 0;
    int quality = 0;
    double max_cpu_time = 0;
};

// проверяет полный csv и вычисляет показатели серий
std::array<SeriesSummary, 10> read_summaries(const std::filesystem::path &csv_path);

// сохраняет три svg и сводный csv
void plot_results(const std::filesystem::path &csv_path, const std::filesystem::path &directory);

} // пространство имён ga
