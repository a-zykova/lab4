#pragma once

#include "ILogger.h"

class NullLogger : public ILogger {
public:
    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};
