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

#include "ILogFormatter.h"
#include "LogEvent.h"
#include <memory>

class ILogger {
public:
    virtual ~ILogger() = default;
    virtual void log(const LogEvent& event) = 0;
    virtual void setFormatter(std::unique_ptr<ILogFormatter> formatter) = 0;
};
