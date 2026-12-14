#pragma once

#include "command.h"

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatcher {

class UsageError : public std::invalid_argument {
public:
    using std::invalid_argument::invalid_argument;
};

struct Options {
    bool asynchronous = true;
    std::size_t maxParallel = 4;
    std::size_t maxOutputBytes = 16u * 1024 * 1024;
    std::vector<std::string> taskFiles;     // --tasks (можно несколько)
    std::vector<std::string> inlineTasks;   // --task "команда" (можно несколько)
    std::string report;
    std::optional<std::string> streamsDir;  // по умолчанию «<отчёт>.streams»
    bool help = false;
};

// Параметры командной строки (без argv[0]) и/или файла «ключ=значение» (--config).
Options parseOptions(const std::vector<std::string>& args);
std::string usageText();

}  // namespace dispatcher
