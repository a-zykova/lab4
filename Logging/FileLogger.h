#pragma once

#include "ILogger.h"
#include <fstream>
#include <memory>
#include <string>

class FileLogger : public ILogger {
private:
    std::ofstream file_;
    std::unique_ptr<ILogFormatter> formatter_;

public:
    explicit FileLogger(const std::string& filename, std::unique_ptr<ILogFormatter> formatter = nullptr);
    ~FileLogger() override = default; // RAII: std::ofstream автоматически закроет файл

    // Запрет копирования, чтобы исключить двойное владение файловым потоком
    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;

    FileLogger(FileLogger&&) noexcept = default;
    FileLogger& operator=(FileLogger&&) noexcept = default;

    void log(const LogEvent& event) override;
    void setFormatter(std::unique_ptr<ILogFormatter> formatter) override;
};
