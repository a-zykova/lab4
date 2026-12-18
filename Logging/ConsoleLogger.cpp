#include "ConsoleLogger.h"

#include <iostream>
#include <stdexcept>
#include <utility>

ConsoleLogger::ConsoleLogger(std::unique_ptr<ILogFormatter> formatter)
    : formatter_(std::move(formatter)) {}

void ConsoleLogger::log(const LogEvent& event) {
    if (!formatter_) {
        throw std::runtime_error("ConsoleLogger: formatter is not set");
    }
    std::cout << formatter_->format(event) << '\n';
}

void ConsoleLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("ConsoleLogger: formatter cannot be null");
    }
    formatter_ = std::move(formatter);
}
