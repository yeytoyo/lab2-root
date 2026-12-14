#pragma once

#include "canvas.h"

#include <vector>

namespace compositor {

// Контрольная сумма (FNV-1a) по цветам пикселей: по ней видно, совпали ли два запуска.
std::uint64_t imageChecksum(const Canvas& canvas);

// Число пикселей, у которых цвет или приоритет не соответствуют прямоугольнику с записанным
// номером. Такое возможно только после гонки: цвет и метаданные «склеились» из разных объектов.
std::size_t countInconsistent(const Canvas& canvas, const std::vector<Rect>& rects);

// Число пикселей, различающихся (по любому полю) у двух изображений одинакового размера.
std::size_t countDifferences(const Canvas& first, const Canvas& second);

// Эталон «в лоб»: победитель для одного пикселя перебором всех прямоугольников.
// Медленно, но не зависит ни от многопоточности, ни от обрезки — используется в тестах.
Pixel referencePixel(const std::vector<Rect>& rects, std::size_t x, std::size_t y, Color background);

}  // namespace compositor
