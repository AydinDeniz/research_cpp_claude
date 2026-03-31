#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <atomic>
#include <memory>
#include <vector>

enum class LogLevel {
    DEBUG,
    INFO,
    WARNING,
    ERROR,
    CRITICAL
};

struct LogMessage {
    LogLevel level;
    std::string message;
    std::chrono::system_clock::time_point timestamp;
    std::thread::id threadId;
    
    LogMessage(LogLevel lvl, const std::string& msg)
        : level(lvl), message(msg), 
          timestamp(std::chrono::system_clock::now()),
          threadId(std::this_thread::get_id()) {}
};

class Logger {
private:
    std::ofstream logFile;
    std::queue<LogMessage> messageQueue;
    std::mutex queueMutex;
    std::condition_variable queueCV;
    std::thread writerThread;
    std::atomic<bool> running;
    std::atomic<bool> flushRequested;
    LogLevel minLevel;
    std::string filename;
    size_t maxFileSize;
    size_t currentFileSize;
    int rotationCount;
    
    std::string levelToString(LogLevel level) {
        switch (level) {
            case LogLevel::DEBUG: return "DEBUG";
            case LogLevel::INFO: return "INFO";
            case LogLevel::WARNING: return "WARNING";
            case LogLevel::ERROR: return "ERROR";
            case LogLevel::CRITICAL: return "CRITICAL";
            default: return "UNKNOWN";
        }
    }
    
    std::string formatTimestamp(const std::chrono::system_clock::time_point& tp) {
        auto time = std::chrono::system_clock::to_time_t(tp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            tp.time_since_epoch()) % 1000;
        
        std::tm tm;
#ifdef _WIN32
        localtime_s(&tm, &time);
#else
        localtime_r(&time, &tm);
#endif
        
        std::ostringstream oss;
        oss << std::put_time(&tm, "%Y-%m-%d %H:%M:%S");
        oss << '.' << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
    std::string formatMessage(const LogMessage& msg) {
        std::ostringstream oss;
        oss << "[" << formatTimestamp(msg.timestamp) << "] ";
        oss << "[" << std::setw(8) << std::left << levelToString(msg.level) << "] ";
        oss << "[Thread-" << msg.threadId << "] ";
        oss << msg.message;
        return oss.str();
    }
    
    void rotateLogFile() {
        logFile.close();
        
        std::string rotatedFilename = filename + "." + std::to_string(rotationCount++);
        std::rename(filename.c_str(), rotatedFilename.c_str());
        
        logFile.open(filename, std::ios::app);
        currentFileSize = 0;
        
        std::cout << "Log file rotated to: " << rotatedFilename << std::endl;
    }
    
    void writerLoop() {
        while (running || !messageQueue.empty()) {
            std::unique_lock<std::mutex> lock(queueMutex);
            
            queueCV.wait_for(lock, std::chrono::milliseconds(100), [this] {
                return !messageQueue.empty() || !running || flushRequested;
            });
            
            while (!messageQueue.empty()) {
                LogMessage msg = messageQueue.front();
                messageQueue.pop();
                lock.unlock();
                
                std::string formattedMsg = formatMessage(msg);
                
                if (logFile.is_open()) {
                    logFile << formattedMsg << std::endl;
                    currentFileSize += formattedMsg.length() + 1;
                    
                    if (maxFileSize > 0 && currentFileSize >= maxFileSize) {
                        rotateLogFile();
                    }
                }
                
                std::cout << formattedMsg << std::endl;
                
                lock.lock();
            }
            
            if (flushRequested) {
                if (logFile.is_open()) {
                    logFile.flush();
                }
                flushRequested = false;
            }
        }
    }
    
public:
    Logger(const std::string& file, LogLevel minLvl = LogLevel::DEBUG, 
           size_t maxSize = 0)
        : filename(file), minLevel(minLvl), running(false), 
          flushRequested(false), maxFileSize(maxSize), 
          currentFileSize(0), rotationCount(1) {}
    
    ~Logger() {
        stop();
    }
    
    bool start() {
        logFile.open(filename, std::ios::app);
        if (!logFile.is_open()) {
            std::cerr << "Failed to open log file: " << filename << std::endl;
            return false;
        }
        
        if (logFile.tellp() > 0) {
            currentFileSize = logFile.tellp();
        }
        
        running = true;
        writerThread = std::thread(&Logger::writerLoop, this);
        
        return true;
    }
    
    void stop() {
        if (running) {
            running = false;
            queueCV.notify_all();
            
            if (writerThread.joinable()) {
                writerThread.join();
            }
            
            if (logFile.is_open()) {
                logFile.close();
            }
        }
    }
    
    void log(LogLevel level, const std::string& message) {
        if (level < minLevel) {
            return;
        }
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            messageQueue.emplace(level, message);
        }
        queueCV.notify_one();
    }
    
