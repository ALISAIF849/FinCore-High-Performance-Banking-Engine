#ifndef LOGGER_H
#define LOGGER_H

#include <fstream>
#include <iostream>
#include <string>
#include <iomanip>
#include <sstream>
#include "utils.h"

namespace Banking {

enum class LogLevel {
    INFO,
    WARNING,
    ERROR,
    DEBUG,
    CRITICAL
};

class Logger {
private:
    std::ofstream logFile;

    Logger() {
        logFile.open("logs/banking_system.log", std::ios::app);
    }

public:
    static Logger* getInstance() {
        static Logger instance;  // Static initialization inside function
        return &instance;
    }

    void log(LogLevel level, const std::string& message) {
        // Thread-safe operation
        
        std::string levelStr;
        switch (level) {
            case LogLevel::INFO:
                levelStr = "[INFO]";
                break;
            case LogLevel::WARNING:
                levelStr = "[WARNING]";
                break;
            case LogLevel::ERROR:
                levelStr = "[ERROR]";
                break;
            case LogLevel::DEBUG:
                levelStr = "[DEBUG]";
                break;
            case LogLevel::CRITICAL:
                levelStr = "[CRITICAL]";
                break;
        }

        std::string logEntry = Utils::getCurrentTimestamp() + " " + levelStr + " " + message;
        
        if (logFile.is_open()) {
            logFile << logEntry << std::endl;
            logFile.flush();
        }
        
        std::cout << logEntry << std::endl;
    }

    void info(const std::string& message) {
        log(LogLevel::INFO, message);
    }

    void warning(const std::string& message) {
        log(LogLevel::WARNING, message);
    }

    void error(const std::string& message) {
        log(LogLevel::ERROR, message);
    }

    void debug(const std::string& message) {
        log(LogLevel::DEBUG, message);
    }

    void critical(const std::string& message) {
        log(LogLevel::CRITICAL, message);
    }

    ~Logger() {
        if (logFile.is_open()) {
            logFile.close();
        }
    }
};

} // namespace Banking

#endif // LOGGER_H
