#include "test_framework.h"

#include "analysis.h"
#include "application.h"
#include "ppm.h"
#include "rect_io.h"
#include "renderer.h"

#include <cstdio>
#include <fstream>
#include <sstream>

using namespace compositor;

namespace {

Rect makeRect(std::int64_t x, std::int64_t y, std::int64_t w, std::int64_t h, Color color,
              std::int64_t priority) {
    Rect rect;
    rect.x = x;
    rect.y = y;
    rect.width = w;
    rect.height = h;
    rect.color = color;
    rect.priority = priority;
    return rect;
}

const Color kRed{255, 0, 0};
const Color kGreen{0, 255, 0};
const Color kBlue{0, 0, 255};
const Color kBackground{10, 20, 30};

}  // namespace

// ---------- clipSpan ----------

TEST(clipSpan_inside) {
    const auto span = clipSpan(2, 3, 10);
    CHECK(span.has_value());
    CHECK_EQ(span->begin, 2u);
    CHECK_EQ(span->end, 5u);
}

TEST(clipSpan_partially_outside_left_and_right) {
    const auto left = clipSpan(-3, 5, 10);
    CHECK(left.has_value());
    CHECK_EQ(left->begin, 0u);
    CHECK_EQ(left->end, 2u);
    const auto right = clipSpan(8, 5, 10);
    CHECK(right.has_value());
    CHECK_EQ(right->begin, 8u);
    CHECK_EQ(right->end, 10u);
}

TEST(clipSpan_fully_outside) {
    CHECK(!clipSpan(-5, 5, 10).has_value());   // [-5, 0) — последняя клетка -1
    CHECK(!clipSpan(10, 3, 10).has_value());
    CHECK(!clipSpan(100, 3, 10).has_value());
    CHECK(!clipSpan(-100, 3, 10).has_value());
}

TEST(clipSpan_covers_whole_image) {
    const auto span = clipSpan(-5, 100, 10);
    CHECK(span.has_value());
    CHECK_EQ(span->begin, 0u);
    CHECK_EQ(span->end, 10u);
}

TEST(clipSpan_extreme_values_do_not_overflow) {
    const auto huge = clipSpan(5, INT64_MAX, 10);
    CHECK(huge.has_value());
    CHECK_EQ(huge->begin, 5u);
    CHECK_EQ(huge->end, 10u);
    const auto minStart = clipSpan(INT64_MIN, INT64_MAX, 10);
    CHECK(!minStart.has_value());  // [INT64_MIN, -1) целиком левее нуля
    const auto maxStart = clipSpan(INT64_MAX, INT64_MAX, 10);
    CHECK(!maxStart.has_value());
    const auto reachesZero = clipSpan(-1, INT64_MAX, 10);
    CHECK(reachesZero.has_value());
    CHECK_EQ(reachesZero->end, 10u);
}

TEST(clipSpan_rejects_empty_length) {
    CHECK(!clipSpan(0, 0, 10).has_value());
    CHECK(!clipSpan(0, -4, 10).has_value());
}

// ---------- Canvas ----------

TEST(canvas_starts_with_background) {
    Canvas canvas(3, 2, kBackground);
    for (std::size_t y = 0; y < 2; ++y) {
        for (std::size_t x = 0; x < 3; ++x) {
            CHECK(canvas.at(x, y).color == kBackground);
            CHECK_EQ(canvas.at(x, y).rectIndex, kNoRect);
        }
    }
}

TEST(canvas_rejects_bad_size_and_out_of_range_access) {
    CHECK_THROWS(Canvas(0, 5, kBackground));
    CHECK_THROWS(Canvas(5, 0, kBackground));
    CHECK_THROWS(Canvas(SIZE_MAX, 2, kBackground));
    Canvas canvas(2, 2, kBackground);
    CHECK_THROWS(canvas.at(2, 0));
    CHECK_THROWS(canvas.at(0, 2));
}

// ---------- Правила наложения ----------

