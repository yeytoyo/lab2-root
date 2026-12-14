#include "application.h"

#include "report.h"
#include "runner.h"
#include "text_encoding.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace dispatcher {

namespace {

std::string wallClock(std::chrono::system_clock::time_point point) {
    const std::time_t time = std::chrono::system_clock::to_time_t(point);
    const auto millis =
        std::chrono::duration_cast<std::chrono::milliseconds>(point.time_since_epoch()).count() % 1000;
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    std::ostringstream text;
    text << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '.' << std::setw(3) << std::setfill('0') << millis;
    return text.str();
}

std::string describe(const CompletionEvent& event) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(1) << "[+" << event.atMs << " мс] завершение №" << event.order
         << ": задание " << event.taskIndex + 1 << " — " << toString(event.status);
    if (event.status == ProcessStatus::Succeeded || event.status == ProcessStatus::NonZeroExit) {
        text << ", код " << event.exitCode;
    }
    if (event.signal != 0) text << ", сигнал " << event.signal;
    return text.str();
}

}  // namespace

std::string selfExecutablePath(const std::string& argv0) {
#ifdef _WIN32
    wchar_t buffer[32768];
    const DWORD length = GetModuleFileNameW(nullptr, buffer, 32768);
    if (length > 0 && length < 32768) return wideToUtf8(std::wstring(buffer, length));
#else
    std::error_code error;
    const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
    if (!error) return pathToUtf8(path);
#endif
    return pathToUtf8(std::filesystem::absolute(pathFromUtf8(argv0)));
}

int runApplication(const Options& options, const std::string& selfPath, std::ostream& log) {
    using Clock = std::chrono::steady_clock;
    const auto wallStart = std::chrono::system_clock::now();
    const auto start = Clock::now();
    log << "Начало работы программы: " << wallClock(wallStart) << '\n';

    std::vector<TaskSpec> tasks;
    for (const std::string& file : options.taskFiles) {
        const auto loaded = readTaskListFromFile(file, selfPath);
        tasks.insert(tasks.end(), loaded.begin(), loaded.end());
    }
    for (const std::string& line : options.inlineTasks) tasks.push_back(parseTask(line, selfPath));

    RunOptions runOptions;
    runOptions.maxParallel = options.asynchronous ? options.maxParallel : 1;
    runOptions.maxOutputBytes = options.maxOutputBytes;
    const std::string mode = options.asynchronous ? "async" : "sync";
    log << "Режим: " << mode << ", заданий: " << tasks.size()
        << ", одновременно процессов: " << runOptions.maxParallel << '\n';

    // Журнал завершений пишется в момент обработки уведомления — в порядке завершения, а не запуска.
    auto observer = [&log](const CompletionEvent& event) { log << describe(event) << '\n'; };
    const auto runner = options.asynchronous ? makeAsyncRunner() : makeSyncRunner();
    const std::vector<ProcessResult> results = runner->run(tasks, runOptions, observer);

    const double totalMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    const std::string finishedAt = wallClock(std::chrono::system_clock::now());

    std::filesystem::path streamsDir = pathFromUtf8(options.streamsDir ? *options.streamsDir : options.report + ".streams");
    saveStreams(streamsDir, results);

    ReportInput input;
    input.mode = mode;
    input.maxParallel = runOptions.maxParallel;
    input.startedAt = wallClock(wallStart);
    input.finishedAt = finishedAt;
    input.totalMs = totalMs;
    input.streamsDir = streamsDir;
    input.results = &results;

    const std::filesystem::path reportPath = pathFromUtf8(options.report);
    if (reportPath.has_parent_path()) std::filesystem::create_directories(reportPath.parent_path());
    std::ofstream report(reportPath, std::ios::binary);
    if (!report) throw std::runtime_error("Не удалось открыть файл отчёта: " + options.report);
    writeReport(report, input);
    report.close();
    if (!report) throw std::runtime_error("Не удалось записать отчёт: " + options.report);

    const std::size_t failed = countFailures(results);
    log << "Конец работы программы: " << finishedAt << '\n';
    log << std::fixed << std::setprecision(1) << "Общее время работы: " << totalMs << " мс\n";
    log << "Успешно: " << results.size() - failed << ", неуспешно: " << failed << ". Отчёт: " << options.report << '\n';
    return failed == 0 ? 0 : 4;
}

}  // namespace dispatcher
