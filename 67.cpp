#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <numeric>
#include <map>
#include <chrono>
#include <cmath>

using namespace std::chrono;

// ============================================================================
// LOG FILE MANAGER
// ============================================================================

class Logger {
private:
    std::string logFilePath;
    
    std::string getCurrentTimestamp() const {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        oss << "." << std::setfill('0') << std::setw(3) << ms.count();
        
        return oss.str();
    }
    
public:
    enum LogLevel {
        DEBUG,
        INFO,
        WARNING,
        ERROR,
        CRITICAL
    };
    
    Logger(const std::string& filePath = "app.log") : logFilePath(filePath) {}
    
    bool appendLog(const std::string& message, LogLevel level = INFO) {
        std::ofstream logFile(logFilePath, std::ios::app);
        
        if (!logFile.is_open()) {
            std::cerr << "Error: Cannot open log file: " << logFilePath << std::endl;
            return false;
        }
        
        std::string levelStr;
        switch (level) {
            case DEBUG:    levelStr = "DEBUG";    break;
            case INFO:     levelStr = "INFO";     break;
            case WARNING:  levelStr = "WARNING";  break;
            case ERROR:    levelStr = "ERROR";    break;
            case CRITICAL: levelStr = "CRITICAL"; break;
        }
        
        logFile << "[" << getCurrentTimestamp() << "] "
                << "[" << levelStr << "] "
                << message << std::endl;
        
        logFile.close();
        return true;
    }
    
    bool appendRawLog(const std::string& message) {
        std::ofstream logFile(logFilePath, std::ios::app);
        
        if (!logFile.is_open()) {
            std::cerr << "Error: Cannot open log file: " << logFilePath << std::endl;
            return false;
        }
        
        logFile << message << std::endl;
        logFile.close();
        return true;
    }
    
    bool appendLogWithTimestamp(const std::string& message) {
        std::ofstream logFile(logFilePath, std::ios::app);
        
        if (!logFile.is_open()) {
            std::cerr << "Error: Cannot open log file: " << logFilePath << std::endl;
            return false;
        }
        
        logFile << "[" << getCurrentTimestamp() << "] " << message << std::endl;
        logFile.close();
        return true;
    }
    
    bool readLog(std::vector<std::string>& lines) const {
        std::ifstream logFile(logFilePath);
        
        if (!logFile.is_open()) {
            return false;
        }
        
        lines.clear();
        std::string line;
        
        while (std::getline(logFile, line)) {
            lines.push_back(line);
        }
        
        logFile.close();
        return true;
    }
    
    void displayLog(int lastNLines = -1) const {
        std::vector<std::string> lines;
        
        if (!readLog(lines)) {
            std::cout << "Log file is empty or does not exist." << std::endl;
            return;
        }
        
        std::cout << "\n=== Log Contents ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        int startLine = 0;
        if (lastNLines > 0 && static_cast<int>(lines.size()) > lastNLines) {
            startLine = lines.size() - lastNLines;
        }
        
        for (size_t i = startLine; i < lines.size(); i++) {
            std::cout << lines[i] << std::endl;
        }
        
        std::cout << std::string(80, '-') << std::endl;
        std::cout << "Total lines: " << lines.size() << std::endl;
    }
    
    bool clearLog() {
        std::ofstream logFile(logFilePath, std::ios::trunc);
        
        if (!logFile.is_open()) {
            std::cerr << "Error: Cannot clear log file" << std::endl;
            return false;
        }
        
        logFile.close();
        std::cout << "Log file cleared successfully." << std::endl;
        return true;
    }
    
    size_t getLogSize() const {
        std::ifstream logFile(logFilePath, std::ios::ate | std::ios::binary);
        if (!logFile.is_open()) return 0;
        
        return logFile.tellg();
    }
    
    size_t getLineCount() const {
        std::ifstream logFile(logFilePath);
        if (!logFile.is_open()) return 0;
        
        size_t count = 0;
        std::string line;
        
        while (std::getline(logFile, line)) {
            count++;
        }
        
        return count;
    }
    
    std::vector<std::string> searchLog(const std::string& keyword) const {
        std::vector<std::string> results;
        std::vector<std::string> lines;
        
        if (!readLog(lines)) {
            return results;
        }
        
        for (const auto& line : lines) {
            if (line.find(keyword) != std::string::npos) {
                results.push_back(line);
            }
        }
        
        return results;
    }
    
    std::map<std::string, int> getLogLevelCounts() const {
        std::map<std::string, int> counts;
        counts["DEBUG"] = 0;
        counts["INFO"] = 0;
        counts["WARNING"] = 0;
        counts["ERROR"] = 0;
        counts["CRITICAL"] = 0;
        
        std::vector<std::string> lines;
        if (!readLog(lines)) {
            return counts;
        }
        
        for (const auto& line : lines) {
            for (auto& pair : counts) {
                if (line.find("[" + pair.first + "]") != std::string::npos) {
                    pair.second++;
                    break;
                }
            }
        }
        
        return counts;
    }
    
    void printStatistics() const {
        std::cout << "\n=== Log Statistics ===" << std::endl;
        std::cout << "File: " << logFilePath << std::endl;
        std::cout << "Size: " << getLogSize() << " bytes" << std::endl;
        std::cout << "Lines: " << getLineCount() << std::endl;
        
        auto levelCounts = getLogLevelCounts();
        std::cout << "\nLog Level Distribution:" << std::endl;
        
        for (const auto& pair : levelCounts) {
            std::cout << "  " << std::left << std::setw(10) << pair.first 
                     << ": " << pair.second << std::endl;
        }
    }
};
