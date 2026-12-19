#include "LoggingProxy.h"
#include "ConsoleLogger.h"
#include "FileLogger.h"
#include "Formatters.h"
#include "VoidLogger.h"

#include <iostream>
#include <stdexcept>
#include <utility>

LoggingProxy::LoggingProxy()
    : currentLogger_(std::make_unique<ConsoleLogger>(FormatterFactory::createFormatter("text"))),
      formatterType_("text") {}

LoggingProxy::LoggingProxy(std::unique_ptr<ILogger> initialLogger, std::string initialFormat)
    : formatterType_(std::move(initialFormat)) {
    if (!initialLogger) {
        throw std::invalid_argument("LoggingProxy: initialLogger cannot be null");
    }
    auto formatter = FormatterFactory::createFormatter(formatterType_);
    initialLogger->setFormatter(std::move(formatter));
    currentLogger_ = std::move(initialLogger);
}

void LoggingProxy::log(const LogEvent& event) {
    if (!currentLogger_) {
        std::cerr << "[LoggingProxy Fallback] No active logger configured.\n";
        return;
    }
    try {
        currentLogger_->log(event);
    } catch (const std::exception& ex) {
        std::cerr << "[LoggingProxy Fallback] Logging failed: " << ex.what() << '\n';
    }
}

void LoggingProxy::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("LoggingProxy: formatter cannot be null");
    }
    if (currentLogger_) {
        currentLogger_->setFormatter(std::move(formatter));
    }
}

void LoggingProxy::setLogger(std::unique_ptr<ILogger> logger) {
    if (!logger) {
        throw std::invalid_argument("LoggingProxy: logger cannot be null");
    }
    auto formatter = FormatterFactory::createFormatter(formatterType_);
    logger->setFormatter(std::move(formatter));
    currentLogger_ = std::move(logger);
}

void LoggingProxy::setLoggerFromString(const std::string& type, const std::string& filename) {
    std::unique_ptr<ILogger> nextLogger;
    if (type == "console") {
        nextLogger = std::make_unique<ConsoleLogger>();
    } else if (type == "file") {
        if (filename.empty()) {
            throw std::invalid_argument("set_logger file requires a filename");
        }
        nextLogger = std::make_unique<FileLogger>(filename);
    } else if (type == "null") {
        nextLogger = std::make_unique<NullLogger>();
    } else {
        throw std::invalid_argument("Unknown logger type: " + type + " (expected: console, file, null)");
    }

    auto formatter = FormatterFactory::createFormatter(formatterType_);
    nextLogger->setFormatter(std::move(formatter));
    currentLogger_ = std::move(nextLogger);
}

void LoggingProxy::setFormatterFromString(const std::string& type) {
    auto formatter = FormatterFactory::createFormatter(type);
    if (currentLogger_) {
        currentLogger_->setFormatter(std::move(formatter));
    }
    formatterType_ = type;
}
