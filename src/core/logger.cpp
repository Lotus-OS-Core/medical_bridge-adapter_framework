#include "medibridge/core/logger.hpp"
#include <iostream>
#include <fstream>
#include <mutex>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <regex>

namespace medibridge {

struct Logger::Impl {
    LogLevel level = LogLevel::Info;
    bool console_enabled = true;
    bool anonymize = false;
    std::string output_file;
    std::ofstream file_stream;
    std::mutex mutex;
    LogHandler custom_handler;
    
    std::string timestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        std::stringstream ss;
        ss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return ss.str();
    }
    
    std::string levelToString(LogLevel lvl) {
        switch (lvl) {
            case LogLevel::Trace: return "TRACE";
            case LogLevel::Debug: return "DEBUG";
            case LogLevel::Info: return "INFO";
            case LogLevel::Warn: return "WARN";
            case LogLevel::Error: return "ERROR";
            case LogLevel::Critical: return "CRITICAL";
            default: return "UNKNOWN";
        }
    }
    
    std::string anonymizePatientData(const std::string& msg) {
        if (!anonymize) return msg;
        // Basic anonymization - replace patient name patterns
        std::regex name_pattern(R"(Patient(?:Name)?:\s*\S+)");
        return std::regex_replace(msg, name_pattern, "PatientName: [REDACTED]");
    }
    
    void log(LogLevel lvl, const std::string& msg) {
        if (lvl < level) return;
        
        std::lock_guard<std::mutex> lock(mutex);
        
        std::string formatted = "[" + timestamp() + "] [" + 
                               levelToString(lvl) + "] " + 
                               anonymizePatientData(msg);
        
        if (console_enabled) {
            std::cout << formatted << std::endl;
        }
        
        if (file_stream.is_open()) {
            file_stream << formatted << std::endl;
        }
        
        if (custom_handler) {
            custom_handler(lvl, msg);
        }
    }
};

Logger& Logger::instance() {
    static Logger inst;
    return inst;
}

Logger::Logger() : pImpl(std::make_unique<Impl>()) {}
Logger::~Logger() = default;

void Logger::trace(const std::string& msg) { pImpl->log(LogLevel::Trace, msg); }
void Logger::debug(const std::string& msg) { pImpl->log(LogLevel::Debug, msg); }
void Logger::info(const std::string& msg) { pImpl->log(LogLevel::Info, msg); }
void Logger::warn(const std::string& msg) { pImpl->log(LogLevel::Warn, msg); }
void Logger::error(const std::string& msg) { pImpl->log(LogLevel::Error, msg); }
void Logger::critical(const std::string& msg) { pImpl->log(LogLevel::Critical, msg); }

void Logger::setLevel(LogLevel level) { pImpl->level = level; }
void Logger::enableConsole(bool enable) { pImpl->console_enabled = enable; }
void Logger::setAnonymizeMode(bool enable) { pImpl->anonymize = enable; }

void Logger::setOutputFile(const std::string& filepath) {
    std::lock_guard<std::mutex> lock(pImpl->mutex);
    if (pImpl->file_stream.is_open()) {
        pImpl->file_stream.close();
    }
    pImpl->file_stream.open(filepath, std::ios::app);
}

void Logger::setCustomHandler(LogHandler handler) {
    pImpl->custom_handler = std::move(handler);
}

void Logger::audit(const std::string& action, const std::string& user,
                   const std::string& resource, bool success) {
    std::string msg = "AUDIT: action=" + action + 
                     " user=" + user + 
                     " resource=" + resource + 
                     " success=" + (success ? "true" : "false");
    pImpl->log(LogLevel::Info, msg);
}

} // namespace medibridge
