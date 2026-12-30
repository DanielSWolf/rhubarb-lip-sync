#pragma once

#include <fmt/format.h>

#include "level.h"
#include "sink.h"
#include "tools/enum-converter.h"

namespace logging {

bool addSink(std::shared_ptr<Sink> sink);

bool removeSink(std::shared_ptr<Sink> sink);

void log(const Entry& entry);

void log(Level level, const std::string& message);

template <typename... Args>
void logFormat(Level level, fmt::format_string<Args...> format, Args&&... args) {
    log(level, fmt::vformat(format.get(), fmt::make_format_args(args...)));
}

#define LOG_WITH_LEVEL(levelName, levelEnum)                                               \
    inline void levelName(const std::string& message) {                                    \
        log(Level::levelEnum, message);                                                    \
    }                                                                                      \
    template <typename... Args>                                                            \
    void levelName##Format(fmt::format_string<Args...> format, Args&&... args) {           \
        log(Level::levelEnum, fmt::vformat(format.get(), fmt::make_format_args(args...))); \
    }

LOG_WITH_LEVEL(trace, Trace)
LOG_WITH_LEVEL(debug, Debug)
LOG_WITH_LEVEL(info, Info)
LOG_WITH_LEVEL(warn, Warn)
LOG_WITH_LEVEL(error, Error)
LOG_WITH_LEVEL(fatal, Fatal)
} // namespace logging