TEST(higher_priority_wins_regardless_of_order) {
    Canvas first(4, 4, kBackground);
    render({makeRect(0, 0, 4, 4, kRed, 1), makeRect(1, 1, 2, 2, kGreen, 5)}, first, {});
    Canvas second(4, 4, kBackground);
    render({makeRect(1, 1, 2, 2, kGreen, 5), makeRect(0, 0, 4, 4, kRed, 1)}, second, {});
    CHECK(first.at(1, 1).color == kGreen);
    CHECK(second.at(1, 1).color == kGreen);
    CHECK(first.at(0, 0).color == kRed);
    CHECK(second.at(3, 3).color == kRed);
}

TEST(equal_priority_later_rect_wins) {
    Canvas canvas(2, 2, kBackground);
    render({makeRect(0, 0, 2, 2, kRed, 3), makeRect(0, 0, 2, 2, kBlue, 3)}, canvas, {});
    CHECK(canvas.at(0, 0).color == kBlue);
    CHECK_EQ(canvas.at(0, 0).rectIndex, 1u);
}

TEST(negative_priorities_still_beat_background) {
    Canvas canvas(2, 1, kBackground);
    render({makeRect(0, 0, 1, 1, kRed, -100)}, canvas, {});
    CHECK(canvas.at(0, 0).color == kRed);
    CHECK(canvas.at(1, 0).color == kBackground);
}

TEST(uncovered_pixels_keep_background) {
    Canvas canvas(5, 5, kBackground);
    render({makeRect(1, 1, 1, 1, kRed, 0)}, canvas, {});
    CHECK(canvas.at(0, 0).color == kBackground);
    CHECK(canvas.at(2, 2).color == kBackground);
    CHECK(canvas.at(1, 1).color == kRed);
}

TEST(rect_boundaries_are_half_open) {
    Canvas canvas(6, 6, kBackground);
    render({makeRect(1, 2, 3, 2, kRed, 0)}, canvas, {});
    CHECK(canvas.at(1, 2).color == kRed);
    CHECK(canvas.at(3, 3).color == kRed);
    CHECK(canvas.at(4, 3).color == kBackground);  // x0 + width — уже вне
    CHECK(canvas.at(3, 4).color == kBackground);  // y0 + height — уже вне
    CHECK(canvas.at(0, 2).color == kBackground);
}

TEST(rects_outside_or_partially_outside_are_clipped) {
    Canvas canvas(4, 4, kBackground);
    const std::vector<Rect> rects = {
        makeRect(-2, -2, 4, 4, kRed, 0),        // левый верхний угол торчит наружу
        makeRect(3, 3, 10, 10, kGreen, 0),      // правый нижний
        makeRect(100, 100, 5, 5, kBlue, 9),     // целиком вне
        makeRect(-50, -50, 10, 10, kBlue, 9),   // целиком вне слева-сверху
        makeRect(-10, -10, INT64_MAX, INT64_MAX, kBlue, -1)};  // огромный, перекрывает всё, но слабый
    render(rects, canvas, {});
    CHECK(canvas.at(0, 0).color == kRed);
    CHECK(canvas.at(1, 1).color == kRed);
    CHECK(canvas.at(2, 2).color == kBlue);
    CHECK(canvas.at(3, 3).color == kGreen);
    CHECK_EQ(countInconsistent(canvas, rects), 0u);
}

TEST(pixel_metadata_matches_chosen_rect) {
    Canvas canvas(3, 3, kBackground);
    render({makeRect(0, 0, 3, 3, kRed, 1), makeRect(0, 0, 2, 2, kGreen, 2)}, canvas, {});
    const Pixel& pixel = canvas.at(1, 1);
    CHECK(pixel.color == kGreen);
    CHECK_EQ(pixel.priority, 2);
    CHECK_EQ(pixel.rectIndex, 1u);
}

// ---------- Разбиение на потоки ----------

TEST(partition_is_exact_and_balanced) {
    const auto parts = partition(10, 3);
    CHECK_EQ(parts.size(), 3u);
    CHECK_EQ(parts[0].first, 0u);
    CHECK_EQ(parts[0].second, 4u);
    CHECK_EQ(parts[1].second, 7u);
    CHECK_EQ(parts[2].second, 10u);
}

