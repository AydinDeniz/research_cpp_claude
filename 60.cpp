// ============================================
// SHARED LOG WRITER WITH MESSAGE ORDERING
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <mutex>
#include <queue>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <sstream>

// ============================================
// LOG ENTRY
// ============================================

struct LogEntry {
    int threadId;
    int sequenceNumber;
    std::string level;
    std::string message;
    std::chrono::system_clock::time_point timestamp;
    
    LogEntry(int tid, int seq, const std::string& lvl, const std::string& msg)
        : threadId(tid), sequenceNumber(seq), level(lvl), message(msg) {
        timestamp = std::chrono::system_clock::now();
    }
    
    std::string format() const {
        auto time = std::chrono::system_clock::to_time_t(timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            timestamp.time_since_epoch()) % 1000;
        
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        
        std::ostringstream oss;
        oss << "[" << buffer << "." << std::setfill('0') << std::setw(3) << ms.count() << "]"
            << " [Thread-" << std::setw(2) << threadId << "]"
            << " [" << std::setw(5) << level << "]"
            << " [Seq:" << std::setw(4) << sequenceNumber << "]"
            << " " << message;
        
        return oss.str();
    }
    
    bool operator<(const LogEntry& other) const {
        // For priority queue (reverse order for min-heap)
        return sequenceNumber > other.sequenceNumber;
    }
};

// ============================================
// SHARED LOG WRITER
// ============================================

class SharedLogWriter {
private:
    std::ofstream logFile;
    std::mutex fileMutex;
    
    std::priority_queue<LogEntry> orderingQueue;
    std::mutex queueMutex;
    std::condition_variable queueCV;
    
    std::atomic<int> globalSequence{0};
    std::atomic<int> nextExpectedSequence{0};
    std::atomic<bool> running{true};
    
    std::thread writerThread;
    std::atomic<int> totalLogsWritten{0};
    
    void writeToFile(const LogEntry& entry) {
        std::lock_guard<std::mutex> lock(fileMutex);
        
        std::string formatted = entry.format();
        
        logFile << formatted << std::endl;
        logFile.flush();
        
        std::cout << formatted << std::endl;
        
        totalLogsWritten++;
    }
    
    void orderedWriterThread() {
        while (running || !orderingQueue.empty()) {
            std::unique_lock<std::mutex> lock(queueMutex);
            
            queueCV.wait_for(lock, std::chrono::milliseconds(100), [this] {
                return !orderingQueue.empty() || !running;
            });
            
            while (!orderingQueue.empty()) {
                const LogEntry& top = orderingQueue.top();
                
                if (top.sequenceNumber == nextExpectedSequence) {
                    LogEntry entry = top;
                    orderingQueue.pop();
                    lock.unlock();
                    
                    writeToFile(entry);
                    nextExpectedSequence++;
                    
                    lock.lock();
                } else {
                    // Wait for missing sequence numbers
                    break;
                }
            }
        }
    }
    
public:
    SharedLogWriter(const std::string& filename) {
        logFile.open(filename, std::ios::app);
        
        if (!logFile.is_open()) {
            throw std::runtime_error("Failed to open log file: " + filename);
        }
        
        // Write header
        logFile << "\n" << std::string(100, '=') << std::endl;
        logFile << "Log session started at: " << getCurrentTime() << std::endl;
        logFile << std::string(100, '=') << std::endl;
        
        writerThread = std::thread(&SharedLogWriter::orderedWriterThread, this);
        
        std::cout << "✅ Log writer initialized: " << filename << std::endl;
    }
    
    ~SharedLogWriter() {
        running = false;
        queueCV.notify_all();
        
        if (writerThread.joinable()) {
            writerThread.join();
        }
        
        if (logFile.is_open()) {
            logFile << std::string(100, '=') << std::endl;
            logFile << "Log session ended. Total logs: " << totalLogsWritten << std::endl;
            logFile << std::string(100, '=') << std::endl;
            logFile.close();
        }
        
        std::cout << "\n✅ Log writer closed. Total logs: " << totalLogsWritten << std::endl;
    }
    
    int getNextSequence() {
        return globalSequence++;
    }
    
    void log(int threadId, const std::string& level, const std::string& message) {
        int seq = getNextSequence();
        LogEntry entry(threadId, seq, level, message);
        
        std::lock_guard<std::mutex> lock(queueMutex);
        orderingQueue.push(entry);
        queueCV.notify_one();
    }
    
    void info(int threadId, const std::string& message) {
        log(threadId, "INFO", message);
    }
    
    void warning(int threadId, const std::string& message) {
        log(threadId, "WARN", message);
    }
    
    void error(int threadId, const std::string& message) {
        log(threadId, "ERROR", message);
    }
    
    void debug(int threadId, const std::string& message) {
        log(threadId, "DEBUG", message);
    }
    
    int getTotalLogs() const {
        return totalLogsWritten;
    }
    
    int getPendingLogs() const {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(queueMutex));
        return orderingQueue.size();
    }
    
private:
    std::string getCurrentTime() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
};

// ============================================
// WORKER THREAD SIMULATION
// ============================================

