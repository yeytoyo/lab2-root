#pragma once

#include "logger.h"
#include "options.h"

namespace compositor {

// Выполняет весь сценарий: загрузка, построение изображения, анализ, сохранение, журнал.
// Коды возврата: 0 — успех; 3 — режим seq/sync дал результат, не совпавший с эталоном (--verify).
int runApplication(const Options& options, Logger& log);

}  // namespace compositor
