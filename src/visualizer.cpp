#include "visualizer.hpp"
#include "life.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstdint>
#include <cwchar>
#include <memory>
#include <stdexcept>
#include <unistd.h>
#include <curses.h>

namespace ga {
namespace {

// восстанавливает терминал, в том числе при исключении
void close_terminal(SCREEN *screen) {
    endwin();
    delscreen(screen);
}

// перерисовывает поле на прежнем месте
void draw(const Genome &board, int step) {
    int rows = 0, columns = 0;
    getmaxyx(stdscr, rows, columns);
    if (rows < 52 || columns < 51)
        throw std::runtime_error("Resize terminal to at least 51 columns and 52 rows");
    mvprintw(0, 0, "Step %d/100 | alive: %zu | q: quit", step, board.alive_count());
    clrtoeol();
    std::array<wchar_t, Genome::width + 1> line{};
    for (std::size_t row = 0; row < Genome::height; ++row) {
        for (std::size_t column = 0; column < Genome::width; ++column)
            line[column] = board.get(row * Genome::width + column) ? L'Х' : L'-';
        // широкие символы занимают ровно одну клетку терминала
        mvaddwstr(static_cast<int>(row + 1), 0, line.data());
    }
    refresh();
}

// ждёт конца кадра, не ускоряя анимацию при нажатии клавиш
bool wait_frame(const Genome &board, int step) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (std::chrono::steady_clock::now() < deadline) {
        const auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(
            deadline - std::chrono::steady_clock::now()).count();
        timeout(static_cast<int>(std::max<std::int64_t>(1, remaining)));
        const int key = getch();
        if (key == 'q' || key == 'Q' || key == 27) return false;
        if (key == KEY_RESIZE) draw(board, step);
    }
    return true;
}

} // анонимное пространство имён

void visualize(Genome board) {
    if (!isatty(STDIN_FILENO) || !isatty(STDOUT_FILENO))
        throw std::runtime_error("Visualization requires an interactive terminal");
    if (!std::setlocale(LC_ALL, "") || wcwidth(L'Х') != 1)
        throw std::runtime_error("Visualization requires a UTF-8 locale");
    auto *screen = newterm(nullptr, stdout, stdin);
    if (!screen) throw std::runtime_error("Cannot initialize ncurses; check TERM");
    const std::unique_ptr<SCREEN, decltype(&close_terminal)> terminal(screen, close_terminal);
    if (cbreak() == ERR || noecho() == ERR || keypad(stdscr, TRUE) == ERR)
        throw std::runtime_error("Cannot configure terminal input");
    curs_set(0);
    erase();
    for (int step = 0; step <= 100; ++step) {
        draw(board, step);
        if (!wait_frame(board, step)) return;
        if (step < 100) board = Life::step(board);
    }
}

} // пространство имён ga
