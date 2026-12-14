#pragma once

#include "result.h"

#include <functional>
#include <memory>
#include <vector>

namespace dispatcher {

struct RunOptions {
    std::size_t maxParallel = 1;                    // только async
    std::size_t maxOutputBytes = 16u * 1024 * 1024;  // лимит сохраняемых байтов на каждый поток
};

// Вызывается в момент обработки уведомления о завершении процесса.
using CompletionObserver = std::function<void(const CompletionEvent&)>;

// Интерфейс исполнителя: приложение зависит от абстракции, а не от конкретного режима.
class ProcessRunner {
public:
    virtual ~ProcessRunner() = default;
    // Результаты возвращаются в порядке входного списка, независимо от порядка завершения.
    virtual std::vector<ProcessResult> run(const std::vector<TaskSpec>& tasks, const RunOptions& options,
                                           const CompletionObserver& observer) = 0;
};

std::unique_ptr<ProcessRunner> makeSyncRunner();
std::unique_ptr<ProcessRunner> makeAsyncRunner();

}  // namespace dispatcher
