#include "canvas.h"

#include <stdexcept>

namespace compositor {

Canvas::Canvas(std::size_t width, std::size_t height, Color background)
    : width_(width), height_(height), background_(background) {
    if (width == 0 || height == 0) {
        throw std::invalid_argument("Ширина и высота изображения должны быть положительными");
    }
    if (width > INT64_MAX || height > INT64_MAX || width > pixels_.max_size() / height) {
        throw std::invalid_argument("Слишком большой размер изображения");
    }
    Pixel empty;
    empty.color = background;
    pixels_.assign(width * height, empty);
}

const Pixel& Canvas::at(std::size_t x, std::size_t y) const {
    if (x >= width_ || y >= height_) {
        throw std::out_of_range("Пиксель вне изображения");
    }
    return pixels_[y * width_ + x];
}

}  // namespace compositor
