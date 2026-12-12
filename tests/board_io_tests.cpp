#include "board_io.hpp"

#include <fstream>
#include <functional>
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

// ожидает отказ при неверном файле
template <typename Action>
void require_error(Action action) {
    try { action(); }
    catch (const std::runtime_error &) { return; }
    throw std::runtime_error("Expected a file error");
}

// временные файлы удаляются даже при сбое проверки
class TempDirectory {
public:
    std::filesystem::path path;

    // создаёт отдельную папку для текущей проверки
    TempDirectory() {
        do {
            path = std::filesystem::temp_directory_path() /
                ("life_board_test_" + std::to_string(std::random_device{}()));
        } while (!std::filesystem::create_directory(path));
    }

    // удаляет только файлы текущей проверки
    ~TempDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

// пишет тестовый текст без преобразования переводов строк
void write_text(const std::filesystem::path &path, const std::string &text) {
    std::ofstream output(path, std::ios::binary);
    output << text;
    output.close();
    require(static_cast<bool>(output), "Test fixture could not be written");
}

// создаёт текст пустого поля
std::string empty_text(std::size_t rows = 50, std::size_t columns = 50,
                       const std::string &newline = "\n") {
    std::string text;
    for (std::size_t row = 0; row < rows; ++row) text += std::string(columns, '-') + newline;
    return text;
}

// проверяет сохранение и чтение пустого, смешанного и полного поля
void round_trip() {
    TempDirectory directory;
    const auto path = directory.path / "board.txt";
    for (std::size_t stride : {2501, 3, 1}) {
        ga::Genome board;
        if (stride != 2501)
            for (std::size_t i = 0; i < ga::Genome::size; i += stride) board.set(i, true);
        ga::save_board(board, path);
        require(ga::load_board(path) == board, "Board must survive saving and loading");
    }
}

// проверяет кириллическую Х и точные размеры сохранённой матрицы
void matrix_format() {
    TempDirectory directory;
    const auto path = directory.path / "board.txt";
    ga::Genome board;
    board.set(0, true);
    board.set(ga::Genome::size - 1, true);
    ga::save_board(board, path);
    std::ifstream input(path);
    std::string line;
    for (int row = 0; row < 50; ++row) {
        require(static_cast<bool>(std::getline(input, line)), "File must contain 50 rows");
        const auto expected = row == 0 ? "Х" + std::string(49, '-') :
            row == 49 ? std::string(49, '-') + "Х" : std::string(50, '-');
        require(line == expected, "Rows must contain exactly 50 cells encoded as '-' and Cyrillic 'Х'");
    }
    require(!std::getline(input, line), "File must not have extra rows");
}

// проверяет переводы строк windows и отсутствие последнего перевода строки
void line_endings() {
    TempDirectory directory;
    const auto path = directory.path / "board.txt";
    write_text(path, empty_text(50, 50, "\r\n"));
    require(ga::load_board(path) == ga::Genome{}, "CRLF must be accepted");
    auto text = empty_text();
    text.pop_back();
    write_text(path, text);
    require(ga::load_board(path) == ga::Genome{}, "Last row may end at EOF");
}

// проверяет отказ при неверных размерах и символах
void invalid_matrices() {
    TempDirectory directory;
    const auto path = directory.path / "board.txt";
    for (const auto &text : {empty_text(49), empty_text(51), empty_text(50, 49), empty_text(50, 51),
                             std::string{}, "X" + empty_text().substr(1), "1" + empty_text().substr(1),
                             " " + empty_text().substr(1)}) {
        write_text(path, text);
        require_error([&] { ga::load_board(path); });
    }
}

// проверяет ошибки открытия файлов
void file_errors() {
    TempDirectory directory;
    require_error([&] { ga::load_board(directory.path / "missing.txt"); });
    require_error([&] { ga::save_board(ga::Genome{}, directory.path / "missing" / "board.txt"); });
}

} // анонимное пространство имён

// запускает проверки и возвращает код ошибки при сбое
int main() {
    const std::pair<const char *, std::function<void()>> tests[] = {
        {"board round trip", round_trip},
        {"matrix file format", matrix_format},
        {"line endings", line_endings},
        {"invalid matrices", invalid_matrices},
        {"file errors", file_errors},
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
