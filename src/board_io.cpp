#include "board_io.hpp"
#include <fstream>
#include <stdexcept>
#include <string>

namespace ga {

void save_board(const Genome &board, const std::filesystem::path &path) {
    std::ofstream output(path);
    if (!output) throw std::runtime_error("Cannot create board: " + path.string());
    for (std::size_t row = 0; row < Genome::height; ++row) {
        for (std::size_t column = 0; column < Genome::width; ++column)
            output << (board.get(row * Genome::width + column) ? "Х" : "-");
        output << '\n';
    }
    output.close();
    if (!output) throw std::runtime_error("Cannot write board: " + path.string());
}

Genome load_board(const std::filesystem::path &path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open board: " + path.string());
    Genome board;
    std::string line;
    const std::string alive = "Х";
    for (std::size_t row = 0; row < Genome::height; ++row) {
        if (!std::getline(input, line)) throw std::runtime_error("Board must have 50 rows");
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::size_t offset = 0;
        for (std::size_t column = 0; column < Genome::width; ++column) {
            if (offset >= line.size()) throw std::runtime_error("Board row must have 50 cells");
            if (line[offset] == '-') ++offset;
            else if (line.compare(offset, alive.size(), alive) == 0) {
                board.set(row * Genome::width + column, true);
                // кириллическая Х занимает два байта в utf-8
                offset += alive.size();
            } else throw std::runtime_error("Board cells must be '-' or Cyrillic 'Х'");
        }
        if (offset != line.size()) throw std::runtime_error("Board row must have 50 cells");
    }
    if (std::getline(input, line)) throw std::runtime_error("Board must have exactly 50 rows");
    if (input.bad()) throw std::runtime_error("Cannot read board: " + path.string());
    return board;
}

} // пространство имён ga
