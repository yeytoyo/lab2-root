#include "compositor.h"

#include <algorithm>

namespace compositor {

std::optional<Span> clipSpan(std::int64_t start, std::int64_t length, std::size_t limit) {
    if (length <= 0 || limit == 0) {
        return std::nullopt;
    }
    const std::int64_t bound = static_cast<std::int64_t>(std::min<std::size_t>(limit, INT64_MAX));
    if (start >= bound) {
        return std::nullopt;
    }
    // Конец отрезка. При start <= 0 сумма заведомо не переполняется; при start > 0 проверяем.
    std::int64_t end = bound;
    if (start <= 0 || length <= INT64_MAX - start) {
        end = std::min(start + length, bound);
    }
    const std::int64_t begin = std::max<std::int64_t>(start, 0);
    if (end <= begin) {
        return std::nullopt;
    }
    return Span{static_cast<std::size_t>(begin), static_cast<std::size_t>(end)};
}

ApplyStats applyRect(const Rect& rect, std::uint64_t index, Canvas& canvas, RowLocker& locker) {
    ApplyStats stats;
    const auto columns = clipSpan(rect.x, rect.width, canvas.width());
    const auto rows = clipSpan(rect.y, rect.height, canvas.height());
    if (!columns || !rows) {
        return stats;
    }

    for (std::size_t y = rows->begin; y < rows->end; ++y) {
        RowGuard guard(locker, y);
        Pixel* row = canvas.row(y);
        for (std::size_t x = columns->begin; x < columns->end; ++x) {
            Pixel& pixel = row[x];
            ++stats.visited;
            // Между проверкой и записью другой поток (в режиме race) может изменить пиксель:
            // это и есть гонка «проверка-запись». Три присваивания ниже — не атомарны,
            // поэтому без блокировки цвет и метаданные могут оказаться от разных прямоугольников.
            if (beats(rect.priority, index, pixel)) {
                pixel.color = rect.color;
                pixel.priority = rect.priority;
                pixel.rectIndex = index;
                ++stats.written;
            }
        }
    }
    return stats;
}

}  // namespace compositor
