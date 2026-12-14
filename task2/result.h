#pragma once

#include "command.h"

#include <cstdint>
#include <string>

namespace dispatcher {

enum class ProcessStatus {
    Succeeded,     // код завершения 0
    NonZeroExit,   // процесс завершился с ненулевым кодом
    Signaled,      // процесс убит сигналом (только POSIX)
    LaunchFailed,  // процесс не удалось запустить
    WaitFailed     // не удалось дождаться завершения
};

const char* toString(ProcessStatus status);

// Захваченный поток (stdout или stderr). Хранится не более limit байт, но читается до конца:
// иначе дочерний процесс заблокировался бы на заполненном канале.
struct StreamData {
    std::string text;
    std::uint64_t totalBytes = 0;  // сколько всего прочитано (может быть больше text.size())
    bool truncated = false;
    std::string error;             // ошибка чтения, если была
};

struct ProcessResult {
    std::size_t index = 0;  // номер задания во входном списке (с нуля)
    TaskSpec task;
    ProcessStatus status = ProcessStatus::LaunchFailed;
    int exitCode = -1;
    int signal = 0;
    std::string errorMessage;  // причина для LaunchFailed / WaitFailed
    StreamData out;
    StreamData err;
    double startMs = 0.0;           // момент запуска относительно старта диспетчера
    double endMs = 0.0;             // момент уведомления о завершении
    std::size_t completionOrder = 0;  // порядок обработки уведомлений о завершении (с 1)
};

// Событие журнала завершений.
struct CompletionEvent {
    std::size_t order = 0;
    std::size_t taskIndex = 0;
    double atMs = 0.0;
    ProcessStatus status = ProcessStatus::LaunchFailed;
    int exitCode = -1;
    int signal = 0;
};

}  // namespace dispatcher
