#pragma once
#include <string>
#include <mutex>
#include <set>
#include <memory>
#include <ostream>

enum class LogLevel {
    DEBUG = 0,
    INFO = 1,
    WARN = 2,
    ERROR = 3,
    OFF = 4
};

// Interface for log filtering strategy
class LogFilterStrategy {
public:
    virtual ~LogFilterStrategy() = default;
    virtual bool shouldLog(LogLevel level) const = 0;
};

// Concrete strategies for log filtering
class AllLevelsFilter : public LogFilterStrategy {
public:
    bool shouldLog(LogLevel level) const override;
};

class SingleLevelFilter : public LogFilterStrategy {
public:
    explicit SingleLevelFilter(LogLevel level);
    bool shouldLog(LogLevel level) const override;
private:
    LogLevel targetLevel;
};

class MultipleLevelsFilter : public LogFilterStrategy {
public:
    explicit MultipleLevelsFilter(const std::set<LogLevel>& levels);
    bool shouldLog(LogLevel level) const override;
private:
    std::set<LogLevel> allowedLevels;
};

class Logger {
private:
    static std::mutex logMutex;
    static std::unique_ptr<LogFilterStrategy> filterStrategy;

    static void log(LogLevel level, const std::string& prefix, const std::string& msg, std::ostream& out);

public:
    // Configuration methods
    static void setAllLevels();
    static void setSingleLevel(LogLevel level);
    static void setMultipleLevels(const std::set<LogLevel>& levels);
    
    // Logging methods
    static void debug(const std::string& msg);
    static void info(const std::string& msg);
    static void warn(const std::string& msg);
    static void error(const std::string& msg);
};
