#include "options.h"

#include <charconv>
#include <cstdint>
#include "text_encoding.h"

#include <fstream>

namespace dispatcher {

namespace {

std::size_t parsePositive(const std::string& text, const std::string& key) {
    std::uint64_t value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size() || value == 0 ||
        value > SIZE_MAX) {
        throw UsageError("Параметр " + key + " должен быть положительным целым числом: " + text);
    }
    return static_cast<std::size_t>(value);
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

void apply(Options& options, const std::string& key, const std::string& value);

void applyConfig(Options& options, const std::string& path) {
    std::ifstream file(pathFromUtf8(path));
    if (!file) throw UsageError("Не удалось открыть файл конфигурации: " + path);
    std::string line;
    while (std::getline(file, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;
        const auto equals = line.find('=');
        if (equals == std::string::npos) throw UsageError("В конфигурации ожидалось «ключ=значение»: " + line);
        apply(options, trim(line.substr(0, equals)), trim(line.substr(equals + 1)));
    }
}

void apply(Options& options, const std::string& key, const std::string& value) {
    if (key == "mode") {
        if (value == "sync") options.asynchronous = false;
        else if (value == "async") options.asynchronous = true;
        else throw UsageError("Режим должен быть sync или async: " + value);
    } else if (key == "max-parallel") {
        options.maxParallel = parsePositive(value, key);
    } else if (key == "max-output-bytes") {
        options.maxOutputBytes = parsePositive(value, key);
    } else if (key == "tasks") {
        options.taskFiles.push_back(value);
    } else if (key == "task") {
        options.inlineTasks.push_back(value);
    } else if (key == "report") {
        options.report = value;
    } else if (key == "streams-dir") {
        options.streamsDir = value;
    } else if (key == "config") {
        applyConfig(options, value);
    } else {
        throw UsageError("Неизвестный параметр: " + key);
    }
}

}  // namespace

Options parseOptions(const std::vector<std::string>& args) {
    Options options;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg == "--help") {
            options.help = true;
            return options;
        }
        if (arg.rfind("--", 0) != 0) throw UsageError("Ожидался параметр вида --имя, получено: " + arg);
        std::string key = arg.substr(2);
        std::string value;
        const auto equals = key.find('=');
        if (equals != std::string::npos) {
            value = key.substr(equals + 1);
            key.erase(equals);
        } else {
            if (i + 1 >= args.size()) throw UsageError("Не указано значение параметра --" + key);
            value = args[++i];
        }
        apply(options, key, value);
    }
    if (options.taskFiles.empty() && options.inlineTasks.empty()) {
        throw UsageError("Укажите --tasks ФАЙЛ или --task \"команда\"");
    }
    if (options.report.empty()) throw UsageError("Укажите --report ФАЙЛ");
    return options;
}

std::string usageText() {
    return
        "dispatcher — диспетчер выполнения программ\n"
        "\n"
        "  --mode sync|async        sync: по одному процессу; async: одновременно (по умолчанию async)\n"
        "  --max-parallel N         максимум одновременных процессов в async (по умолчанию 4)\n"
        "  --tasks ФАЙЛ             файл заданий: строка = «программа аргументы…», # — комментарий,\n"
        "                           {self} — путь к самой программе (см. --child)\n"
        "  --task \"КОМАНДА\"         задание прямо в командной строке (можно несколько раз)\n"
        "  --report ФАЙЛ            куда сохранить отчёт\n"
        "  --streams-dir КАТАЛОГ    куда класть полные stdout/stderr (по умолчанию «<отчёт>.streams»)\n"
        "  --max-output-bytes N     сколько байт каждого потока хранить (остальное читается и отбрасывается)\n"
        "  --config ФАЙЛ            читать параметры из файла «ключ=значение»\n"
        "\n"
        "Вспомогательный режим (дочерний процесс для проверок):\n"
        "  dispatcher --child [--out ТЕКСТ] [--err ТЕКСТ] [--sleep-ms N] [--exit-code C]\n"
        "                     [--out-bytes N] [--err-bytes N] [--abort]\n";
}

}  // namespace dispatcher
