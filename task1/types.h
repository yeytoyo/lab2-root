#pragma once

#include <cstddef>
#include <cstdint>

namespace compositor {

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;

    friend bool operator==(const Color& a, const Color& b) {
        return a.r == b.r && a.g == b.g && a.b == b.b;
    }
    friend bool operator!=(const Color& a, const Color& b) { return !(a == b); }
};

// Прямоугольник покрывает клетки x0 <= x < x0 + width и y0 <= y < y0 + height.
// Координаты знаковые: прямоугольник может частично или полностью лежать вне изображения.
struct Rect {
    std::int64_t x = 0;
    std::int64_t y = 0;
    std::int64_t width = 1;
    std::int64_t height = 1;
    Color color;
    std::int64_t priority = 0;
};

// Порядковый номер «нет прямоугольника» — пиксель сохраняет цвет фона.
constexpr std::uint64_t kNoRect = UINT64_MAX;

// Цвет и метаданные победителя хранятся вместе: именно эту тройку (цвет, приоритет, номер)
// нужно обновлять согласованно, иначе пиксель «склеится» из двух разных прямоугольников.
struct Pixel {
    Color color;
    std::int64_t priority = INT64_MIN;
    std::uint64_t rectIndex = kNoRect;

    friend bool operator==(const Pixel& a, const Pixel& b) {
        return a.color == b.color && a.priority == b.priority && a.rectIndex == b.rectIndex;
    }
    friend bool operator!=(const Pixel& a, const Pixel& b) { return !(a == b); }
};

// Правило победителя: больший приоритет, при равенстве — прямоугольник, стоящий позже во входном
// наборе. Это строгий порядок на парах (priority, index), поэтому результат не зависит от
// порядка применения прямоугольников — на этом держится воспроизводимость режимов seq и sync.
inline bool beats(std::int64_t priority, std::uint64_t index, const Pixel& current) {
    return current.rectIndex == kNoRect || priority > current.priority ||
           (priority == current.priority && index > current.rectIndex);
}

}  // namespace compositor
