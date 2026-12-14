#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dispatcher {

// Вспомогательный режим: программа запускается как дочерний процесс с заданным поведением.
// Так проверки не зависят от внешних утилит и воспроизводимы на любой ОС.
struct ChildOptions {
    std::string out;           // --out ТЕКСТ: строка в stdout
    std::string err;           // --err ТЕКСТ: строка в stderr
    std::uint64_t sleepMs = 0; // --sleep-ms N: пауза до вывода
    int exitCode = 0;          // --exit-code C
    std::uint64_t outBytes = 0;  // --out-bytes N: N байт предсказуемого узора в stdout
    std::uint64_t errBytes = 0;  // --err-bytes N: то же в stderr
    bool abort = false;        // --abort: аварийное завершение (сигнал)
};

ChildOptions parseChildOptions(const std::vector<std::string>& args);

// Узор известной длины: байт номер i зависит только от i, поэтому приёмная сторона может проверить
// содержимое. Для stdout начинается с 'a', для stderr — с 'A'.
std::string makePattern(std::uint64_t bytes, bool upperCase);

int runChild(const ChildOptions& options);

}  // namespace dispatcher
