#include "renderer.h"

#include <algorithm>
#include <chrono>
#include <exception>
#include <memory>
#include <stdexcept>
#include <thread>

namespace compositor {

std::string toString(Mode mode) {
    switch (mode) {
        case Mode::Sequential: return "seq";
        case Mode::Race: return "race";
        case Mode::Sync: return "sync";
    }
    return "?";
}

Mode parseMode(const std::string& text) {
    if (text == "seq") return Mode::Sequential;
    if (text == "race") return Mode::Race;
    if (text == "sync") return Mode::Sync;
    throw std::invalid_argument("Режим должен быть seq, race или sync, получено: " + text);
}

std::vector<std::pair<std::size_t, std::size_t>> partition(std::size_t count, std::size_t parts) {
    if (parts == 0) {
        throw std::invalid_argument("Число частей должно быть положительным");
    }
    parts = std::max<std::size_t>(1, std::min(parts, count));
    std::vector<std::pair<std::size_t, std::size_t>> result;
    result.reserve(parts);
    const std::size_t base = count / parts;
    const std::size_t extra = count % parts;
    std::size_t begin = 0;
    for (std::size_t i = 0; i < parts; ++i) {
        const std::size_t size = base + (i < extra ? 1 : 0);
        result.emplace_back(begin, begin + size);
        begin += size;
    }
    return result;
}

std::size_t defaultStripes(std::size_t height) {
    constexpr std::size_t kMaxStripes = 4096;
    return std::max<std::size_t>(1, std::min(height, kMaxStripes));
}

namespace {

using Clock = std::chrono::steady_clock;

struct WorkerJob {
    const std::vector<Rect>* rects = nullptr;
    Canvas* canvas = nullptr;
    RowLocker* locker = nullptr;
    ThreadReport report;
    std::exception_ptr error;
};

void runJob(WorkerJob& job) {
    const auto start = Clock::now();
    try {
        const std::size_t end = job.report.firstRect + job.report.rectCount;
        for (std::size_t i = job.report.firstRect; i < end; ++i) {
            job.report.stats += applyRect((*job.rects)[i], i, *job.canvas, *job.locker);
        }
    } catch (...) {
        // Исключение нельзя выпускать из потока: сохраняем и пробрасываем после join.
        job.error = std::current_exception();
    }
    job.report.milliseconds =
        std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// Гарантирует join всех потоков при любом выходе из функции (в том числе по исключению).
class ThreadJoiner {
public:
    explicit ThreadJoiner(std::vector<std::thread>& threads) : threads_(threads) {}
    ~ThreadJoiner() {
        for (std::thread& thread : threads_) {
            if (thread.joinable()) thread.join();
        }
    }
    ThreadJoiner(const ThreadJoiner&) = delete;
    ThreadJoiner& operator=(const ThreadJoiner&) = delete;

private:
    std::vector<std::thread>& threads_;
};

}  // namespace

RenderReport render(const std::vector<Rect>& rects, Canvas& canvas, const RenderOptions& options) {
    if (options.threads == 0) {
        throw std::invalid_argument("Число потоков должно быть положительным");
    }

    const std::size_t threadCount = options.mode == Mode::Sequential ? 1 : options.threads;
    const auto ranges = partition(rects.size(), threadCount);

    NoLocker noLocker;
    std::unique_ptr<StripedLocker> stripedLocker;
    RowLocker* locker = &noLocker;
    RenderReport report;
    if (options.mode == Mode::Sync) {
        const std::size_t stripes =
            options.stripes == 0 ? defaultStripes(canvas.height()) : options.stripes;
        stripedLocker = std::make_unique<StripedLocker>(stripes);
        locker = stripedLocker.get();
        report.stripes = stripes;
    }

    std::vector<WorkerJob> jobs(ranges.size());
    for (std::size_t i = 0; i < jobs.size(); ++i) {
        jobs[i].rects = &rects;
        jobs[i].canvas = &canvas;
        jobs[i].locker = locker;
        jobs[i].report.threadIndex = i;
        jobs[i].report.firstRect = ranges[i].first;
        jobs[i].report.rectCount = ranges[i].second - ranges[i].first;
    }

    if (options.mode == Mode::Sequential || jobs.size() == 1) {
        // Один поток выполняем в вызывающем: так режим seq не платит за создание потока.
        for (WorkerJob& job : jobs) runJob(job);
    } else {
        std::vector<std::thread> threads;
        threads.reserve(jobs.size());
        ThreadJoiner joiner(threads);
        for (WorkerJob& job : jobs) {
            threads.emplace_back(runJob, std::ref(job));
        }
        for (std::thread& thread : threads) thread.join();
    }

    for (WorkerJob& job : jobs) {
        if (job.error) std::rethrow_exception(job.error);
        report.total += job.report.stats;
        report.perThread.push_back(job.report);
    }
    report.threads = jobs.size();
    return report;
}

}  // namespace compositor
