#include "plotter.hpp"
#include "experiment.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "../third_party/plot.h"

namespace ga {
namespace {

// накопленные результаты и номера прогонов серии
struct SeriesData {
    std::set<int> runs;
    int minimum = invalid_fitness;
    int maximum = 0;
    double max_time = 0;
};

// читает строку, убирая перевод строки windows
bool read_line(std::istream &input, std::string &line) {
    if (!std::getline(input, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    return true;
}

// разбивает строку и сохраняет пустые значения
std::vector<std::string> split(const std::string &line) {
    std::istringstream input(line);
    std::vector<std::string> fields;
    std::string field;
    while (std::getline(input, field, ',')) fields.push_back(field);
    if (!line.empty() && line.back() == ',') fields.emplace_back();
    if (fields.size() != 8) throw std::runtime_error("Expected eight CSV columns");
    return fields;
}

// читает конечное число без лишних символов
double number(const std::string &text) {
    std::size_t end = 0;
    const double value = std::stod(text, &end);
    if (end != text.size() || !std::isfinite(value)) throw std::runtime_error("Invalid CSV number");
    return value;
}

// читает целое в заданном диапазоне
int integer(const std::string &text, int low, int high) {
    const double value = number(text);
    if (value < low || value > high || value != std::floor(value))
        throw std::runtime_error("CSV integer out of range");
    return static_cast<int>(value);
}

// читает seed без потери точности
std::uint64_t seed_number(const std::string &text) {
    if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos)
        throw std::runtime_error("Invalid seed");
    return std::stoull(text);
}

// строит один график с точками серий
void draw(const std::filesystem::path &path, const std::string &title,
          const std::string &label, const std::array<double, 10> &values) {
    signalsmith::plot::Plot2D plot(600, 300);
    plot.title(title);
    plot.x.label("Series i").linear(0, 9);
    const double upper = std::max(1.0, *std::max_element(values.begin(), values.end()) * 1.1);
    // небольшой отступ сохраняет видимость нулевого графика
    plot.y.label(label).linear(-upper * 0.05, upper);
    for (int i = 0; i < 10; ++i) plot.x.major(i);
    for (int i = 0; i <= 5; ++i) plot.y.major(upper * i / 5);
    auto &line = plot.line();
    for (int i = 0; i < 10; ++i) line.add(i, values[i]).marker(i, values[i]);
    std::ofstream output(path);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    plot.write(output);
    output.close();
}

} // анонимное пространство имён

std::array<SeriesSummary, 10> read_summaries(const std::filesystem::path &csv_path) {
    std::ifstream input(csv_path);
    if (!input) throw std::runtime_error("Cannot open CSV: " + csv_path.string());
    std::string line;
    if (!read_line(input, line) || line != csv_header) throw std::runtime_error("Unexpected CSV header");
    std::array<SeriesData, 10> series;
    std::set<std::uint64_t> seeds;
    std::size_t row = 1;
    while (read_line(input, line)) {
        ++row;
        try {
            const auto fields = split(line);
            const int i = integer(fields[0], 0, 9), run = integer(fields[1], 1, 10);
            if (fields[3].empty()) throw std::runtime_error("Run has no admissible solution");
            const int fitness = integer(fields[3], 0, invalid_fitness - 1);
            const double probability = number(fields[2]), time = number(fields[4]);
            const double generations = number(fields[5]), invalid = number(fields[6]);
            const double expected_probability = std::pow(1.5, i) / Genome::size;
            if (std::abs(probability - expected_probability) > 1e-14 || time < 0 ||
                generations < 50 || generations != std::floor(generations) || invalid < 0 || invalid > 1)
                throw std::runtime_error("Invalid experiment parameters");
            if (!seeds.insert(seed_number(fields[7])).second) throw std::runtime_error("Duplicate seed");
            auto &s = series[i];
            if (!s.runs.insert(run).second) throw std::runtime_error("Duplicate series/run");
            s.minimum = std::min(s.minimum, fitness);
            s.maximum = std::max(s.maximum, fitness);
            s.max_time = std::max(s.max_time, time);
        } catch (const std::exception &error) {
            throw std::runtime_error("CSV row " + std::to_string(row) + ": " + error.what());
        }
    }
    if (input.bad()) throw std::runtime_error("Cannot read CSV");
    std::array<SeriesSummary, 10> summaries;
    for (int i = 0; i < 10; ++i) {
        const auto &s = series[i];
        if (s.runs.size() != 10) throw std::runtime_error("Plotting requires 10 series of 10 runs");
        summaries[i] = {i, std::pow(1.5, i) / Genome::size, s.maximum - s.minimum, s.minimum, s.max_time};
    }
    return summaries;
}

void plot_results(const std::filesystem::path &csv_path, const std::filesystem::path &directory) {
    const auto summaries = read_summaries(csv_path);
    // исходный csv не должен совпадать с одним из выходных файлов
    for (const auto *name : {"summary.csv", "stability.svg", "quality.svg", "cpu_time.svg"})
        if (std::filesystem::weakly_canonical(csv_path) == std::filesystem::weakly_canonical(directory / name))
            throw std::invalid_argument("Output file would overwrite the source CSV");
    std::filesystem::create_directories(directory);
    std::ofstream output(directory / "summary.csv");
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output << "series,mutation_probability,stability,quality,max_cpu_time\n" << std::setprecision(17);
    std::array<double, 10> stability{}, quality{}, times{};
    for (int i = 0; i < 10; ++i) {
        const auto &s = summaries[i];
        stability[i] = s.stability;
        quality[i] = s.quality;
        times[i] = s.max_cpu_time;
        output << i << ',' << s.mutation_probability << ',' << s.stability << ','
               << s.quality << ',' << s.max_cpu_time << '\n';
    }
    output.close();
    draw(directory / "stability.svg", "Stability (max - min fitness)", "Fitness range", stability);
    draw(directory / "quality.svg", "Quality (minimum fitness)", "Live cells after 100 steps", quality);
    draw(directory / "cpu_time.svg", "CPU time (maximum over 10 runs)", "CPU time, s", times);
}

} // пространство имён ga
