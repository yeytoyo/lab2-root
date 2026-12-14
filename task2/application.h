#pragma once

#include "options.h"

#include <iosfwd>

namespace dispatcher {

// Путь к исполняемому файлу самой программы (нужен для подстановки {self} в заданиях).
std::string selfExecutablePath(const std::string& argv0);

// Читает задания, запускает их выбранным исполнителем, пишет журнал в `log` и отчёт в файл.
// Коды возврата: 0 — все задания успешны; 4 — есть неуспешные задания (отчёт при этом полный).
int runApplication(const Options& options, const std::string& selfPath, std::ostream& log);

}  // namespace dispatcher
