#include "child_mode.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <thread>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif
namespace dispatcher {

namespace {

std::uint64_t parseNumber(const std::string& text, const std::string& key) {
    std::uint64_t value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        throw std::invalid_argument("Параметр " + key + " должен быть неотрицательным целым числом");
    }
    return value;
}

char patternByte(std::uint64_t index, bool upperCase) {
    if (index % 80 == 79) return '\n';
    return static_cast<char>((upperCase ? 'A' : 'a') + (index % 80) % 26);
}

}  // namespace

ChildOptions parseChildOptions(const std::vector<std::string>& args) {
    ChildOptions options;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& key = args[i];
        if (key == "--abort") {
            options.abort = true;
            continue;
        }
        if (i + 1 >= args.size()) throw std::invalid_argument("Не указано значение параметра " + key);
        const std::string& value = args[++i];
        if (key == "--out") options.out = value;
        else if (key == "--err") options.err = value;
        else if (key == "--sleep-ms") options.sleepMs = parseNumber(value, key);
        else if (key == "--exit-code") options.exitCode = static_cast<int>(parseNumber(value, key));
        else if (key == "--out-bytes") options.outBytes = parseNumber(value, key);
        else if (key == "--err-bytes") options.errBytes = parseNumber(value, key);
        else throw std::invalid_argument("Неизвестный параметр дочернего режима: " + key);
    }
    return options;
}

std::string makePattern(std::uint64_t bytes, bool upperCase) {
    std::string text(bytes, ' ');
    for (std::uint64_t i = 0; i < bytes; ++i) text[i] = patternByte(i, upperCase);
    return text;
}

int runChild(const ChildOptions& options) {
#ifdef _WIN32
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#endif

    if (options.sleepMs > 0) std::this_thread::sleep_for(std::chrono::milliseconds(options.sleepMs));

    // Большие объёмы пишутся порциями поочерёдно в оба потока: так проверяется, что приёмная
    // сторона читает оба канала одновременно (иначе была бы взаимоблокировка).
    constexpr std::uint64_t kChunk = 4096;
    std::uint64_t outDone = 0, errDone = 0;
    std::string chunk;
    auto emit = [&](std::FILE* stream, std::uint64_t& done, std::uint64_t total, bool upper) {
        if (done >= total) return;
        const std::uint64_t size = std::min(kChunk, total - done);
        chunk.resize(size);
        for (std::uint64_t i = 0; i < size; ++i) chunk[i] = patternByte(done + i, upper);
        std::fwrite(chunk.data(), 1, chunk.size(), stream);
        std::fflush(stream);
        done += size;
    };
    while (outDone < options.outBytes || errDone < options.errBytes) {
        emit(stdout, outDone, options.outBytes, false);
        emit(stderr, errDone, options.errBytes, true);
    }

    if (!options.out.empty()) {
        std::fputs(options.out.c_str(), stdout);
        std::fputc('\n', stdout);
        std::fflush(stdout);
    }
    if (!options.err.empty()) {
        std::fputs(options.err.c_str(), stderr);
        std::fputc('\n', stderr);
        std::fflush(stderr);
    }
    if (options.abort) std::abort();
    return options.exitCode;
}

}  // namespace dispatcher
