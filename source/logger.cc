#include "logger.h"
#include <iostream>
#include <memory>

std::mutex Logger::logMutex;
std::unique_ptr<LogFilterStrategy> Logger::filterStrategy = std::make_unique<AllLevelsFilter>();

// AllLevelsFilter implementation
bool AllLevelsFilter::shouldLog(LogLevel level) const {
    return level != LogLevel::OFF;
}

// SingleLevelFilter implementation
SingleLevelFilter::SingleLevelFilter(LogLevel level) : targetLevel(level) {}

bool SingleLevelFilter::shouldLog(LogLevel level) const {
    return level == targetLevel;
}

// MultipleLevelsFilter implementation
MultipleLevelsFilter::MultipleLevelsFilter(const std::set<LogLevel>& levels) : allowedLevels(levels) {}

bool MultipleLevelsFilter::shouldLog(LogLevel level) const {
    return allowedLevels.find(level) != allowedLevels.end();
}

// Logger implementation
void Logger::log(LogLevel level, const std::string& prefix, const std::string& msg, std::ostream& out) {
    if (filterStrategy && filterStrategy->shouldLog(level)) {
        std::lock_guard<std::mutex> lock(logMutex);
        out << prefix << msg << std::endl;
    }
}

void Logger::setAllLevels() {
    std::lock_guard<std::mutex> lock(logMutex);
    filterStrategy = std::make_unique<AllLevelsFilter>();
}

void Logger::setSingleLevel(LogLevel level) {
    std::lock_guard<std::mutex> lock(logMutex);
    filterStrategy = std::make_unique<SingleLevelFilter>(level);
}

void Logger::setMultipleLevels(const std::set<LogLevel>& levels) {
    std::lock_guard<std::mutex> lock(logMutex);
    filterStrategy = std::make_unique<MultipleLevelsFilter>(levels);
}

void Logger::debug(const std::string& msg) {
    log(LogLevel::DEBUG, "[DEBUG] ", msg, std::cout);
}

void Logger::info(const std::string& msg) {
    log(LogLevel::INFO, "[INFO] ", msg, std::cout);
}

void Logger::warn(const std::string& msg) {
    log(LogLevel::WARN, "[WARN] ", msg, std::cerr);
}

void Logger::error(const std::string& msg) {
    log(LogLevel::ERROR, "[ERROR] ", msg, std::cerr);
}
