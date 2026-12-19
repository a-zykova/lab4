#pragma once

#include <string>
#ifdef ERROR
#undef ERROR
#endif

enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    ALERT
};

std::string levelToString(LogLevel level);

struct LogEvent {
    std::string timestamp;
    LogLevel level;
    std::string source;
    std::string message;

    LogEvent(LogLevel lvl, std::string src, std::string msg);
    LogEvent(std::string ts, LogLevel lvl, std::string src, std::string msg);

    static std::string getCurrentTimestamp();
};
