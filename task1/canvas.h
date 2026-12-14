#pragma once

#include "types.h"

#include <vector>

namespace compositor {

// Общее изменяемое состояние: изображение, которое одновременно правят все потоки.
class Canvas {
public:
    Canvas(std::size_t width, std::size_t height, Color background);

    std::size_t width() const { return width_; }
    std::size_t height() const { return height_; }
    Color background() const { return background_; }

    // Результирующий пиксель по координатам; за пределами изображения — out_of_range.
    const Pixel& at(std::size_t x, std::size_t y) const;

    // Доступ к строке нужен компоновщику, который работает под блокировкой строки.
    Pixel* row(std::size_t y) { return pixels_.data() + y * width_; }
    const Pixel* row(std::size_t y) const { return pixels_.data() + y * width_; }

private:
    std::size_t width_;
    std::size_t height_;
    Color background_;
    std::vector<Pixel> pixels_;
};

}  // namespace compositor
