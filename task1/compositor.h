#pragma once

#include "canvas.h"
#include "locking.h"

#include <optional>

namespace compositor {

// Полуинтервал [begin, end) клеток внутри изображения.
struct Span {
    std::size_t begin;
    std::size_t end;
};

// Обрезает отрезок [start, start + length) по границам [0, limit).
// Работает без переполнения для любых int64: start может быть очень большим или отрицательным.
// Возвращает nullopt, если отрезок целиком вне изображения.
std::optional<Span> clipSpan(std::int64_t start, std::int64_t length, std::size_t limit);

// Счётчики, которые поток копит у себя (без общих данных), чтобы не влиять на замеры.
struct ApplyStats {
    std::uint64_t visited = 0;  // сколько клеток проверено
    std::uint64_t written = 0;  // сколько клеток перезаписано (прямоугольник оказался «сильнее»)

    ApplyStats& operator+=(const ApplyStats& other) {
        visited += other.visited;
        written += other.written;
        return *this;
    }
};

// Накладывает один прямоугольник на изображение.
// Блокировка берётся на строку целиком: «проверить приоритет и записать цвет + приоритет +
// номер» — это составная операция, и она должна быть атомарной относительно других потоков.
ApplyStats applyRect(const Rect& rect, std::uint64_t index, Canvas& canvas, RowLocker& locker);

}  // namespace compositor
