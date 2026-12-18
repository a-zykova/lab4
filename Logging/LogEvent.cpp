#include "LogEvent.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <utility>

std::string levelToString(LogLevel level) {
    switch (level) {
        case LogLevel::INFO:    return "INFO";
        case LogLevel::WARNING: return "WARNING";
        case LogLevel::ERROR:   return "ERROR";
        case LogLevel::ALERT:   return "ALERT";
    }
    return "UNKNOWN";
}

LogEvent::LogEvent(LogLevel lvl, std::string src, std::string msg)
    : timestamp(getCurrentTimestamp()),
      level(lvl),
      source(std::move(src)),
      message(std::move(msg)) {}

LogEvent::LogEvent(std::string ts, LogLevel lvl, std::string src, std::string msg)
    : timestamp(std::move(ts)),
      level(lvl),
      source(std::move(src)),
      message(std::move(msg)) {}

std::string LogEvent::getCurrentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
    std::tm localTm{};
#ifdef _WIN32
    localtime_s(&localTm, &nowTime);
#else
    localtime_r(&nowTime, &localTm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&localTm, "%Y-%m-%dT%H:%M:%S");
    return oss.str();
}
