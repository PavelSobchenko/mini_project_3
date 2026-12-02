#include <stdio.h>
#include <stdarg.h>
#include "logger.h"

#define LOG_BUF_SIZE 128

#define LOG_COLOR_RED    "\033[0;31m"
#define LOG_COLOR_GREEN  "\033[0;32m"
#define LOG_COLOR_YELLOW "\033[0;33m"
#define LOG_COLOR_RESET  "\033[0m"

static void logV(const Logger *logger, esp_log_level_t level, const char *fmt, va_list args) {
    char buf[LOG_BUF_SIZE];
    vsnprintf(buf, sizeof(buf), fmt, args);

    const char *color;
    char letter;
    switch (level) {
        case ESP_LOG_ERROR: color = LOG_COLOR_RED;    letter = 'E'; break;
        case ESP_LOG_WARN:  color = LOG_COLOR_YELLOW; letter = 'W'; break;
        default:            color = LOG_COLOR_GREEN;  letter = 'I'; break;
    }

    esp_log_write(level, logger->tag, "%s%c (%lu) %s: %s" LOG_COLOR_RESET "\n",
                  color, letter, (unsigned long)esp_log_timestamp(), logger->tag, buf);
}

void logInfo(const Logger *logger, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    logV(logger, ESP_LOG_INFO, fmt, args);
    va_end(args);
}
void logWarning(const Logger *logger, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    logV(logger, ESP_LOG_WARN, fmt, args);
    va_end(args);
}
void logError(const Logger *logger, const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    logV(logger, ESP_LOG_ERROR, fmt, args);
    va_end(args);
}