TEST(partition_has_no_empty_parts_when_threads_exceed_items) {
    const auto parts = partition(2, 8);
    CHECK_EQ(parts.size(), 2u);
    for (const auto& part : parts) CHECK(part.second > part.first);
}

TEST(partition_of_empty_range_is_single_empty_part) {
    const auto parts = partition(0, 4);
    CHECK_EQ(parts.size(), 1u);
    CHECK_EQ(parts[0].first, parts[0].second);
}

TEST(partition_rejects_zero_parts) { CHECK_THROWS(partition(5, 0)); }

// ---------- Эталон и воспроизводимость ----------

TEST(sequential_matches_bruteforce_reference) {
    GeneratorOptions generator;
    generator.count = 60;
    generator.canvasWidth = 40;
    generator.canvasHeight = 30;
    generator.seed = 7;
    const auto rects = generateRects(generator);
    Canvas canvas(40, 30, kBackground);
    render(rects, canvas, {});
    for (std::size_t y = 0; y < 30; ++y) {
        for (std::size_t x = 0; x < 40; ++x) {
            CHECK(canvas.at(x, y) == referencePixel(rects, x, y, kBackground));
        }
    }
}

TEST(sync_mode_equals_sequential_for_any_thread_count_and_stripes) {
    GeneratorOptions generator;
    generator.count = 400;
    generator.canvasWidth = 120;
    generator.canvasHeight = 90;
    generator.seed = 42;
    const auto rects = generateRects(generator);

    Canvas reference(120, 90, kBackground);
    render(rects, reference, {});

    for (std::size_t threads : {1u, 2u, 3u, 8u, 64u, 1000u}) {
        for (std::size_t stripes : {0u, 1u, 7u, 90u}) {
            Canvas canvas(120, 90, kBackground);
            RenderOptions options;
            options.mode = Mode::Sync;
            options.threads = threads;
            options.stripes = stripes;
            const RenderReport report = render(rects, canvas, options);
            CHECK_EQ(countDifferences(canvas, reference), 0u);
            CHECK_EQ(countInconsistent(canvas, rects), 0u);
            CHECK(report.threads <= rects.size());
        }
    }
}

TEST(sync_mode_is_reproducible_between_runs) {
    GeneratorOptions generator;
    generator.count = 300;
    generator.canvasWidth = 100;
    generator.canvasHeight = 100;
    generator.seed = 5;
    const auto rects = generateRects(generator);
    RenderOptions options;
    options.mode = Mode::Sync;
    options.threads = 4;
    Canvas first(100, 100, kBackground);
    Canvas second(100, 100, kBackground);
    render(rects, first, options);
    render(rects, second, options);
    CHECK_EQ(imageChecksum(first), imageChecksum(second));
}

TEST(race_mode_with_one_thread_is_still_correct) {
    GeneratorOptions generator;
    generator.count = 50;
    generator.canvasWidth = 30;
    generator.canvasHeight = 30;
    const auto rects = generateRects(generator);
    Canvas reference(30, 30, kBackground);
    render(rects, reference, {});
    Canvas canvas(30, 30, kBackground);
    RenderOptions options;
    options.mode = Mode::Race;
    options.threads = 1;
    render(rects, canvas, options);
    CHECK_EQ(countDifferences(canvas, reference), 0u);
}

TEST(race_mode_processes_every_rect_exactly_once) {
    GeneratorOptions generator;
    generator.count = 100;
    generator.canvasWidth = 20;
    generator.canvasHeight = 20;
    const auto rects = generateRects(generator);
    Canvas canvas(20, 20, kBackground);
    RenderOptions options;
    options.mode = Mode::Race;
    options.threads = 4;
    const RenderReport report = render(rects, canvas, options);
    std::size_t handled = 0;
    for (const auto& thread : report.perThread) handled += thread.rectCount;
    CHECK_EQ(handled, rects.size());
}

