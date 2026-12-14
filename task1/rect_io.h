#pragma once

#include "types.h"

#include <iosfwd>
#include <stdexcept>
#include <vector>

namespace compositor {

// Ошибка разбора входного файла с номером строки.
class ParseError : public std::runtime_error {
public:
    ParseError(std::size_t line, const std::string& message)
        : std::runtime_error("Строка " + std::to_string(line) + ": " + message) {}
};

// Формат: по одному прямоугольнику в строке — «x y width height r g b priority».
// Пустые строки и всё после «#» игнорируются.
std::vector<Rect> readRects(std::istream& input);
std::vector<Rect> readRectsFromFile(const std::string& path);

// Детерминированная генерация набора для исследований: один seed — один и тот же набор
// на любой платформе (используется собственный генератор, а не std::uniform_int_distribution).
struct GeneratorOptions {
    std::size_t count = 0;
    std::size_t canvasWidth = 0;
    std::size_t canvasHeight = 0;
    std::uint64_t seed = 1;
    std::int64_t maxPriority = 10;  // мало значений — много равных приоритетов
};
std::vector<Rect> generateRects(const GeneratorOptions& options);

}  // namespace compositor
