#pragma once

#include "ILogFormatter.h"
#include <memory>
#include <string>

class TextFormatter : public ILogFormatter {
public:
    std::string format(const LogEvent& event) const override;
};

class JsonFormatter : public ILogFormatter {
private:
    static std::string escapeJson(const std::string& input);

public:
    std::string format(const LogEvent& event) const override;
};

class CsvFormatter : public ILogFormatter {
private:
    static std::string escapeCsv(const std::string& input);

public:
    std::string format(const LogEvent& event) const override;
};

class FormatterFactory {
public:
    static std::unique_ptr<ILogFormatter> createFormatter(const std::string& type);
};
