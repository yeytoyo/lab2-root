#pragma once

#include "compositor.h"

#include <string>
#include <utility>
#include <vector>

namespace compositor {

enum class Mode {
    Sequential,  // 1: один поток, без синхронизации
    Race,        // 2: несколько потоков, без синхронизации
    Sync         // 3: несколько потоков, блокировки строк
};

std::string toString(Mode mode);
Mode parseMode(const std::string& text);  // seq | race | sync, иначе invalid_argument

struct RenderOptions {
    Mode mode = Mode::Sequential;
    std::size_t threads = 1;
    std::size_t stripes = 0;  // только Sync; 0 — выбрать автоматически
};

// Что сделал каждый поток — промежуточный результат для анализа режима race.
struct ThreadReport {
    std::size_t threadIndex = 0;
    std::size_t firstRect = 0;
    std::size_t rectCount = 0;
    ApplyStats stats;
    double milliseconds = 0.0;
};

struct RenderReport {
    std::size_t threads = 0;
    std::size_t stripes = 0;  // 0 — блокировки не использовались
    std::vector<ThreadReport> perThread;
    ApplyStats total;
};

// Делит [0, count) на не более чем `parts` непрерывных долей, отличающихся по длине не более чем
// на единицу. Пустых долей не бывает: при count == 0 возвращается одна пустая доля.
std::vector<std::pair<std::size_t, std::size_t>> partition(std::size_t count, std::size_t parts);

// Число блокировок «по умолчанию»: по одной на строку, но не больше разумного предела.
std::size_t defaultStripes(std::size_t height);

RenderReport render(const std::vector<Rect>& rects, Canvas& canvas, const RenderOptions& options);

}  // namespace compositor
