#include "VoidLogger.h"


void NullLogger::log(const LogEvent&) {
    // Ничего не делает: логирование отключено
}

void NullLogger::setFormatter(std::unique_ptr<ILogFormatter>) {
    // Форматтер не требуется для NullLogger
}
