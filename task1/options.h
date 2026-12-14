#pragma once

#include "renderer.h"
#include "types.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace compositor {

struct Options {
    RenderOptions render;
    std::size_t width = 0;
    std::size_t height = 0;
    Color background;
    std::optional<std::string> rectsPath;     // --rects
    std::optional<std::size_t> generateCount; // --generate
    std::uint64_t seed = 1;
    std::string output;
    std::optional<std::string> logPath;
    std::vector<std::pair<std::size_t, std::size_t>> queries;  // --query X,Y (можно несколько)
    bool verify = false;
    bool help = false;
};

class UsageError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

// Разбирает аргументы командной строки (без argv[0]). Параметры можно также вынести в файл
// конфигурации: --config файл, строки вида «ключ=значение» (ключи те же, что у опций, без «--»).
// Более поздние значения перекрывают более ранние.
Options parseOptions(const std::vector<std::string>& args);

std::string usageText();

}  // namespace compositor
