#pragma once

#include "result.h"
#include "text_encoding.h"

#include <chrono>

namespace dispatcher {

const char* toString(ProcessStatus status);

class Stopwatch {
public:
    Stopwatch() : start_(std::chrono::steady_clock::now()) {}
    double ms() const {
        return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start_).count();
    }

private:
    std::chrono::steady_clock::time_point start_;
};


// Добавляет прочитанный кусок к потоку с учётом лимита сохраняемых байтов.
void appendLimited(StreamData& stream, const char* data, std::size_t size, std::size_t limit);

// Аргументы в виде, пригодном для ОС (на Windows — UTF-16).
std::vector<NativeString> toNativeArguments(const std::vector<std::string>& arguments);

// Для имени без каталога ищет файл в PATH (Boost.Process v2 сам PATH не просматривает).
// Если не найден — возвращает имя как есть, и запуск закончится понятной ошибкой.
std::string resolveExecutable(const std::string& name);

// Разбирает «сырой» статус завершения на код выхода или номер сигнала.
void decodeExit(int nativeStatus, int& exitCode, int& signal);

// Заполняет status/exitCode/signal результата по статусу завершения.
void applyExitStatus(ProcessResult& result, int nativeStatus);

}  // namespace dispatcher
