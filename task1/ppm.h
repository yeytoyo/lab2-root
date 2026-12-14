#pragma once

#include "canvas.h"

#include <filesystem>
#include <iosfwd>

namespace compositor {

// Бинарный PPM (P6, 8 бит на канал).
void writePpm(const Canvas& canvas, std::ostream& output);
void writePpm(const Canvas& canvas, const std::filesystem::path& path);

}  // namespace compositor
