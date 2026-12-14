#include "application.h"
#include "child_mode.h"
#include "text_encoding.h"

#include <iostream>

int main(int argc, char* argv[]) {
    using namespace dispatcher;
    // Весь текст внутри — UTF-8: консоль переключается на UTF-8, аргументы берутся в UTF-8.
    const ConsoleUtf8 console;
    const std::vector<std::string> allArguments = commandLineArguments(argc, argv);
    const std::vector<std::string> args(allArguments.begin() + 1, allArguments.end());
    try {
        // Вспомогательный режим: программа играет роль дочернего процесса с заданным поведением.
        if (!args.empty() && args[0] == "--child") {
            return runChild(parseChildOptions({args.begin() + 1, args.end()}));
        }
        const Options options = parseOptions(args);
        if (options.help) {
            std::cout << usageText();
            return 0;
        }
        return runApplication(options, selfExecutablePath(allArguments[0]), std::cout);
    } catch (const UsageError& error) {
        std::cerr << "Ошибка параметров: " << error.what() << "\n\n" << usageText();
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