TEST(render_without_rects_leaves_background) {
    Canvas canvas(3, 3, kBackground);
    RenderOptions options;
    options.mode = Mode::Sync;
    options.threads = 4;
    render({}, canvas, options);
    CHECK_EQ(countInconsistent(canvas, {}), 0u);
    CHECK(canvas.at(2, 2).color == kBackground);
}

TEST(zero_threads_is_rejected) {
    Canvas canvas(2, 2, kBackground);
    RenderOptions options;
    options.threads = 0;
    CHECK_THROWS(render({}, canvas, options));
}

// ---------- Анализ ----------

TEST(inconsistency_detector_notices_mixed_pixel) {
    // Пиксель «склеен»: цвет первого прямоугольника, метаданные второго.
    const std::vector<Rect> rects = {makeRect(0, 0, 1, 1, kRed, 1), makeRect(0, 0, 1, 1, kGreen, 2)};
    Canvas canvas(1, 1, kBackground);
    render(rects, canvas, {});
    CHECK_EQ(countInconsistent(canvas, rects), 0u);
    canvas.row(0)[0].color = kRed;  // цвет первого, а индекс/приоритет остались от второго
    CHECK_EQ(countInconsistent(canvas, rects), 1u);
}

TEST(checksum_changes_with_image) {
    Canvas first(2, 2, kBackground);
    Canvas second(2, 2, kBackground);
    CHECK_EQ(imageChecksum(first), imageChecksum(second));
    render({makeRect(0, 0, 1, 1, kRed, 0)}, second, {});
    CHECK(imageChecksum(first) != imageChecksum(second));
}

TEST(count_differences_requires_equal_sizes) {
    Canvas a(2, 2, kBackground);
    Canvas b(3, 2, kBackground);
    CHECK_THROWS(countDifferences(a, b));
}

// ---------- Ввод-вывод ----------

TEST(readRects_parses_values_comments_and_blank_lines) {
    std::istringstream input(
        "# комментарий\n"
        "\n"
        "  1 2 3 4 255 0 7 9   # хвост\n"
        "-5 -6 10 10 0 0 0 -1\n");
    const auto rects = readRects(input);
    CHECK_EQ(rects.size(), 2u);
    CHECK_EQ(rects[0].x, 1);
    CHECK_EQ(rects[0].height, 4);
    CHECK(rects[0].color == (Color{255, 0, 7}));
    CHECK_EQ(rects[0].priority, 9);
    CHECK_EQ(rects[1].x, -5);
    CHECK_EQ(rects[1].priority, -1);
}

TEST(readRects_reports_errors_with_line_number) {
    std::istringstream missing("1 2 3\n");
    CHECK_THROWS(readRects(missing));
    std::istringstream badWidth("0 0 0 5 1 1 1 0\n");
    CHECK_THROWS(readRects(badWidth));
    std::istringstream badColor("0 0 1 1 256 0 0 0\n");
    CHECK_THROWS(readRects(badColor));
    std::istringstream badNumber("0 0 1 1 1 1 1 abc\n");
    CHECK_THROWS(readRects(badNumber));
    std::istringstream trailing("0 0 1 1 1 1 1 5x\n");
    CHECK_THROWS(readRects(trailing));
    std::istringstream second("0 0 1 1 1 1 1 0\n0 0 1 1 1 1 1\n");
    try {
        readRects(second);
        CHECK(false);
    } catch (const ParseError& error) {
        CHECK(std::string(error.what()).find("Строка 2") != std::string::npos);
    }
}

TEST(generator_is_deterministic_and_seed_dependent) {
    GeneratorOptions options;
    options.count = 20;
    options.canvasWidth = 50;
    options.canvasHeight = 50;
    options.seed = 3;
    const auto a = generateRects(options);
    const auto b = generateRects(options);
    options.seed = 4;
    const auto c = generateRects(options);
    CHECK_EQ(a.size(), 20u);
    bool same = true, different = false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        same = same && a[i].x == b[i].x && a[i].y == b[i].y && a[i].color == b[i].color;
        different = different || a[i].x != c[i].x || a[i].y != c[i].y;
    }
    CHECK(same);
    CHECK(different);
    for (const Rect& rect : a) CHECK(rect.width > 0 && rect.height > 0);
}

