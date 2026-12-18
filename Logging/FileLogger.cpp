#include "FileLogger.h"

#include <stdexcept>
#include <utility>

FileLogger::FileLogger(const std::string& filename, std::unique_ptr<ILogFormatter> formatter)
    : file_(filename, std::ios::app), formatter_(std::move(formatter)) {
    if (filename.empty()) {
        throw std::invalid_argument("FileLogger: filename cannot be empty");
    }
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: failed to open file '" + filename + "'");
    }
}

void FileLogger::log(const LogEvent& event) {
    if (!formatter_) {
        throw std::runtime_error("FileLogger: formatter is not set");
    }
    if (!file_.is_open()) {
        throw std::runtime_error("FileLogger: file stream is not open");
    }
    file_ << formatter_->format(event) << '\n';
    file_.flush();
    if (!file_) {
        throw std::runtime_error("FileLogger: failed to write or flush log entry");
    }
}

void FileLogger::setFormatter(std::unique_ptr<ILogFormatter> formatter) {
    if (!formatter) {
        throw std::invalid_argument("FileLogger: formatter cannot be null");
    }
    formatter_ = std::move(formatter);
}
