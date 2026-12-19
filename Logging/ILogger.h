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
