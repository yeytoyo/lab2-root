#include "command.h"

#include "text_encoding.h"

#include <fstream>

namespace dispatcher {

std::string TaskSpec::display() const {
    auto quote = [](const std::string& word) {
        if (!word.empty() && word.find_first_of(" \t\"") == std::string::npos) return word;
        std::string result = "\"";
        for (char c : word) {
            if (c == '"') result += '\\';
            result += c;
        }
        return result + '"';
    };
    std::string text = quote(executable);
    for (const std::string& argument : arguments) text += ' ' + quote(argument);
    return text;
}

std::vector<std::string> splitCommandLine(const std::string& line) {
    std::vector<std::string> words;
    std::string current;
    bool inWord = false;
    bool inQuotes = false;
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char c = line[i];
        if (inQuotes) {
            if (c == '\\' && i + 1 < line.size() && line[i + 1] == '"') {
                current += '"';
                ++i;
            } else if (c == '"') {
                inQuotes = false;
            } else {
                current += c;
            }
        } else if (c == '"') {
            inQuotes = true;
            inWord = true;
        } else if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            if (inWord) {
                words.push_back(current);
                current.clear();
                inWord = false;
            }
        } else {
            current += c;
            inWord = true;
        }
    }
    if (inQuotes) throw TaskParseError("Незакрытая кавычка: " + line);
    if (inWord) words.push_back(current);
    return words;
}

namespace {

std::string substituteSelf(std::string word, const std::string& selfPath) {
    const std::string marker = "{self}";
    for (std::size_t pos = word.find(marker); pos != std::string::npos; pos = word.find(marker, pos + selfPath.size())) {
        word.replace(pos, marker.size(), selfPath);
    }
    return word;
}

}  // namespace

TaskSpec parseTask(const std::string& line, const std::string& selfPath) {
    std::vector<std::string> words = splitCommandLine(line);
    if (words.empty()) throw TaskParseError("Пустая команда");
    TaskSpec task;
    task.executable = substituteSelf(words.front(), selfPath);
    for (std::size_t i = 1; i < words.size(); ++i) task.arguments.push_back(substituteSelf(words[i], selfPath));
    return task;
}

std::vector<TaskSpec> readTaskList(std::istream& input, const std::string& selfPath) {
    std::vector<TaskSpec> tasks;
    std::string line;
    std::size_t number = 0;
    while (std::getline(input, line)) {
        ++number;
        // Блокнот Windows добавляет в начало UTF-8 файла метку порядка байтов (BOM) — убираем.
        if (number == 1 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
        const std::size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos || line[first] == '#') continue;
        try {
            tasks.push_back(parseTask(line, selfPath));
        } catch (const TaskParseError& error) {
            throw TaskParseError("Строка " + std::to_string(number) + ": " + error.what());
        }
    }
    return tasks;
}

std::vector<TaskSpec> readTaskListFromFile(const std::string& path, const std::string& selfPath) {
    std::ifstream file(pathFromUtf8(path));
    if (!file) throw std::runtime_error("Не удалось открыть файл заданий: " + path);
    return readTaskList(file, selfPath);
}

}  // namespace dispatcher
