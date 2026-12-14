#include "text_encoding.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace dispatcher {

#ifdef _WIN32

namespace {

std::wstring toWide(unsigned codePage, const std::string& text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring result(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(codePage, 0, text.data(), static_cast<int>(text.size()), result.data(), size);
    return result;
}

}  // namespace

std::wstring utf8ToWide(const std::string& text) { return toWide(CP_UTF8, text); }

std::string wideToUtf8(const std::wstring& text) {
    if (text.empty()) return {};
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0,
                                         nullptr, nullptr);
    if (size <= 0) return {};
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), result.data(), size, nullptr,
                        nullptr);
    return result;
}

NativeString toNative(const std::string& utf8) { return utf8ToWide(utf8); }

std::vector<std::string> commandLineArguments(int, char*[]) {
    std::vector<std::string> result;
    int count = 0;
    LPWSTR* wide = CommandLineToArgvW(GetCommandLineW(), &count);
    if (wide == nullptr) return result;
    for (int i = 0; i < count; ++i) result.push_back(wideToUtf8(wide[i]));
    LocalFree(wide);
    return result;
}

std::string systemToUtf8(const std::string& text) { return wideToUtf8(toWide(CP_ACP, text)); }

std::filesystem::path pathFromUtf8(const std::string& utf8) { return std::filesystem::path(utf8ToWide(utf8)); }
std::string pathToUtf8(const std::filesystem::path& path) { return wideToUtf8(path.wstring()); }

ConsoleUtf8::ConsoleUtf8() {
    previousOutput_ = GetConsoleOutputCP();
    active_ = previousOutput_ != 0 && SetConsoleOutputCP(CP_UTF8) != 0;
}

ConsoleUtf8::~ConsoleUtf8() {
    if (active_) SetConsoleOutputCP(previousOutput_);
}

#else

NativeString toNative(const std::string& utf8) { return utf8; }

std::vector<std::string> commandLineArguments(int argc, char* argv[]) {
    return std::vector<std::string>(argv, argv + argc);
}

std::string systemToUtf8(const std::string& text) { return text; }

std::filesystem::path pathFromUtf8(const std::string& utf8) { return std::filesystem::path(utf8); }
std::string pathToUtf8(const std::filesystem::path& path) { return path.string(); }

ConsoleUtf8::ConsoleUtf8() = default;
ConsoleUtf8::~ConsoleUtf8() = default;

#endif

}  // namespace dispatcher
