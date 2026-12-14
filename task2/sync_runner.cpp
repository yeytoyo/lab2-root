#include "process_api.h"
#include "process_support.h"
#include "runner.h"
#include "text_encoding.h"

#include <optional>
#include <thread>

namespace dispatcher {

namespace {

// Блокирующее чтение канала до конца потока.
void drainBlocking(asio::readable_pipe& pipe, StreamData& stream, std::size_t limit) {
    std::vector<char> buffer(64 * 1024);
    for (;;) {
        boost::system::error_code error;
        const std::size_t count = pipe.read_some(asio::buffer(buffer), error);
        appendLimited(stream, buffer.data(), count, limit);
        if (error) {
            if (error != asio::error::eof && error != asio::error::broken_pipe) stream.error = systemToUtf8(error.message());
            return;
        }
    }
}

// Синхронный режим: задания выполняются строго по одному, каждый вызов блокирует поток.
// Канал stderr читается во вспомогательном потоке: иначе процесс, пишущий много в stderr,
// заполнил бы канал и завис, пока мы блокируемся на чтении stdout (классическая взаимоблокировка).
class SyncRunner final : public ProcessRunner {
public:
    std::vector<ProcessResult> run(const std::vector<TaskSpec>& tasks, const RunOptions& options,
                                   const CompletionObserver& observer) override {
        asio::io_context context;
        Stopwatch clock;
        std::vector<ProcessResult> results(tasks.size());
        std::size_t completed = 0;

        for (std::size_t i = 0; i < tasks.size(); ++i) {
            ProcessResult& result = results[i];
            result.index = i;
            result.task = tasks[i];
            result.startMs = clock.ms();

            asio::readable_pipe out(context);
            asio::readable_pipe err(context);
            std::optional<bp::process> process;
            try {
                process.emplace(context, toNative(resolveExecutable(tasks[i].executable)), toNativeArguments(tasks[i].arguments),
                                bp::process_stdio{nullptr, out, err});
            } catch (const std::exception& error) {
                result.status = ProcessStatus::LaunchFailed;
                result.errorMessage = systemToUtf8(error.what());
            }

            if (process) {
                std::thread errReader([&] { drainBlocking(err, result.err, options.maxOutputBytes); });
                drainBlocking(out, result.out, options.maxOutputBytes);
                errReader.join();
                boost::system::error_code error;
                process->wait(error);
                if (error) {
                    result.status = ProcessStatus::WaitFailed;
                    result.errorMessage = systemToUtf8(error.message());
                } else {
                    // wait() возвращает уже обработанное число (при сигнале его не отличить от кода выхода),
                    // поэтому берём «сырой» статус ОС.
                    applyExitStatus(result, process->native_exit_code());
                }
            }

            result.endMs = clock.ms();
            result.completionOrder = ++completed;
            if (observer) {
                observer({result.completionOrder, i, result.endMs, result.status, result.exitCode, result.signal});
            }
        }
        return results;
    }
};

}  // namespace

std::unique_ptr<ProcessRunner> makeSyncRunner() { return std::make_unique<SyncRunner>(); }

}  // namespace dispatcher
