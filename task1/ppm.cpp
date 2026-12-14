#include "ppm.h"

#include <fstream>
#include <stdexcept>
#include <vector>

namespace compositor {

void writePpm(const Canvas& canvas, std::ostream& output) {
    output << "P6\n" << canvas.width() << ' ' << canvas.height() << "\n255\n";
    std::vector<char> line(canvas.width() * 3);
    for (std::size_t y = 0; y < canvas.height(); ++y) {
        const Pixel* row = canvas.row(y);
        for (std::size_t x = 0; x < canvas.width(); ++x) {
            line[x * 3 + 0] = static_cast<char>(row[x].color.r);
            line[x * 3 + 1] = static_cast<char>(row[x].color.g);
            line[x * 3 + 2] = static_cast<char>(row[x].color.b);
        }
        output.write(line.data(), static_cast<std::streamsize>(line.size()));
    }
}

void writePpm(const Canvas& canvas, const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Не удалось открыть файл для записи: " + path.string());
    }
    writePpm(canvas, file);
    file.close();
    if (!file) {
        throw std::runtime_error("Не удалось записать файл: " + path.string());
    }
}

}  // namespace compositor
