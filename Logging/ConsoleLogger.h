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

#include "ILogger.h"
#include <memory>

class ConsoleLogger : public ILogger {
private:
    std::unique_ptr<ILogFormatter> formatter_;

public:
    explicit ConsoleLogger(std::unique_ptr<ILogFormatter> formatter = nullptr);
    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};
