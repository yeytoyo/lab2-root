#include "process_api.h"
#include "process_support.h"
#include "runner.h"
#include "text_encoding.h"

#include <boost/asio/experimental/awaitable_operators.hpp>

#include <algorithm>
#include <exception>
#include <memory>

namespace dispatcher {

namespace {

using namespace asio::experimental::awaitable_operators;

// Всё общее состояние живёт в одном потоке (io_context.run() вызывается из одного потока),
// поэтому мьютексы не нужны: корутины переключаются только в точках co_await.
struct SharedState {
    const std::vector<TaskSpec>& tasks;
    const RunOptions& options;
    const CompletionObserver& observer;
    std::vector<ProcessResult>& results;
    Stopwatch clock;
    std::size_t next = 0;       // следующее невзятое задание
    std::size_t completed = 0;  // сколько уведомлений о завершении обработано
};

// Фиксирует завершение задания: порядок обработки уведомлений и время.
void recordCompletion(SharedState& state, ProcessResult& result) {
    result.endMs = state.clock.ms();
    result.completionOrder = ++state.completed;
    if (state.observer) {
        state.observer({result.completionOrder, result.index, result.endMs, result.status, result.exitCode,
                        result.signal});
    }
}

// Асинхронное чтение канала до конца: пока данных нет, поток свободен для других корутин.
asio::awaitable<void> drain(asio::readable_pipe& pipe, StreamData& stream, std::size_t limit) {
    std::vector<char> buffer(64 * 1024);
    for (;;) {
        boost::system::error_code error;
        const std::size_t count = co_await pipe.async_read_some(
            asio::buffer(buffer), asio::redirect_error(asio::use_awaitable, error));
        appendLimited(stream, buffer.data(), count, limit);
        if (error) {
            if (error != asio::error::eof && error != asio::error::broken_pipe) stream.error = systemToUtf8(error.message());
            co_return;
        }
    }
}

// Ожидание уведомления о завершении процесса; в момент его обработки пишется журнал завершений.
asio::awaitable<void> awaitExit(bp::process& process, SharedState& state, ProcessResult& result) {
    boost::system::error_code error;
    co_await process.async_wait(asio::redirect_error(asio::use_awaitable, error));
    if (error) {
        result.status = ProcessStatus::WaitFailed;
        result.errorMessage = systemToUtf8(error.message());
    } else {
        applyExitStatus(result, process.native_exit_code());  // «сырой» статус ОС
    }
    recordCompletion(state, result);
}

asio::awaitable<void> runTask(SharedState& state, std::size_t index) {
    ProcessResult& result = state.results[index];
    result.index = index;
    result.task = state.tasks[index];
    result.startMs = state.clock.ms();

    const auto executor = co_await asio::this_coro::executor;
    asio::readable_pipe out(executor);
    asio::readable_pipe err(executor);
    std::unique_ptr<bp::process> process;
    try {
        process = std::make_unique<bp::process>(executor, toNative(resolveExecutable(result.task.executable)),
                                                toNativeArguments(result.task.arguments),
                                                bp::process_stdio{nullptr, out, err});
    } catch (const std::exception& error) {
        result.status = ProcessStatus::LaunchFailed;
        result.errorMessage = systemToUtf8(error.what());
        recordCompletion(state, result);
        co_return;
    }

    // stdout, stderr и ожидание завершения идут одновременно и не блокируют друг друга.
    co_await (drain(out, result.out, state.options.maxOutputBytes) &&
              drain(err, result.err, state.options.maxOutputBytes) && awaitExit(*process, state, result));
}

// Рабочая корутина берёт следующее задание, пока они есть. Число таких корутин и есть
// ограничение на одновременно работающие процессы.
asio::awaitable<void> worker(SharedState& state) {
    while (state.next < state.tasks.size()) {
        const std::size_t index = state.next++;
        co_await runTask(state, index);
    }
}

class AsyncRunner final : public ProcessRunner {
public:
    std::vector<ProcessResult> run(const std::vector<TaskSpec>& tasks, const RunOptions& options,
                                   const CompletionObserver& observer) override {
        std::vector<ProcessResult> results(tasks.size());
        if (tasks.empty()) return results;
        if (options.maxParallel == 0) throw std::invalid_argument("Лимит одновременных процессов должен быть положительным");

        SharedState state{tasks, options, observer, results, Stopwatch(), 0, 0};
        asio::io_context context;
        std::exception_ptr failure;
        const std::size_t workers = std::min(options.maxParallel, tasks.size());
        for (std::size_t i = 0; i < workers; ++i) {
            asio::co_spawn(context, worker(state), [&failure](std::exception_ptr error) {
                if (error && !failure) failure = error;
            });
        }
        context.run();
        if (failure) std::rethrow_exception(failure);
        return results;
    }
};

}  // namespace

std::unique_ptr<ProcessRunner> makeAsyncRunner() { return std::make_unique<AsyncRunner>(); }

}  // namespace dispatcher
