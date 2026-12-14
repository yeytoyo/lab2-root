#include "rect_io.h"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>

namespace compositor {

namespace {

std::int64_t parseInt(const std::string& token, std::size_t line, const char* field) {
    std::int64_t value = 0;
    const char* first = token.data();
    const char* last = first + token.size();
    const auto result = std::from_chars(first, last, value);
    if (result.ec != std::errc() || result.ptr != last) {
        throw ParseError(line, std::string("некорректное целое число в поле ") + field + ": " + token);
    }
    return value;
}

std::uint8_t parseChannel(const std::string& token, std::size_t line, const char* field) {
    const std::int64_t value = parseInt(token, line, field);
    if (value < 0 || value > 255) {
        throw ParseError(line, std::string("компонента ") + field + " вне диапазона 0..255");
    }
    return static_cast<std::uint8_t>(value);
}

// SplitMix64: маленький генератор с полностью определённым поведением.
class SplitMix64 {
public:
    explicit SplitMix64(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next() {
        std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    // Число из [low, high] (границы включены).
    std::int64_t between(std::int64_t low, std::int64_t high) {
        const std::uint64_t span = static_cast<std::uint64_t>(high) - static_cast<std::uint64_t>(low) + 1;
        return static_cast<std::int64_t>(static_cast<std::uint64_t>(low) + next() % span);
    }

private:
    std::uint64_t state_;
};

}  // namespace

std::vector<Rect> readRects(std::istream& input) {
    std::vector<Rect> rects;
    std::string text;
    std::size_t lineNumber = 0;
    while (std::getline(input, text)) {
        ++lineNumber;
        const std::size_t comment = text.find('#');
        if (comment != std::string::npos) text.erase(comment);

        std::istringstream line(text);
        std::vector<std::string> tokens;
        for (std::string token; line >> token;) tokens.push_back(token);
        if (tokens.empty()) continue;
        if (tokens.size() != 8) {
            throw ParseError(lineNumber, "ожидалось 8 чисел «x y width height r g b priority», найдено " +
                                             std::to_string(tokens.size()));
        }

        Rect rect;
        rect.x = parseInt(tokens[0], lineNumber, "x");
        rect.y = parseInt(tokens[1], lineNumber, "y");
        rect.width = parseInt(tokens[2], lineNumber, "width");
        rect.height = parseInt(tokens[3], lineNumber, "height");
        if (rect.width <= 0 || rect.height <= 0) {
            throw ParseError(lineNumber, "ширина и высота должны быть положительными");
        }
        rect.color = {parseChannel(tokens[4], lineNumber, "r"), parseChannel(tokens[5], lineNumber, "g"),
                      parseChannel(tokens[6], lineNumber, "b")};
        rect.priority = parseInt(tokens[7], lineNumber, "priority");
        rects.push_back(rect);
    }
    return rects;
}

std::vector<Rect> readRectsFromFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) {
        throw std::runtime_error("Не удалось открыть файл прямоугольников: " + path);
    }
    return readRects(file);
}

std::vector<Rect> generateRects(const GeneratorOptions& options) {
    if (options.canvasWidth == 0 || options.canvasHeight == 0) {
        throw std::invalid_argument("Для генерации нужен положительный размер изображения");
    }
    if (options.maxPriority < 0) {
        throw std::invalid_argument("Максимальный приоритет не может быть отрицательным");
    }
    const auto width = static_cast<std::int64_t>(std::min<std::size_t>(options.canvasWidth, INT64_MAX / 4));
    const auto height = static_cast<std::int64_t>(std::min<std::size_t>(options.canvasHeight, INT64_MAX / 4));

    SplitMix64 random(options.seed);
    std::vector<Rect> rects;
    rects.reserve(options.count);
    for (std::size_t i = 0; i < options.count; ++i) {
        Rect rect;
        // Часть прямоугольников выступает за границы — так проверяется обрезка.
        rect.x = random.between(-width / 8, width - 1);
        rect.y = random.between(-height / 8, height - 1);
        rect.width = random.between(1, std::max<std::int64_t>(1, width / 2));
        rect.height = random.between(1, std::max<std::int64_t>(1, height / 2));
        rect.color = {static_cast<std::uint8_t>(random.next()), static_cast<std::uint8_t>(random.next()),
                      static_cast<std::uint8_t>(random.next())};
        rect.priority = random.between(0, options.maxPriority);
        rects.push_back(rect);
    }
    return rects;
}

}  // namespace compositor
