#include "application.h"

#include <iostream>
#include <new>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {
// Журнал выводится в UTF-8; консоль Windows по умолчанию в OEM-странице (cp866/cp437) и показала бы мусор.
class ConsoleUtf8 {
public:
    ConsoleUtf8() {
#ifdef _WIN32
        previous_ = GetConsoleOutputCP();
        active_ = previous_ != 0 && SetConsoleOutputCP(CP_UTF8) != 0;
#endif
    }
    ~ConsoleUtf8() {
#ifdef _WIN32
        if (active_) SetConsoleOutputCP(previous_);
#endif
    }

private:
#ifdef _WIN32
    UINT previous_ = 0;
    bool active_ = false;
#endif
};
}  // namespace

int main(int argc, char* argv[]) {
    using namespace compositor;
    const ConsoleUtf8 console;
    try {
        const Options options = parseOptions(std::vector<std::string>(argv + 1, argv + argc));
        if (options.help) {
            std::cout << usageText();
            return 0;
        }
        Logger logger(options.logPath ? &*options.logPath : nullptr);
        return runApplication(options, logger);
    } catch (const UsageError& error) {
        std::cerr << "Ошибка параметров: " << error.what() << "\n\n" << usageText();
        return 2;
    } catch (const std::bad_alloc&) {
        std::cerr << "Ошибка: недостаточно памяти для изображения такого размера\n";
        return 1;
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
