#include "process_support.h"

#include <cstdlib>
#include <vector>
#include <filesystem>
#include <sstream>

#ifndef _WIN32
#include <sys/wait.h>
#endif

namespace dispatcher {

namespace fs = std::filesystem;

const char* toString(ProcessStatus status) {
    switch (status) {
        case ProcessStatus::Succeeded: return "успех";
        case ProcessStatus::NonZeroExit: return "ненулевой код завершения";
        case ProcessStatus::Signaled: return "завершён сигналом";
        case ProcessStatus::LaunchFailed: return "ошибка запуска";
        case ProcessStatus::WaitFailed: return "ошибка ожидания завершения";
    }
    return "?";
}

void appendLimited(StreamData& stream, const char* data, std::size_t size, std::size_t limit) {
    stream.totalBytes += size;
    if (stream.text.size() >= limit) {
        if (size > 0) stream.truncated = true;
        return;
    }
    const std::size_t room = limit - stream.text.size();
    const std::size_t take = size < room ? size : room;
    stream.text.append(data, take);
    if (take < size) stream.truncated = true;
}

std::vector<NativeString> toNativeArguments(const std::vector<std::string>& arguments) {
    std::vector<NativeString> result;
    result.reserve(arguments.size());
    for (const std::string& argument : arguments) result.push_back(toNative(argument));
    return result;
}

std::string resolveExecutable(const std::string& name) {
    if (name.empty() || name.find_first_of("/\\") != std::string::npos) return name;
    const char* path = std::getenv("PATH");
    if (path == nullptr) return name;
#ifdef _WIN32
    const char separator = ';';
    const std::vector<std::string> suffixes = {"", ".exe", ".com", ".bat", ".cmd"};
#else
    const char separator = ':';
    const std::vector<std::string> suffixes = {""};
#endif
    std::istringstream stream(systemToUtf8(path));
    std::string directory;
    while (std::getline(stream, directory, separator)) {
        if (directory.empty()) continue;
        for (const std::string& suffix : suffixes) {
            std::error_code error;
            const fs::path candidate = pathFromUtf8(directory) / pathFromUtf8(name + suffix);
            if (fs::is_regular_file(candidate, error)) return pathToUtf8(candidate);
        }
    }
    return name;
}

void decodeExit(int nativeStatus, int& exitCode, int& signal) {
    exitCode = nativeStatus;
    signal = 0;
#ifndef _WIN32
    if (WIFEXITED(nativeStatus)) {
        exitCode = WEXITSTATUS(nativeStatus);
    } else if (WIFSIGNALED(nativeStatus)) {
        exitCode = -1;
        signal = WTERMSIG(nativeStatus);
    }
#endif
}

void applyExitStatus(ProcessResult& result, int nativeStatus) {
    decodeExit(nativeStatus, result.exitCode, result.signal);
    if (result.signal != 0) {
        result.status = ProcessStatus::Signaled;
    } else {
        result.status = result.exitCode == 0 ? ProcessStatus::Succeeded : ProcessStatus::NonZeroExit;
    }
}

}  // namespace dispatcher
