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

#pragma once

#include "LogEvent.h"
#include <string>

class ILogFormatter {
public:
    virtual ~ILogFormatter() = default;
    virtual std::string format(const LogEvent& event) const = 0;
};
