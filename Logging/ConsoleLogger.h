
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
