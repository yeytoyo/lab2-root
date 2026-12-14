#include "application.h"

#include "analysis.h"
#include "ppm.h"
#include "rect_io.h"

#include <chrono>
#include <iomanip>
#include <sstream>

namespace compositor {

namespace {

using Clock = std::chrono::steady_clock;

double millisecondsSince(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::string formatMs(double value) {
    std::ostringstream text;
    text << std::fixed << std::setprecision(3) << value << " мс";
    return text.str();
}

std::string hex(std::uint64_t value) {
    std::ostringstream text;
    text << std::hex << std::setw(16) << std::setfill('0') << value;
    return text.str();
}

std::vector<Rect> loadRects(const Options& options) {
    if (options.rectsPath) return readRectsFromFile(*options.rectsPath);
    GeneratorOptions generator;
    generator.count = *options.generateCount;
    generator.canvasWidth = options.width;
    generator.canvasHeight = options.height;
    generator.seed = options.seed;
    return generateRects(generator);
}

}  // namespace

int runApplication(const Options& options, Logger& log) {
    const auto wallStart = std::chrono::system_clock::now();
    const auto programStart = Clock::now();
    log.line("Начало работы программы: " + formatWallClock(wallStart));

    const auto loadStart = Clock::now();
    const std::vector<Rect> rects = loadRects(options);
    const double loadMs = millisecondsSince(loadStart);
    Canvas canvas(options.width, options.height, options.background);

    log.line("Режим: " + toString(options.render.mode) + ", потоков (запрошено): " +
             std::to_string(options.render.mode == Mode::Sequential ? 1 : options.render.threads));
    log.line("Изображение: " + std::to_string(options.width) + "x" + std::to_string(options.height) +
             ", прямоугольников: " + std::to_string(rects.size()) + " (загрузка: " + formatMs(loadMs) + ")");

    // Замеряется только построение изображения: ввод-вывод и анализ в это время не входят.
    const auto renderStart = Clock::now();
    const RenderReport report = render(rects, canvas, options.render);
    const double renderMs = millisecondsSince(renderStart);

    log.line("Построение изображения: " + formatMs(renderMs) + ", потоков: " + std::to_string(report.threads) +
             (report.stripes ? ", мьютексов: " + std::to_string(report.stripes) : ""));
    for (const ThreadReport& thread : report.perThread) {
        log.line("  поток " + std::to_string(thread.threadIndex) + ": прямоугольники [" +
                 std::to_string(thread.firstRect) + ", " + std::to_string(thread.firstRect + thread.rectCount) +
                 "), проверено клеток " + std::to_string(thread.stats.visited) + ", записано " +
                 std::to_string(thread.stats.written) + ", " + formatMs(thread.milliseconds));
    }

    const std::size_t inconsistent = countInconsistent(canvas, rects);
    log.line("Контрольная сумма изображения: " + hex(imageChecksum(canvas)));
    log.line("Пикселей с рассогласованными цветом и метаданными: " + std::to_string(inconsistent));

    int exitCode = 0;
    if (options.verify) {
        Canvas reference(options.width, options.height, options.background);
        RenderOptions sequential;
        render(rects, reference, sequential);
        const std::size_t different = countDifferences(canvas, reference);
        log.line("Отличий от эталонного последовательного результата: " + std::to_string(different) + " пикселей");
        if (options.render.mode != Mode::Race && (different != 0 || inconsistent != 0)) {
            log.line("ОШИБКА: детерминированный режим дал результат, не совпавший с эталоном");
            exitCode = 3;
        }
    }

    writePpm(canvas, options.output);
    log.line("Изображение сохранено: " + options.output);

    for (const auto& [x, y] : options.queries) {
        if (x >= canvas.width() || y >= canvas.height()) {
            log.line("Пиксель (" + std::to_string(x) + ", " + std::to_string(y) + "): вне изображения");
            continue;
        }
        const Pixel& pixel = canvas.at(x, y);
        std::string text = "Пиксель (" + std::to_string(x) + ", " + std::to_string(y) + "): RGB(" +
                           std::to_string(pixel.color.r) + ", " + std::to_string(pixel.color.g) + ", " +
                           std::to_string(pixel.color.b) + ")";
        text += pixel.rectIndex == kNoRect
                    ? ", фон"
                    : ", прямоугольник №" + std::to_string(pixel.rectIndex + 1) + ", приоритет " +
                          std::to_string(pixel.priority);
        log.line(text);
    }

    const double totalMs = millisecondsSince(programStart);
    log.line("Конец работы программы: " + formatWallClock(std::chrono::system_clock::now()));
    log.line("Общее время работы: " + formatMs(totalMs));
    return exitCode;
}

}  // namespace compositor
