#pragma once

// Кодировки. Внутри программы весь текст — UTF-8. На Windows это требует явных преобразований
// на границах с ОС: аргументы main() приходят в ANSI-кодовой странице (например, cp1251),
// консоль по умолчанию использует OEM-страницу (cp866/cp437), сообщения ОС — в ANSI,
// а имена файлов и командная строка процессов — в UTF-16. На Linux/macOS всё уже UTF-8.

#include <filesystem>
#include <string>
#include <vector>

namespace dispatcher {

#ifdef _WIN32
using NativeString = std::wstring;
std::wstring utf8ToWide(const std::string& text);
std::string wideToUtf8(const std::wstring& text);
#else
using NativeString = std::string;
#endif

// Строка для передачи ОС при запуске процесса (на Windows — UTF-16).
NativeString toNative(const std::string& utf8);

// Аргументы командной строки в UTF-8 (включая argv[0]). На Windows берутся из UTF-16-строки,
// а не из argv, который испортил бы символы вне ANSI-страницы.
std::vector<std::string> commandLineArguments(int argc, char* argv[]);

// Текст, полученный от ОС (например, system_error::what()), в UTF-8. На Windows он в ANSI-странице.
std::string systemToUtf8(const std::string& text);

// Пути к файлам: из UTF-8 в path и обратно.
std::filesystem::path pathFromUtf8(const std::string& utf8);
std::string pathToUtf8(const std::filesystem::path& path);

// На время жизни объекта консоль выводит UTF-8 (на Windows; в других ОС ничего не делает).
class ConsoleUtf8 {
public:
    ConsoleUtf8();
    ~ConsoleUtf8();
    ConsoleUtf8(const ConsoleUtf8&) = delete;
    ConsoleUtf8& operator=(const ConsoleUtf8&) = delete;

private:
    unsigned previousOutput_ = 0;
    bool active_ = false;
};

}  // namespace dispatcher
