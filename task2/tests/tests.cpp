#include "test_framework.h"

#include "application.h"
#include "child_mode.h"
#include "command.h"
#include "options.h"
#include "process_support.h"
#include "report.h"
#include "text_encoding.h"
#include "runner.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace dispatcher;
namespace fs = std::filesystem;

namespace {

const std::string kSelf = DISPATCHER_BINARY;

TaskSpec child(std::vector<std::string> arguments) {
    TaskSpec task;
    task.executable = kSelf;
    task.arguments = {"--child"};
    task.arguments.insert(task.arguments.end(), arguments.begin(), arguments.end());
    return task;
}

std::string slurp(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

double elapsedMs(const std::function<void()>& action) {
    const auto start = std::chrono::steady_clock::now();
    action();
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

std::vector<ProcessResult> runWith(bool async, const std::vector<TaskSpec>& tasks, std::size_t parallel = 4,
                                   std::size_t limit = 16u * 1024 * 1024) {
    RunOptions options;
    options.maxParallel = parallel;
    options.maxOutputBytes = limit;
    return (async ? makeAsyncRunner() : makeSyncRunner())->run(tasks, options, nullptr);
}

}  // namespace

// ---------- Разбор команд ----------

TEST(split_plain_words) {
    const auto words = splitCommandLine("  prog  a   b\tc ");
    CHECK_EQ(words.size(), 4u);
    CHECK_EQ(words[0], std::string("prog"));
    CHECK_EQ(words[3], std::string("c"));
}

TEST(split_quotes_group_words_and_allow_empty_argument) {
    const auto words = splitCommandLine("prog \"hello world\" \"\" x\"y z\"w");
    CHECK_EQ(words.size(), 4u);
    CHECK_EQ(words[1], std::string("hello world"));
    CHECK_EQ(words[2], std::string(""));
    CHECK_EQ(words[3], std::string("xy zw"));
}

TEST(split_escaped_quote_and_windows_path) {
    const auto words = splitCommandLine("prog \"say \\\"hi\\\"\" \"C:\\dir\\file.exe\"");
    CHECK_EQ(words[1], std::string("say \"hi\""));
    CHECK_EQ(words[2], std::string("C:\\dir\\file.exe"));
}

TEST(split_unclosed_quote_is_error) { CHECK_THROWS(splitCommandLine("prog \"abc")); }

TEST(parseTask_substitutes_self_and_rejects_empty) {
    const TaskSpec task = parseTask("{self} --child --out {self}x", "/bin/me");
    CHECK_EQ(task.executable, std::string("/bin/me"));
    CHECK_EQ(task.arguments.size(), 3u);
    CHECK_EQ(task.arguments[2], std::string("/bin/mex"));
    CHECK_THROWS(parseTask("   ", "/bin/me"));
}

TEST(task_list_skips_comments_and_reports_line_numbers) {
    std::istringstream good("# комментарий\n\n  prog a\n   # ещё\nprog2\n");
    const auto tasks = readTaskList(good, "me");
    CHECK_EQ(tasks.size(), 2u);
    CHECK_EQ(tasks[0].executable, std::string("prog"));
    std::istringstream bad("prog\nprog \"x\n");
    try {
        readTaskList(bad, "me");
        CHECK(false);
    } catch (const TaskParseError& error) {
        CHECK(std::string(error.what()).find("Строка 2") != std::string::npos);
    }
}

TEST(task_list_strips_utf8_bom) {
    std::istringstream input("\xEF\xBB\xBFprog a\n");
    const auto tasks = readTaskList(input, "me");
    CHECK_EQ(tasks.size(), 1u);
    CHECK_EQ(tasks[0].executable, std::string("prog"));
}

TEST(text_encoding_roundtrips_utf8_paths_and_arguments) {
    const std::string text = "каталог/файл.txt";
    CHECK_EQ(pathToUtf8(pathFromUtf8(text)), text);
    CHECK_EQ(systemToUtf8("ascii"), std::string("ascii"));
}

TEST(display_quotes_arguments_with_spaces) {
    TaskSpec task;
    task.executable = "p";
    task.arguments = {"a b", "c"};
    CHECK_EQ(task.display(), std::string("p \"a b\" c"));
}

// ---------- Вспомогательные функции ----------

TEST(appendLimited_truncates_but_counts_everything) {
    StreamData stream;
    appendLimited(stream, "abcdef", 6, 4);
    appendLimited(stream, "ghi", 3, 4);
    CHECK_EQ(stream.text, std::string("abcd"));
    CHECK_EQ(stream.totalBytes, 9u);
    CHECK(stream.truncated);
}

TEST(appendLimited_exact_fit_is_not_truncated) {
    StreamData stream;
    appendLimited(stream, "abcd", 4, 4);
    CHECK(!stream.truncated);
    CHECK_EQ(stream.text, std::string("abcd"));
}

TEST(previewText_escapes_and_cuts_on_utf8_boundary) {
    CHECK_EQ(previewText("a\nb\t\x01", 100), std::string("a\\nb\\t\\x01"));
    const std::string text = "ab\xD0\xB6\xD0\xB6";  // «abжж»
    const std::string cut = previewText(text, 3);    // не режем «ж» пополам
    CHECK_EQ(cut, std::string("ab…"));
}

TEST(pattern_is_deterministic_and_distinct_for_streams) {
    CHECK_EQ(makePattern(200, false), makePattern(200, false));
    CHECK(makePattern(100, false) != makePattern(100, true));
    CHECK_EQ(makePattern(80, false).back(), '\n');
}

TEST(child_options_parse_and_reject) {
    const ChildOptions options = parseChildOptions({"--out", "x", "--sleep-ms", "5", "--exit-code", "3", "--abort"});
    CHECK_EQ(options.out, std::string("x"));
    CHECK_EQ(options.sleepMs, 5u);
    CHECK_EQ(options.exitCode, 3);
    CHECK(options.abort);
    CHECK_THROWS(parseChildOptions({"--bogus", "1"}));
    CHECK_THROWS(parseChildOptions({"--sleep-ms", "abc"}));
    CHECK_THROWS(parseChildOptions({"--out"}));
}

// ---------- Исполнители: проверяются оба режима одинаковыми тестами ----------

namespace {

void checkSeparateStreamsAndExitCode(bool async) {
    const auto results = runWith(async, {child({"--out", "hello", "--err", "oops", "--exit-code", "7"})});
    CHECK_EQ(results.size(), 1u);
    CHECK(results[0].status == ProcessStatus::NonZeroExit);
    CHECK_EQ(results[0].exitCode, 7);
    CHECK_EQ(results[0].out.text, std::string("hello\n"));
    CHECK_EQ(results[0].err.text, std::string("oops\n"));
}

void checkSuccessAndEmptyOutput(bool async) {
    const auto results = runWith(async, {child({})});
    CHECK(results[0].status == ProcessStatus::Succeeded);
    CHECK_EQ(results[0].exitCode, 0);
    CHECK_EQ(results[0].out.totalBytes, 0u);
    CHECK_EQ(results[0].err.totalBytes, 0u);
}

void checkLaunchFailureDoesNotAffectOthers(bool async) {
    TaskSpec missing;
    missing.executable = "/definitely/not/here/program";
    const auto results = runWith(async, {child({"--out", "a"}), missing, child({"--out", "b"})});
    CHECK_EQ(results.size(), 3u);
    CHECK(results[1].status == ProcessStatus::LaunchFailed);
    CHECK(!results[1].errorMessage.empty());
    CHECK(results[0].status == ProcessStatus::Succeeded);
    CHECK(results[2].status == ProcessStatus::Succeeded);
    CHECK_EQ(results[2].out.text, std::string("b\n"));
}

void checkLargeOutputOnBothStreams(bool async) {
    // 3 МБ в каждый канал: намного больше буфера канала ОС (обычно 64 КБ).
    const std::uint64_t size = 3u * 1024 * 1024;
    const auto results = runWith(async, {child({"--out-bytes", std::to_string(size), "--err-bytes", std::to_string(size)})});
    CHECK(results[0].status == ProcessStatus::Succeeded);
    CHECK_EQ(results[0].out.totalBytes, size);
    CHECK_EQ(results[0].err.totalBytes, size);
    CHECK(results[0].out.text == makePattern(size, false));
    CHECK(results[0].err.text == makePattern(size, true));
}

void checkOutputLimitStillDrainsPipe(bool async) {
    const std::uint64_t size = 2u * 1024 * 1024;
    const auto results = runWith(async, {child({"--out-bytes", std::to_string(size)})}, 4, 1000);
    CHECK(results[0].status == ProcessStatus::Succeeded);  // процесс не завис на полном канале
    CHECK_EQ(results[0].out.totalBytes, size);
    CHECK_EQ(results[0].out.text.size(), 1000u);
    CHECK(results[0].out.truncated);
}

void checkResultsFollowInputOrder(bool async) {
    const auto results = runWith(async, {child({"--sleep-ms", "150", "--out", "first"}), child({"--out", "second"})});
    CHECK_EQ(results[0].out.text, std::string("first\n"));
    CHECK_EQ(results[1].out.text, std::string("second\n"));
    CHECK_EQ(results[0].index, 0u);
    CHECK_EQ(results[1].index, 1u);
}

}  // namespace

TEST(sync_separate_streams_and_exit_code) { checkSeparateStreamsAndExitCode(false); }
TEST(async_separate_streams_and_exit_code) { checkSeparateStreamsAndExitCode(true); }
TEST(sync_success_and_empty_output) { checkSuccessAndEmptyOutput(false); }
TEST(async_success_and_empty_output) { checkSuccessAndEmptyOutput(true); }
TEST(sync_launch_failure_isolated) { checkLaunchFailureDoesNotAffectOthers(false); }
TEST(async_launch_failure_isolated) { checkLaunchFailureDoesNotAffectOthers(true); }
TEST(sync_large_output_both_streams) { checkLargeOutputOnBothStreams(false); }
TEST(async_large_output_both_streams) { checkLargeOutputOnBothStreams(true); }
TEST(sync_output_limit_drains_pipe) { checkOutputLimitStillDrainsPipe(false); }
TEST(async_output_limit_drains_pipe) { checkOutputLimitStillDrainsPipe(true); }
TEST(sync_results_in_input_order) { checkResultsFollowInputOrder(false); }
TEST(async_results_in_input_order) { checkResultsFollowInputOrder(true); }

#ifndef _WIN32
TEST(async_reports_death_by_signal) {
    const auto results = runWith(true, {child({"--abort"}), child({"--out", "ok"})});
    CHECK(results[0].status == ProcessStatus::Signaled);
    CHECK(results[0].signal != 0);
    CHECK(results[1].status == ProcessStatus::Succeeded);
}
#endif

TEST(empty_task_list_returns_empty_result) {
    CHECK(runWith(true, {}).empty());
    CHECK(runWith(false, {}).empty());
}

TEST(async_rejects_zero_parallel_limit) { CHECK_THROWS(runWith(true, {child({})}, 0)); }

// ---------- Конкурентность ----------

TEST(async_completion_order_follows_finish_not_start) {
    const std::vector<TaskSpec> tasks = {child({"--sleep-ms", "500"}), child({"--sleep-ms", "100"}),
                                         child({"--sleep-ms", "300"})};
    std::vector<std::size_t> order;
    RunOptions options;
    options.maxParallel = 3;
    makeAsyncRunner()->run(tasks, options, [&](const CompletionEvent& event) { order.push_back(event.taskIndex); });
    CHECK_EQ(order.size(), 3u);
    CHECK_EQ(order[0], 1u);
    CHECK_EQ(order[1], 2u);
    CHECK_EQ(order[2], 0u);
}

TEST(async_runs_processes_concurrently_and_sync_does_not) {
    const std::vector<TaskSpec> tasks = {child({"--sleep-ms", "400"}), child({"--sleep-ms", "400"}),
                                         child({"--sleep-ms", "400"})};
    const double asyncMs = elapsedMs([&] { runWith(true, tasks, 3); });
    const double syncMs = elapsedMs([&] { runWith(false, tasks); });
    CHECK(asyncMs < 900);   // ≈ 400 мс: все три ждут одновременно
    CHECK(syncMs >= 1200);  // ≥ 3 × 400 мс: по очереди
}

TEST(async_respects_parallel_limit) {
    const std::vector<TaskSpec> tasks = {child({"--sleep-ms", "300"}), child({"--sleep-ms", "300"}),
                                         child({"--sleep-ms", "300"}), child({"--sleep-ms", "300"})};
    std::vector<ProcessResult> results;
    const double ms = elapsedMs([&] { results = runWith(true, tasks, 2); });
    CHECK(ms >= 600);  // две «волны» по 300 мс
    CHECK(ms < 1150);  // но не четыре подряд
    // В любой момент работает не более двух процессов: у каждого интервала [старт, конец)
    // пересекается не более чем один другой.
    for (const ProcessResult& a : results) {
        int overlapping = 0;
        for (const ProcessResult& b : results) {
            if (&a != &b && a.startMs < b.endMs - 20 && b.startMs < a.endMs - 20) ++overlapping;
        }
        CHECK(overlapping <= 1);
    }
}

TEST(sync_completion_order_equals_start_order) {
    std::vector<std::size_t> order;
    RunOptions options;
    makeSyncRunner()->run({child({"--sleep-ms", "100"}), child({})}, options,
                          [&](const CompletionEvent& event) { order.push_back(event.taskIndex); });
    CHECK_EQ(order.size(), 2u);
    CHECK_EQ(order[0], 0u);
    CHECK_EQ(order[1], 1u);
}

// ---------- Параметры ----------

TEST(options_parse_and_validate) {
    const Options options = parseOptions({"--mode", "sync", "--max-parallel=3", "--task", "x", "--report", "r.txt"});
    CHECK(!options.asynchronous);
    CHECK_EQ(options.maxParallel, 3u);
    CHECK_EQ(options.inlineTasks.size(), 1u);
    CHECK_THROWS(parseOptions({"--mode", "fast", "--task", "x", "--report", "r"}));
    CHECK_THROWS(parseOptions({"--max-parallel", "0", "--task", "x", "--report", "r"}));
    CHECK_THROWS(parseOptions({"--task", "x"}));                  // нет --report
    CHECK_THROWS(parseOptions({"--report", "r"}));                // нет заданий
    CHECK_THROWS(parseOptions({"--bogus", "1", "--task", "x", "--report", "r"}));
}

// ---------- Сквозной сценарий ----------

TEST(application_end_to_end_report_and_exit_code) {
    const fs::path dir = fs::temp_directory_path() / "dispatcher_e2e_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    {
        std::ofstream tasks(dir / "tasks.txt");
        tasks << "# тестовые задания\n"
              << "{self} --child --sleep-ms 200 --out slow\n"
              << "{self} --child --out fast --err warn\n"
              << "{self} --child --exit-code 5\n"
              << "/no/such/program arg\n";
    }
    const Options options = parseOptions({"--mode", "async", "--max-parallel", "4", "--tasks",
                                          (dir / "tasks.txt").string(), "--report", (dir / "report.txt").string()});
    std::ostringstream log;
    const int code = runApplication(options, kSelf, log);
    CHECK_EQ(code, 4);  // есть неуспешные задания, но отчёт полный

    const std::string report = slurp(dir / "report.txt");
    CHECK(report.find("Журнал завершений") != std::string::npos);
    CHECK(report.find("ошибка запуска") != std::string::npos);
    CHECK(report.find("Код завершения: 5") != std::string::npos);
    CHECK(report.find("Итого: заданий 4, успешно 2, неуспешно 2") != std::string::npos);
    CHECK_EQ(slurp(dir / "report.txt.streams" / "task-1.stdout"), std::string("slow\n"));
    CHECK_EQ(slurp(dir / "report.txt.streams" / "task-2.stderr"), std::string("warn\n"));
    CHECK(log.str().find("Начало работы программы") != std::string::npos);
    CHECK(log.str().find("Общее время работы") != std::string::npos);
    fs::remove_all(dir);
}

TEST_MAIN()
