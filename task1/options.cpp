#include "options.h"

#include <charconv>
#include <fstream>
#include <sstream>
#include <thread>

namespace compositor {

namespace {

std::uint64_t parseUnsigned(const std::string& text, const std::string& key) {
    std::uint64_t value = 0;
    const char* first = text.data();
    const char* last = first + text.size();
    const auto result = std::from_chars(first, last, value);
    if (text.empty() || result.ec != std::errc() || result.ptr != last) {
        throw UsageError("Параметр " + key + " должен быть неотрицательным целым числом: " + text);
    }
    return value;
}

std::size_t parseSize(const std::string& text, const std::string& key) {
    const std::uint64_t value = parseUnsigned(text, key);
    if (value > SIZE_MAX) throw UsageError("Слишком большое значение параметра " + key);
    return static_cast<std::size_t>(value);
}

std::vector<std::string> splitList(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::string part;
    std::istringstream stream(text);
    while (std::getline(stream, part, separator)) parts.push_back(part);
    if (!text.empty() && text.back() == separator) parts.emplace_back();
    return parts;
}

std::string trim(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

Color parseColor(const std::string& text) {
    const auto parts = splitList(text, ',');
    if (parts.size() != 3) throw UsageError("Цвет задаётся как R,G,B: " + text);
    std::uint8_t channels[3];
    for (int i = 0; i < 3; ++i) {
        const std::uint64_t value = parseUnsigned(parts[i], "background");
        if (value > 255) throw UsageError("Компонента цвета вне диапазона 0..255: " + parts[i]);
        channels[i] = static_cast<std::uint8_t>(value);
    }
    return {channels[0], channels[1], channels[2]};
}

bool isFlag(const std::string& key) { return key == "verify" || key == "help"; }

void applyOption(Options& options, const std::string& key, const std::string& value);

void applyConfigFile(Options& options, const std::string& path) {
    std::ifstream file(path);
    if (!file) throw UsageError("Не удалось открыть файл конфигурации: " + path);
    std::string line;
    while (std::getline(file, line)) {
        const auto comment = line.find('#');
        if (comment != std::string::npos) line.erase(comment);
        line = trim(line);
        if (line.empty()) continue;
        const auto equals = line.find('=');
        if (equals == std::string::npos) {
            const std::string key = line;
            if (!isFlag(key)) throw UsageError("В конфигурации ожидалось «ключ=значение»: " + line);
            applyOption(options, key, "");
        } else {
            applyOption(options, trim(line.substr(0, equals)), trim(line.substr(equals + 1)));
        }
    }
}

void applyOption(Options& options, const std::string& key, const std::string& value) {
    if (key == "help") {
        options.help = true;
    } else if (key == "verify") {
        options.verify = true;
    } else if (key == "mode") {
        try {
            options.render.mode = parseMode(value);
        } catch (const std::invalid_argument& error) {
            throw UsageError(error.what());
        }
    } else if (key == "threads") {
        options.render.threads = parseSize(value, key);
        if (options.render.threads == 0) throw UsageError("Число потоков должно быть положительным");
    } else if (key == "stripes") {
        options.render.stripes = parseSize(value, key);
    } else if (key == "width") {
        options.width = parseSize(value, key);
    } else if (key == "height") {
        options.height = parseSize(value, key);
    } else if (key == "background") {
        options.background = parseColor(value);
    } else if (key == "rects") {
        options.rectsPath = value;
        options.generateCount.reset();
    } else if (key == "generate") {
        options.generateCount = parseSize(value, key);
        options.rectsPath.reset();
    } else if (key == "seed") {
        options.seed = parseUnsigned(value, key);
    } else if (key == "output") {
        options.output = value;
    } else if (key == "log") {
        options.logPath = value;
    } else if (key == "query") {
        const auto parts = splitList(value, ',');
        if (parts.size() != 2) throw UsageError("Запрос задаётся как X,Y: " + value);
        options.queries.emplace_back(parseSize(parts[0], "query"), parseSize(parts[1], "query"));
    } else if (key == "config") {
        applyConfigFile(options, value);
    } else {
        throw UsageError("Неизвестный параметр: " + key);
    }
}

}  // namespace

Options parseOptions(const std::vector<std::string>& args) {
    Options options;
    const unsigned hardware = std::thread::hardware_concurrency();
    options.render.threads = hardware == 0 ? 2 : hardware;

    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if (arg.rfind("--", 0) != 0) throw UsageError("Ожидался параметр вида --имя, получено: " + arg);
        std::string key = arg.substr(2);
        std::string value;
        const auto equals = key.find('=');
        if (equals != std::string::npos) {
            value = key.substr(equals + 1);
            key.erase(equals);
        } else if (!isFlag(key)) {
            if (i + 1 >= args.size()) throw UsageError("Не указано значение параметра --" + key);
            value = args[++i];
        }
        applyOption(options, key, value);
    }
    if (options.help) return options;

    if (options.width == 0 || options.height == 0) {
        throw UsageError("Укажите положительные --width и --height");
    }
    if (!options.rectsPath && !options.generateCount) {
        throw UsageError("Укажите --rects ФАЙЛ или --generate N");
    }
    if (options.output.empty()) throw UsageError("Укажите --output ФАЙЛ.ppm");
    return options;
}

std::string usageText() {
    return
        "compositor — компоновщик цветных прямоугольников (PPM)\n"
        "\n"
        "  --mode seq|race|sync   seq: один поток; race: потоки без синхронизации;\n"
        "                         sync: потоки с блокировками строк (по умолчанию seq)\n"
        "  --threads N            число потоков (по умолчанию — число ядер)\n"
        "  --stripes N            число мьютексов в режиме sync (0 — авто: min(высота, 4096))\n"
        "  --width W --height H   размер изображения\n"
        "  --background R,G,B     цвет фона (по умолчанию 0,0,0)\n"
        "  --rects ФАЙЛ           прямоугольники: «x y width height r g b priority» в строке\n"
        "  --generate N [--seed S] сгенерировать N прямоугольников (детерминированно)\n"
        "  --output ФАЙЛ.ppm      куда сохранить изображение\n"
        "  --query X,Y            вывести цвет пикселя (можно несколько раз)\n"
        "  --verify               сравнить результат с эталонным последовательным запуском\n"
        "  --log ФАЙЛ             дублировать журнал в файл\n"
        "  --config ФАЙЛ          читать параметры из файла «ключ=значение»\n"
        "  --help                 эта справка\n";
}

}  // namespace compositor
