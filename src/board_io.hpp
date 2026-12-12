#pragma once

#include "genome.hpp"
#include <filesystem>

namespace ga {

// сохраняет поле строками из символов - и Х
void save_board(const Genome &board, const std::filesystem::path &path);

// читает ровно 50 строк по 50 клеток
Genome load_board(const std::filesystem::path &path);

} // пространство имён ga