void workerThread(int threadId, SharedLogWriter& logger, int messageCount) {
    logger.info(threadId, "Worker thread started");
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> delayDist(10, 100);
    std::uniform_int_distribution<> levelDist(0, 3);
    
    for (int i = 0; i < messageCount; i++) {
        std::string message = "Processing task " + std::to_string(i);
        
        int level = levelDist(gen);
        switch (level) {
            case 0:
                logger.debug(threadId, message);
                break;
            case 1:
                logger.info(threadId, message);
                break;
            case 2:
                logger.warning(threadId, message);
                break;
            case 3:
                logger.error(threadId, message);
                break;
        }
        
        // Simulate work
        std::this_thread::sleep_for(std::chrono::milliseconds(delayDist(gen)));
    }
    
    logger.info(threadId, "Worker thread finished");
}

// ============================================
// DEMO SCENARIOS
// ============================================

void runBasicDemo() {
    std::cout << "\n" << std::string(80, '═') << std::endl;
    std::cout << "DEMO: Basic Multi-threaded Logging" << std::endl;
    std::cout << std::string(80, '═') << std::endl;
    
    SharedLogWriter logger("application.log");
    
    std::vector<std::thread> threads;
    
    for (int i = 0; i < 5; i++) {
        threads.emplace_back(workerThread, i, std::ref(logger), 10);
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "\n📊 Final Statistics:" << std::endl;
    std::cout << "  Total logs written: " << logger.getTotalLogs() << std::endl;
    std::cout << "  Pending logs: " << logger.getPendingLogs() << std::endl;
}

void runStressTest() {
    std::cout << "\n" << std::string(80, '═') << std::endl;
    std::cout << "DEMO: Stress Test (Many Threads)" << std::endl;
    std::cout << std::string(80, '═') << std::endl;
    
    SharedLogWriter logger("stress_test.log");
    
    auto startTime = std::chrono::high_resolution_clock::now();
    
    std::vector<std::thread> threads;
    
    for (int i = 0; i < 20; i++) {
        threads.emplace_back(workerThread, i, std::ref(logger), 50);
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    auto endTime = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    std::cout << "\n📊 Stress Test Results:" << std::endl;
    std::cout << "  Total logs: " << logger.getTotalLogs() << std::endl;
    std::cout << "  Duration: " << duration.count() << " ms" << std::endl;
    std::cout << "  Throughput: " << (logger.getTotalLogs() * 1000.0 / duration.count()) 
              << " logs/sec" << std::endl;
}

void runOrderingDemo() {
    std::cout << "\n" << std::string(80, '═') << std::endl;
    std::cout << "DEMO: Message Ordering Verification" << std::endl;
    std::cout << std::string(80, '═') << std::endl;
    
    SharedLogWriter logger("ordering_test.log");
    
    // Create threads that log with random delays
    auto delayedLogger = [&logger](int threadId) {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(0, 200);
        
        for (int i = 0; i < 5; i++) {
            std::this_thread::sleep_for(std::chrono::milliseconds(dist(gen)));
            logger.info(threadId, "Message " + std::to_string(i));
        }
    };
    
    std::vector<std::thread> threads;
    
    for (int i = 0; i < 3; i++) {
        threads.emplace_back(delayedLogger, i);
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "\n✅ Check ordering_test.log to verify sequence numbers are in order" << std::endl;
}

// ============================================
// INTERACTIVE DEMO
// ============================================

class InteractiveLogDemo {
private:
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      SHARED LOG WRITER MENU                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Run basic demo (5 threads, 10 messages each)" << std::endl;
        std::cout << "  2. Run stress test (20 threads, 50 messages each)" << std::endl;
        std::cout << "  3. Run ordering verification demo" << std::endl;
        std::cout << "  4. Custom scenario" << std::endl;
        std::cout << "  5. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      SHARED LOG WRITER                         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    runBasicDemo();
                    break;
                
                case 2:
                    runStressTest();
                    break;
                
                case 3:
                    runOrderingDemo();
                    break;
                
                case 4: {
                    std::cout << "\n⚙️  Custom Configuration:" << std::endl;
                    
                    std::cout << "Number of threads: ";
                    int numThreads;
                    std::cin >> numThreads;
                    
                    std::cout << "Messages per thread: ";
                    int messagesPerThread;
                    std::cin >> messagesPerThread;
                    
                    std::cout << "Log filename: ";
                    std::string filename;
                    std::cin.ignore();
                    std::getline(std::cin, filename);
                    
                    SharedLogWriter logger(filename);
                    
                    std::vector<std::thread> threads;
                    
                    for (int i = 0; i < numThreads; i++) {
                        threads.emplace_back(workerThread, i, std::ref(logger), messagesPerThread);
                    }
                    
                    for (auto& thread : threads) {
                        thread.join();
                    }
                    
                    std::cout << "\n✅ Custom scenario completed" << std::endl;
                    std::cout << "  Total logs: " << logger.getTotalLogs() << std::endl;
                    break;
                }
                
                case 5:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice" << std::endl;
            }
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    InteractiveLogDemo demo;
    demo.run();
    
    return 0;
}