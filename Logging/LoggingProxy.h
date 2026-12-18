#pragma once

#include "ILogger.h"
#include <memory>
#include <string>

class LoggingProxy : public ILogger {
private:
    std::unique_ptr<ILogger> currentLogger_;
    std::string formatterType_;

public:
    LoggingProxy();
    LoggingProxy(std::unique_ptr<ILogger> initialLogger, std::string initialFormat = "text");

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;

    void setLogger(std::unique_ptr<ILogger> logger);
    void setLoggerFromString(const std::string& type, const std::string& filename = "");
    void setFormatterFromString(const std::string& type);

    const std::string& getFormatterType() const noexcept { return formatterType_; }
};
