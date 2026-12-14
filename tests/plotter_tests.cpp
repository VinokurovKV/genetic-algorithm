#include "experiment.hpp"
#include "plotter.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

// сообщает об ошибке проверки
void require(bool condition, const std::string &message) {
    if (!condition) throw std::runtime_error(message);
}

// ожидает отказ при неверных данных
template <typename Action>
void require_error(Action action) {
    try { action(); }
    catch (const std::exception &) { return; }
    throw std::runtime_error("Expected a plotting error");
}

class TempDirectory {
public:
    std::filesystem::path path;

    // создаёт отдельную папку проверки
    TempDirectory() {
        do {
            path = std::filesystem::temp_directory_path() /
                ("life_plot_test_" + std::to_string(std::random_device{}()));
        } while (!std::filesystem::create_directory(path));
    }

    // удаляет только файлы текущей проверки
    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

using Rows = std::vector<std::array<std::string, 8>>;

// создаёт 100 записей с заранее известными минимумами и максимумами
Rows sample_rows() {
    Rows rows;
    for (int series = 0; series < 10; ++series) {
        for (int run = 1; run <= 10; ++run) {
            std::ostringstream probability;
            probability << std::setprecision(17) << std::pow(1.5, series) / 2500;
            const auto index = static_cast<std::uint64_t>(series * 10 + run - 1);
            rows.push_back({std::to_string(series), std::to_string(run), probability.str(),
                std::to_string(series + run), std::to_string(series * 0.1 + run * 0.2), "50", "0.1",
                std::to_string(std::numeric_limits<std::uint64_t>::max() - index)});
        }
    }
    return rows;
}

// пишет проверочный csv, поддерживая переводы строк windows
void write_csv(const std::filesystem::path &path, const Rows &rows, const std::string &newline = "\n") {
    std::ofstream output(path, std::ios::binary);
    output << ga::csv_header << newline;
    for (const auto &row : rows) {
        for (std::size_t i = 0; i < row.size(); ++i) {
            if (i) output << ',';
            output << row[i];
        }
        output << newline;
    }
    output.close();
    require(static_cast<bool>(output), "Could not write test CSV");
}

// читает файл целиком для проверки сохранности исходных данных
std::string read_text(const std::filesystem::path &path) {
    std::ifstream input(path);
    require(static_cast<bool>(input), "Expected output file");
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// проверяет группировку, точные показатели и независимость от порядка строк
void aggregation() {
    TempDirectory directory;
    const auto path = directory.path / "runs.csv";
    auto rows = sample_rows();
    std::reverse(rows.begin(), rows.end());
    write_csv(path, rows, "\r\n");
    const auto summaries = ga::read_summaries(path);
    for (int i = 0; i < 10; ++i) {
        const auto &s = summaries[i];
        require(s.series == i && s.quality == i + 1 && s.stability == 9, "Series must use min and max across ten runs");
        require(std::abs(s.max_cpu_time - (2 + 0.1 * i)) < 1e-12, "CPU metric must be maximum, not mean");
        require(std::abs(s.mutation_probability - std::pow(1.5, i) / 2500) < 1e-15, "Probability must match the series");
    }
}

// проверяет горизонтальные графики и повторное построение
void flat_plots() {
    TempDirectory directory;
    const auto path = directory.path / "runs.csv";
    const auto plots = directory.path / "plots";
    auto rows = sample_rows();
    for (auto &row : rows) row[3] = "3";
    write_csv(path, rows);
    const auto original = read_text(path);
    const auto summaries = ga::read_summaries(path);
    for (const auto &s : summaries) require(s.quality == 3 && s.stability == 0, "Equal scores must give zero range");
    ga::plot_results(path, plots);
    ga::plot_results(path, plots);
    for (const auto *name : {"stability.svg", "quality.svg", "cpu_time.svg"}) {
        const auto svg = read_text(plots / name);
        require(svg.find("<svg") != std::string::npos && svg.find("</svg>") != std::string::npos,
                "Each plot must be saved as SVG");
    }
    const auto summary = read_text(plots / "summary.csv");
    require(summary.find("series,mutation_probability,stability,quality,max_cpu_time\n") == 0,
            "Summary must explain its columns");
    require(std::count(summary.begin(), summary.end(), '\n') == 11, "Summary must have ten series");
    require(read_text(path) == original, "Plotting must preserve source CSV");
}

// проверяет неполные данные, дубликаты и неверные числа
void invalid_csv() {
    TempDirectory directory;
    const auto path = directory.path / "runs.csv";
    auto rows = sample_rows();
    rows.pop_back();
    write_csv(path, rows);
    require_error([&] { ga::plot_results(path, directory.path / "plots"); });
    require(!std::filesystem::exists(directory.path / "plots"), "Incomplete study must not produce plots");
    rows = sample_rows();
    rows.push_back(rows[0]);
    write_csv(path, rows);
    require_error([&] { ga::read_summaries(path); });
    rows = sample_rows();
    rows[1][7] = rows[0][7];
    write_csv(path, rows);
    require_error([&] { ga::read_summaries(path); });
    const std::pair<std::size_t, std::string> invalid_fields[] = {
        {0, "10"}, {1, "0"}, {2, "0.5"}, {3, ""}, {3, "2501"}, {3, "2.5"},
        {4, "nan"}, {4, "inf"}, {4, "-1"}, {4, "1x"}, {5, "49"}, {5, "50.5"},
        {6, "1.1"}, {7, "-1"}, {7, "18446744073709551616"}, {7, "23,extra"},
    };
    for (const auto &[column, value] : invalid_fields) {
        rows = sample_rows();
        rows[0][column] = value;
        write_csv(path, rows);
        require_error([&] { ga::read_summaries(path); });
    }
}

// проверяет защиту исходного csv от перезаписи
void source_protection() {
    TempDirectory directory;
    for (const auto *name : {"summary.csv", "stability.svg", "quality.svg", "cpu_time.svg"}) {
        const auto path = directory.path / name;
        write_csv(path, sample_rows());
        const auto original = read_text(path);
        require_error([&] { ga::plot_results(path, directory.path); });
        require(read_text(path) == original, "Source CSV must never be overwritten");
    }
}

// проверяет ошибки чтения и записи файлов
void file_errors() {
    TempDirectory directory;
    const auto path = directory.path / "runs.csv";
    require_error([&] { ga::read_summaries(path); });
    { std::ofstream output(path); output << "wrong header\n"; }
    require_error([&] { ga::read_summaries(path); });
    write_csv(path, sample_rows());
    require_error([&] { ga::plot_results(path, path); });
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"series aggregation", aggregation},
        {"flat SVG plots", flat_plots},
        {"invalid plot CSV", invalid_csv},
        {"plot source protection", source_protection},
        {"plot file errors", file_errors},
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
