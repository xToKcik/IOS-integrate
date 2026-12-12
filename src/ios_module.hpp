// C++20, iOS arm64 dylib: append-only file log
#pragma once
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <string>

inline void log_line(const char* fmt, ...) {
    static std::mutex mu;
    std::lock_guard lock(mu);

    static std::FILE* file = [] {
        const char* home = std::getenv("HOME");
        if (!home) return static_cast<std::FILE*>(nullptr);
        std::string path = std::string(home) + "/Documents/sampmobile_ios.log";
        return std::fopen(path.c_str(), "a");
    }();
    if (!file) return;

    char buf[1024];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    std::fprintf(file, "%s\n", buf);
    std::fflush(file);
}