TEST(ppm_has_correct_header_and_pixels) {
    Canvas canvas(2, 1, kBackground);
    render({makeRect(1, 0, 1, 1, Color{1, 2, 3}, 0)}, canvas, {});
    std::ostringstream out;
    writePpm(canvas, out);
    const std::string data = out.str();
    const std::string header = "P6\n2 1\n255\n";
    CHECK_EQ(data.substr(0, header.size()), header);
    CHECK_EQ(data.size(), header.size() + 6);
    CHECK_EQ(static_cast<unsigned char>(data[header.size() + 0]), 10);
    CHECK_EQ(static_cast<unsigned char>(data[header.size() + 3]), 1);
    CHECK_EQ(static_cast<unsigned char>(data[header.size() + 5]), 3);
}

// ---------- Параметры ----------

TEST(options_parse_full_command_line) {
    const Options options = parseOptions({"--mode", "sync", "--threads", "3", "--width", "10", "--height=20",
                                          "--background", "1,2,3", "--generate", "5", "--seed", "9",
                                          "--output", "out.ppm", "--query", "1,2", "--verify"});
    CHECK(options.render.mode == Mode::Sync);
    CHECK_EQ(options.render.threads, 3u);
    CHECK_EQ(options.width, 10u);
    CHECK_EQ(options.height, 20u);
    CHECK(options.background == (Color{1, 2, 3}));
    CHECK(options.generateCount.has_value());
    CHECK_EQ(options.seed, 9u);
    CHECK_EQ(options.queries.size(), 1u);
    CHECK(options.verify);
}

TEST(options_reject_invalid_input) {
    CHECK_THROWS(parseOptions({"--width", "10", "--height", "10", "--generate", "1"}));  // нет --output
    CHECK_THROWS(parseOptions({"--mode", "fast", "--width", "1", "--height", "1", "--generate", "1", "--output", "a"}));
    CHECK_THROWS(parseOptions({"--threads", "0", "--width", "1", "--height", "1", "--generate", "1", "--output", "a"}));
    CHECK_THROWS(parseOptions({"--width", "-1", "--height", "1", "--generate", "1", "--output", "a"}));
    CHECK_THROWS(parseOptions({"--width", "1", "--height", "1", "--generate", "1", "--output", "a", "--background", "1,2,300"}));
    CHECK_THROWS(parseOptions({"--width", "1", "--height", "1", "--generate", "1", "--output", "a", "--bogus", "1"}));
    CHECK_THROWS(parseOptions({"--width"}));
    CHECK_THROWS(parseOptions({"width", "1"}));
}

TEST(options_can_be_read_from_config_file) {
    const std::string path = "compositor_test.cfg";
    {
        std::ofstream file(path);
        file << "# конфигурация\nmode = race\nthreads=2\nwidth=8\nheight=9\ngenerate=4\noutput=x.ppm\n";
    }
    const Options options = parseOptions({"--config", path, "--threads", "5"});  // CLI перекрывает файл
    std::remove(path.c_str());
    CHECK(options.render.mode == Mode::Race);
    CHECK_EQ(options.render.threads, 5u);
    CHECK_EQ(options.width, 8u);
}

// ---------- Сквозной сценарий ----------

TEST(application_end_to_end_writes_ppm_and_verifies) {
    Options options = parseOptions({"--mode", "sync", "--threads", "3", "--width", "30", "--height", "20",
                                    "--generate", "40", "--seed", "11", "--output", "e2e_test.ppm",
                                    "--query", "3,4", "--query", "99,99", "--verify"});
    Logger logger;
    const int code = runApplication(options, logger);
    CHECK_EQ(code, 0);
    std::ifstream image("e2e_test.ppm", std::ios::binary);
    CHECK(static_cast<bool>(image));
    std::string magic;
    image >> magic;
    CHECK_EQ(magic, std::string("P6"));
    image.close();
    std::remove("e2e_test.ppm");
}

TEST_MAIN()
