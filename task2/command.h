#pragma once

#include <iosfwd>
#include <stdexcept>
#include <string>
#include <vector>

namespace dispatcher {

// Одно задание: исполняемый файл и аргументы.
struct TaskSpec {
    std::string executable;
    std::vector<std::string> arguments;

    // Строка для журнала: аргументы с пробелами берутся в кавычки.
    std::string display() const;
};

class TaskParseError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// Делит командную строку на слова: слова разделяются пробелами, "..." группирует слова с пробелами
// (внутри кавычек \" — это кавычка, прочие обратные слэши остаются как есть — удобно для путей
// Windows). Пустые кавычки "" дают пустой аргумент. Незакрытая кавычка — TaskParseError.
std::vector<std::string> splitCommandLine(const std::string& line);

// Разбирает одну командную строку в задание; пустая строка недопустима.
TaskSpec parseTask(const std::string& line, const std::string& selfPath);

// Список заданий: одно на строку; пустые строки и строки, начинающиеся с «#», пропускаются.
// Подстрока {self} заменяется на путь к самой программе (для вспомогательного режима --child).
std::vector<TaskSpec> readTaskList(std::istream& input, const std::string& selfPath);
std::vector<TaskSpec> readTaskListFromFile(const std::string& path, const std::string& selfPath);

}  // namespace dispatcher