    void debug(const std::string& message) {
        log(LogLevel::DEBUG, message);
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
    
    void critical(const std::string& message) {
        log(LogLevel::CRITICAL, message);
    }
    
    void flush() {
        flushRequested = true;
        queueCV.notify_one();
        
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    void setMinLevel(LogLevel level) {
        minLevel = level;
    }
    
    size_t getQueueSize() {
        std::lock_guard<std::mutex> lock(queueMutex);
        return messageQueue.size();
    }
};

class LoggerManager {
private:
    static std::unique_ptr<Logger> instance;
    static std::mutex instanceMutex;
    
public:
    static Logger& getInstance(const std::string& filename = "application.log") {
        std::lock_guard<std::mutex> lock(instanceMutex);
        if (!instance) {
            instance = std::make_unique<Logger>(filename);
            instance->start();
        }
        return *instance;
    }
    
    static void shutdown() {
        std::lock_guard<std::mutex> lock(instanceMutex);
        if (instance) {
            instance->stop();
            instance.reset();
        }
    }
};

std::unique_ptr<Logger> LoggerManager::instance = nullptr;
std::mutex LoggerManager::instanceMutex;

void workerThread(int threadId, int messageCount) {
    Logger& logger = LoggerManager::getInstance();
    
    for (int i = 0; i < messageCount; i++) {
        std::ostringstream oss;
        oss << "Worker " << threadId << " - Message " << i;
        
        switch (i % 5) {
            case 0:
                logger.debug(oss.str());
                break;
            case 1:
                logger.info(oss.str());
                break;
            case 2:
                logger.warning(oss.str());
                break;
            case 3:
                logger.error(oss.str());
                break;
            case 4:
                logger.critical(oss.str());
                break;
        }
        
        std::this_thread::sleep_for(std::chrono::milliseconds(10 + (rand() % 20)));
    }
    
    logger.info("Worker " + std::to_string(threadId) + " completed");
}

void stressTest() {
    Logger& logger = LoggerManager::getInstance();
    logger.info("Starting stress test...");
    
    const int numThreads = 10;
    const int messagesPerThread = 100;
    
    std::vector<std::thread> threads;
    
    auto startTime = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < numThreads; i++) {
        threads.emplace_back(workerThread, i, messagesPerThread);
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    auto endTime = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    logger.info("Stress test completed in " + std::to_string(duration.count()) + " ms");
    logger.info("Total messages: " + std::to_string(numThreads * messagesPerThread));
    logger.flush();
}

void demonstrateLogLevels() {
    Logger& logger = LoggerManager::getInstance();
    
    logger.info("=== Demonstrating Log Levels ===");
    
    logger.debug("This is a debug message");
    logger.info("This is an info message");
    logger.warning("This is a warning message");
    logger.error("This is an error message");
    logger.critical("This is a critical message");
    
    logger.info("Setting minimum level to WARNING");
    logger.setMinLevel(LogLevel::WARNING);
    
    logger.debug("This debug message won't appear");
    logger.info("This info message won't appear");
    logger.warning("This warning will appear");
    logger.error("This error will appear");
    
    logger.setMinLevel(LogLevel::DEBUG);
    logger.info("Minimum level reset to DEBUG");
}

void demonstrateRotation() {
    std::cout << "\n=== Demonstrating Log Rotation ===" << std::endl;
    
    Logger rotatingLogger("rotating.log", LogLevel::DEBUG, 1024);
    rotatingLogger.start();
    
    for (int i = 0; i < 100; i++) {
        std::string longMessage = "This is a long message to trigger rotation - Message #" + 
                                 std::to_string(i) + " with extra padding to increase size";
        rotatingLogger.info(longMessage);
    }
    
    rotatingLogger.flush();
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    rotatingLogger.stop();
}

void simulateApplication() {
    Logger& logger = LoggerManager::getInstance();
    
    logger.info("Application started");
    
    logger.debug("Initializing components...");
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    logger.info("Database connection established");
    logger.info("Loading configuration...");
    
    logger.warning("Configuration file not found, using defaults");
    
    logger.info("Starting main loop");
    
    for (int i = 0; i < 5; i++) {
        logger.debug("Processing iteration " + std::to_string(i));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        
        if (i == 3) {
            logger.error("Encountered an error in iteration 3");
        }
    }
    
    logger.info("Main loop completed");
    logger.info("Application shutting down");
}

int main() {
    std::cout << "=== Multithreaded Logging System ===" << std::endl;
    
    Logger& logger = LoggerManager::getInstance("application.log");
    logger.start();
    
    logger.info("Logger initialized successfully");
    
    demonstrateLogLevels();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    simulateApplication();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    
    stressTest();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    demonstrateRotation();
    
    logger.info("All demonstrations completed");
    logger.flush();
    
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    LoggerManager::shutdown();
    
    std::cout << "\nLogging system shut down. Check 'application.log' for output." << std::endl;
    
    return 0;
}