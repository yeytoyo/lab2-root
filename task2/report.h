#pragma once

#include "result.h"

#include <filesystem>
#include <iosfwd>
#include <string>
#include <vector>

namespace dispatcher {

struct ReportInput {
    std::string mode;  // "sync" | "async"
    std::size_t maxParallel = 1;
    std::string startedAt;
    std::string finishedAt;
    double totalMs = 0.0;
    std::filesystem::path streamsDir;
    const std::vector<ProcessResult>* results = nullptr;
};

// Экранирует управляющие символы для вывода в текстовый отчёт; обрезает до limit байт
// по границе символа UTF-8.
std::string previewText(const std::string& text, std::size_t limit);

// Полные stdout/stderr каждого задания сохраняются в отдельные файлы task-N.stdout / task-N.stderr.
void saveStreams(const std::filesystem::path& directory, const std::vector<ProcessResult>& results);

// Текст отчёта: параметры, журнал завершений, результаты по заданиям, итоги.
void writeReport(std::ostream& output, const ReportInput& input);

std::size_t countFailures(const std::vector<ProcessResult>& results);

}  // namespace dispatcher
