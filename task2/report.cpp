#include "report.h"

#include "process_support.h"
#include "text_encoding.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace dispatcher {

std::string previewText(const std::string& text, std::size_t limit) {
    std::size_t end = std::min(limit, text.size());
    // Не режем многобайтовый символ посередине: отступаем до начала символа.
    while (end > 0 && end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
    std::string result;
    static const char* digits = "0123456789abcdef";
    for (std::size_t i = 0; i < end; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c == '\n') result += "\\n";
        else if (c == '\r') result += "\\r";
        else if (c == '\t') result += "\\t";
        else if (c < 0x20 || c == 0x7f) {
            result += "\\x";
            result += digits[c >> 4];
            result += digits[c & 15];
        } else {
            result += static_cast<char>(c);
        }
    }
    if (end < text.size()) result += "…";
    return result;
}

void saveStreams(const std::filesystem::path& directory, const std::vector<ProcessResult>& results) {
    std::filesystem::create_directories(directory);
    auto save = [&](const std::string& name, const std::string& data) {
        std::ofstream file(directory / name, std::ios::binary);
        if (!file) throw std::runtime_error("Не удалось создать файл: " + pathToUtf8(directory / name));
        file.write(data.data(), static_cast<std::streamsize>(data.size()));
        file.close();
        if (!file) throw std::runtime_error("Не удалось записать файл: " + pathToUtf8(directory / name));
    };
    for (const ProcessResult& result : results) {
        const std::string base = "task-" + std::to_string(result.index + 1);
        save(base + ".stdout", result.out.text);
        save(base + ".stderr", result.err.text);
    }
}

std::size_t countFailures(const std::vector<ProcessResult>& results) {
    return static_cast<std::size_t>(std::count_if(results.begin(), results.end(), [](const ProcessResult& r) {
        return r.status != ProcessStatus::Succeeded;
    }));
}

namespace {

void writeStream(std::ostream& output, const char* name, const StreamData& stream, const std::string& file) {
    output << name << ": " << stream.totalBytes << " байт";
    if (stream.truncated) output << " (сохранено " << stream.text.size() << ", остальное отброшено по лимиту)";
    output << ", файл " << file << '\n';
    if (!stream.error.empty()) output << "  ошибка чтения: " << stream.error << '\n';
    if (!stream.text.empty()) output << "  начало: " << previewText(stream.text, 200) << '\n';
}

}  // namespace

void writeReport(std::ostream& output, const ReportInput& input) {
    const std::vector<ProcessResult>& results = *input.results;
    output << std::fixed << std::setprecision(1);
    output << "Диспетчер выполнения программ\n";
    output << "Режим: " << input.mode << ", одновременно процессов: " << input.maxParallel << '\n';
    output << "Начало: " << input.startedAt << '\n';
    output << "Конец: " << input.finishedAt << '\n';
    output << "Общее время: " << input.totalMs << " мс\n\n";

    // Журнал в порядке обработки уведомлений о завершении.
    std::vector<const ProcessResult*> byCompletion;
    for (const ProcessResult& result : results) byCompletion.push_back(&result);
    std::sort(byCompletion.begin(), byCompletion.end(), [](const ProcessResult* a, const ProcessResult* b) {
        return a->completionOrder < b->completionOrder;
    });
    output << "Журнал завершений (в порядке обработки уведомлений):\n";
    for (const ProcessResult* result : byCompletion) {
        output << "  " << result->completionOrder << ". задание " << result->index + 1 << " [+" << result->endMs
               << " мс] — " << toString(result->status);
        if (result->status == ProcessStatus::NonZeroExit || result->status == ProcessStatus::Succeeded) {
            output << ", код " << result->exitCode;
        }
        if (result->signal != 0) output << ", сигнал " << result->signal;
        output << '\n';
    }

    output << "\nРезультаты (в порядке входного списка):\n";
    for (const ProcessResult& result : results) {
        const std::string base = "task-" + std::to_string(result.index + 1);
        output << "\n--- Задание " << result.index + 1 << ": " << result.task.display() << '\n';
        output << "Статус: " << toString(result.status) << '\n';
        if (!result.errorMessage.empty()) output << "Причина: " << result.errorMessage << '\n';
        if (result.status != ProcessStatus::LaunchFailed && result.status != ProcessStatus::WaitFailed) {
            if (result.signal != 0) output << "Сигнал: " << result.signal << '\n';
            else output << "Код завершения: " << result.exitCode << '\n';
            output << "Запущен: +" << result.startMs << " мс, завершён: +" << result.endMs
                   << " мс, длительность: " << result.endMs - result.startMs << " мс\n";
            writeStream(output, "stdout", result.out, pathToUtf8(input.streamsDir / (base + ".stdout")));
            writeStream(output, "stderr", result.err, pathToUtf8(input.streamsDir / (base + ".stderr")));
        }
    }

    const std::size_t failed = countFailures(results);
    output << "\nИтого: заданий " << results.size() << ", успешно " << results.size() - failed
           << ", неуспешно " << failed << '\n';
}

}  // namespace dispatcher
