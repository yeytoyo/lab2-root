#include "analysis.h"

#include <stdexcept>

namespace compositor {

std::uint64_t imageChecksum(const Canvas& canvas) {
    std::uint64_t hash = 1469598103934665603ULL;
    auto mix = [&hash](std::uint8_t byte) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    };
    for (std::size_t y = 0; y < canvas.height(); ++y) {
        const Pixel* row = canvas.row(y);
        for (std::size_t x = 0; x < canvas.width(); ++x) {
            mix(row[x].color.r);
            mix(row[x].color.g);
            mix(row[x].color.b);
        }
    }
    return hash;
}

std::size_t countInconsistent(const Canvas& canvas, const std::vector<Rect>& rects) {
    std::size_t bad = 0;
    for (std::size_t y = 0; y < canvas.height(); ++y) {
        const Pixel* row = canvas.row(y);
        for (std::size_t x = 0; x < canvas.width(); ++x) {
            const Pixel& pixel = row[x];
            if (pixel.rectIndex == kNoRect) {
                if (pixel.color != canvas.background()) ++bad;
                continue;
            }
            if (pixel.rectIndex >= rects.size()) {
                ++bad;
                continue;
            }
            const Rect& owner = rects[pixel.rectIndex];
            if (pixel.color != owner.color || pixel.priority != owner.priority) ++bad;
        }
    }
    return bad;
}

std::size_t countDifferences(const Canvas& first, const Canvas& second) {
    if (first.width() != second.width() || first.height() != second.height()) {
        throw std::invalid_argument("Изображения разного размера нельзя сравнивать");
    }
    std::size_t different = 0;
    for (std::size_t y = 0; y < first.height(); ++y) {
        const Pixel* a = first.row(y);
        const Pixel* b = second.row(y);
        for (std::size_t x = 0; x < first.width(); ++x) {
            if (a[x] != b[x]) ++different;
        }
    }
    return different;
}

Pixel referencePixel(const std::vector<Rect>& rects, std::size_t x, std::size_t y, Color background) {
    Pixel result;
    result.color = background;
    const auto px = static_cast<__int128>(x);
    const auto py = static_cast<__int128>(y);
    for (std::size_t i = 0; i < rects.size(); ++i) {
        const Rect& rect = rects[i];
        const bool inside = px >= rect.x && px < static_cast<__int128>(rect.x) + rect.width &&
                            py >= rect.y && py < static_cast<__int128>(rect.y) + rect.height;
        if (inside && beats(rect.priority, i, result)) {
            result.color = rect.color;
            result.priority = rect.priority;
            result.rectIndex = i;
        }
    }
    return result;
}

}  // namespace compositor
