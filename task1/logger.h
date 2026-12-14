#pragma once

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace compositor {

inline std::string formatWallClock(std::chrono::system_clock::time_point point) {
    const std::time_t time = std::chrono::system_clock::to_time_t(point);
    const auto millis =
        std::chrono::duration_cast<std::chrono::milliseconds>(point.time_since_epoch()).count() % 1000;
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &time);
#else
    localtime_r(&time, &local);
#endif
    std::ostringstream text;
    text << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '.' << std::setw(3) << std::setfill('0') << millis;
    return text.str();
}

// Журнал вызывается только из главного потока и только вне замеряемых участков,
// поэтому на время работы вычислительных потоков он не влияет.
class Logger {
public:
    explicit Logger(const std::string* filePath = nullptr) {
        if (filePath != nullptr) {
            file_ = std::make_unique<std::ofstream>(*filePath);
            if (!*file_) throw std::runtime_error("Не удалось открыть файл журнала: " + *filePath);
        }
    }

    void line(const std::string& text) {
        std::cout << text << '\n';
        if (file_) *file_ << text << '\n';
    }

private:
    std::unique_ptr<std::ofstream> file_;
};

}  // namespace compositor
