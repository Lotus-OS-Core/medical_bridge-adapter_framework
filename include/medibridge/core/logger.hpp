#pragma once

#include <string>
#include <memory>
#include <functional>

namespace medibridge {

enum class LogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error,
    Critical
};

/**
 * @brief Thread-safe logger with HIPAA-compliant options
 */
class Logger {
public:
    static Logger& instance();
    
    // Logging methods
    void trace(const std::string& msg);
    void debug(const std::string& msg);
    void info(const std::string& msg);
    void warn(const std::string& msg);
    void error(const std::string& msg);
    void critical(const std::string& msg);
    
    // Configuration
    void setLevel(LogLevel level);
    void setOutputFile(const std::string& filepath);
    void enableConsole(bool enable);
    
    // HIPAA compliance - anonymize patient data in logs
    void setAnonymizeMode(bool enable);
    
    // Custom handler
    using LogHandler = std::function<void(LogLevel, const std::string&)>;
    void setCustomHandler(LogHandler handler);
    
    // Audit log (separate from debug logs)
    void audit(const std::string& action, const std::string& user, 
               const std::string& resource, bool success);

private:
    Logger();
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

// Convenience macros
#define MB_LOG_TRACE(msg) medibridge::Logger::instance().trace(msg)
#define MB_LOG_DEBUG(msg) medibridge::Logger::instance().debug(msg)
#define MB_LOG_INFO(msg) medibridge::Logger::instance().info(msg)
#define MB_LOG_WARN(msg) medibridge::Logger::instance().warn(msg)
#define MB_LOG_ERROR(msg) medibridge::Logger::instance().error(msg)
#define MB_LOG_CRITICAL(msg) medibridge::Logger::instance().critical(msg)

} // namespace medibridge
