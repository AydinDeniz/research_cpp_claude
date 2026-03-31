#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <sstream>
#include <iomanip>
#include <filesystem>

class Logger {
private:
    std::string logFileName;
    size_t maxFileSize;
    std::ofstream logFile;
    
    std::string getCurrentTimestamp() {
        auto now = std::time(nullptr);
        auto tm = *std::localtime(&now);
        std::ostringstream oss;
        oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
    
    size_t getFileSize() {
        if (std::filesystem::exists(logFileName)) {
            return std::filesystem::file_size(logFileName);
        }
        return 0;
    }
    
    void rotateLog() {
        if (logFile.is_open()) {
            logFile.close();
        }
        
        std::string timestamp = getCurrentTimestamp();
        for (char& c : timestamp) {
            if (c == ' ' || c == ':') c = '_';
        }
        
        std::string rotatedFileName = logFileName + "." + timestamp;
        std::filesystem::rename(logFileName, rotatedFileName);
        
        logFile.open(logFileName, std::ios::app);
    }
    
public:
    Logger(const std::string& fileName, size_t maxSize = 1048576)
        : logFileName(fileName), maxFileSize(maxSize) {
        logFile.open(logFileName, std::ios::app);
        if (!logFile.is_open()) {
            std::cerr << "Error: Could not open log file " << logFileName << std::endl;
        }
    }
    
    ~Logger() {
        if (logFile.is_open()) {
            logFile.close();
        }
    }
    
    void log(const std::string& level, const std::string& message) {
        if (getFileSize() >= maxFileSize) {
            rotateLog();
        }
        
        if (logFile.is_open()) {
            logFile << "[" << getCurrentTimestamp() << "] "
                   << "[" << level << "] "
                   << message << std::endl;
            logFile.flush();
        }
    }
    
    void info(const std::string& message) {
        log("INFO", message);
    }
    
    void warning(const std::string& message) {
        log("WARNING", message);
    }
    
    void error(const std::string& message) {
        log("ERROR", message);
    }
    
    void debug(const std::string& message) {
        log("DEBUG", message);
    }
};

int main() {
    Logger logger("application.log", 1024);
    
    logger.info("Application started");
    logger.debug("Debugging information");
    logger.warning("This is a warning message");
    logger.error("An error occurred");
    
    for (int i = 0; i < 50; i++) {
        logger.info("Log entry number " + std::to_string(i));
    }
    
    logger.info("Application finished");
    
    return 0;
}