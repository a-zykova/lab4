#include "Formatters.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace {
std::string formatReadableTimestamp(const std::string& isoTimestamp) {
    std::string result = isoTimestamp;
    std::replace(result.begin(), result.end(), 'T', ' ');
    return result;
}
} // namespace

std::string TextFormatter::format(const LogEvent& event) const {
    return "[" + formatReadableTimestamp(event.timestamp) + "] [" +
           levelToString(event.level) + "] [" + event.source + "] " + event.message;
}

std::string JsonFormatter::escapeJson(const std::string& input) {
    std::string out;
    out.reserve(input.size() + 8);
    for (unsigned char ch : input) {
        switch (ch) {
            case '\"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b";  break;
            case '\f': out += "\\f";  break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (ch < 0x20) {
                    char buf[7];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned int>(ch));
                    out += buf;
                } else {
                    out += static_cast<char>(ch);
                }
                break;
        }
    }
    return out;
}

std::string JsonFormatter::format(const LogEvent& event) const {
    return "{\"timestamp\": \"" + escapeJson(event.timestamp) +
           "\", \"level\": \"" + escapeJson(levelToString(event.level)) +
           "\", \"source\": \"" + escapeJson(event.source) +
           "\", \"message\": \"" + escapeJson(event.message) + "\"}";
}

std::string CsvFormatter::escapeCsv(const std::string& input) {
    bool needsQuotes = false;
    for (char ch : input) {
        if (ch == ';' || ch == '\"' || ch == '\n' || ch == '\r' || ch == '\\') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) {
        return input;
    }
    std::string out = "\"";
    for (char ch : input) {
        if (ch == '\"') {
            out += "\"\"";
        } else {
            out += ch;
        }
    }
    out += "\"";
    return out;
}

std::string CsvFormatter::format(const LogEvent& event) const {
    return escapeCsv(formatReadableTimestamp(event.timestamp)) + ";" +
           escapeCsv(levelToString(event.level)) + ";" +
           escapeCsv(event.source) + ";" +
           escapeCsv(event.message);
}

std::unique_ptr<ILogFormatter> FormatterFactory::createFormatter(const std::string& type) {
    if (type == "text") {
        return std::make_unique<TextFormatter>();
    }
    if (type == "json") {
        return std::make_unique<JsonFormatter>();
    }
    if (type == "csv") {
        return std::make_unique<CsvFormatter>();
    }
    throw std::invalid_argument("Unknown log format: " + type + " (expected: text, json, csv)");
}
