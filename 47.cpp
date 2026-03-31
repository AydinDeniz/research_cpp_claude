// ============================================
// SERVICE MONITOR AND RESTARTER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <chrono>
#include <thread>
#include <vector>
#include <sstream>
#include <iomanip>

#ifdef _WIN32
    #include <windows.h>
    #include <tlhelp32.h>
#else
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <signal.h>
    #include <unistd.h>
#endif

// ============================================
// SERVICE INFO STRUCTURE
// ============================================

struct ServiceInfo {
    std::string name;
    std::string command;
    int pid;
    int restartCount;
    std::chrono::system_clock::time_point lastRestart;
    bool isRunning;
    
    ServiceInfo() : pid(0), restartCount(0), isRunning(false) {}
    
    std::string getLastRestartTime() const {
        auto time = std::chrono::system_clock::to_time_t(lastRestart);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
};

// ============================================
// LOGGER CLASS
// ============================================

class Logger {
private:
    std::string logFile;
    std::ofstream logStream;
    
    std::string getCurrentTime() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
    
public:
    Logger(const std::string& filename) : logFile(filename) {
        logStream.open(logFile, std::ios::app);
        
        if (!logStream.is_open()) {
            std::cerr << "❌ Failed to open log file: " << logFile << std::endl;
        }
    }
    
    ~Logger() {
        if (logStream.is_open()) {
            logStream.close();
        }
    }
    
    void log(const std::string& level, const std::string& message) {
        std::string logEntry = "[" + getCurrentTime() + "] [" + level + "] " + message;
        
        std::cout << logEntry << std::endl;
        
        if (logStream.is_open()) {
            logStream << logEntry << std::endl;
            logStream.flush();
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
    
    void critical(const std::string& message) {
        log("CRITICAL", message);
    }
};

// ============================================
// SERVICE MONITOR CLASS
// ============================================

class ServiceMonitor {
private:
    ServiceInfo service;
    Logger logger;
    int maxRestarts;
    int checkInterval; // seconds
    bool monitoring;
    
#ifdef _WIN32
    PROCESS_INFORMATION processInfo;
    
    bool isProcessRunning(int pid) {
        HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
        if (hProcess == NULL) {
            return false;
        }
        
        DWORD exitCode;
        GetExitCodeProcess(hProcess, &exitCode);
        CloseHandle(hProcess);
        
        return (exitCode == STILL_ACTIVE);
    }
    
    int startProcess(const std::string& command) {
        STARTUPINFOA si;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        ZeroMemory(&processInfo, sizeof(processInfo));
        
        char* cmdLine = new char[command.length() + 1];
        strcpy(cmdLine, command.c_str());
        
        if (!CreateProcessA(NULL, cmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &processInfo)) {
            delete[] cmdLine;
            return -1;
        }
        
        delete[] cmdLine;
        return processInfo.dwProcessId;
    }
    
    void killProcess(int pid) {
        HANDLE hProcess = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (hProcess != NULL) {
            TerminateProcess(hProcess, 0);
            CloseHandle(hProcess);
        }
    }
    
#else
    bool isProcessRunning(int pid) {
        if (pid <= 0) return false;
        
        int result = kill(pid, 0);
        return (result == 0);
    }
    
    int startProcess(const std::string& command) {
        pid_t pid = fork();
        
        if (pid == 0) {
            // Child process
            execl("/bin/sh", "sh", "-c", command.c_str(), (char*)NULL);
            exit(1);
        } else if (pid > 0) {
            // Parent process
            return pid;
        } else {
            // Fork failed
            return -1;
        }
    }
    
    void killProcess(int pid) {
        if (pid > 0) {
            kill(pid, SIGTERM);
            sleep(2);
            kill(pid, SIGKILL);
        }
    }
#endif
    
    bool startService() {
        logger.info("Starting service: " + service.name);
        
        int pid = startProcess(service.command);
        
        if (pid <= 0) {
            logger.error("Failed to start service: " + service.name);
            return false;
        }
        
        service.pid = pid;
        service.isRunning = true;
        service.restartCount++;
        service.lastRestart = std::chrono::system_clock::now();
        
        logger.info("Service started successfully (PID: " + std::to_string(pid) + ")");
        logger.info("Restart count: " + std::to_string(service.restartCount));
        
        return true;
    }
    
    void stopService() {
        if (service.pid > 0) {
            logger.info("Stopping service: " + service.name + " (PID: " + std::to_string(service.pid) + ")");
            killProcess(service.pid);
            service.isRunning = false;
            service.pid = 0;
        }
    }
    
public:
    ServiceMonitor(const std::string& serviceName, const std::string& cmd, 
                   const std::string& logFile = "service_monitor.log",
                   int maxRest = 10, int interval = 5)
        : logger(logFile), maxRestarts(maxRest), checkInterval(interval), monitoring(false) {
        
        service.name = serviceName;
        service.command = cmd;
        
#ifdef _WIN32
        ZeroMemory(&processInfo, sizeof(processInfo));
#endif
    }
    
    ~ServiceMonitor() {
        stopMonitoring();
    }
    
    void startMonitoring() {
        monitoring = true;
        
        logger.info("╔════════════════════════════════════════════════╗");
        logger.info("║      SERVICE MONITOR STARTED                   ║");
        logger.info("╚════════════════════════════════════════════════╝");
        logger.info("Service: " + service.name);
        logger.info("Command: " + service.command);
        logger.info("Max restarts: " + std::to_string(maxRestarts));
        logger.info("Check interval: " + std::to_string(checkInterval) + " seconds");
        
        // Initial start
        if (!startService()) {
            logger.critical("Failed to start service initially");
            return;
        }
        
        // Monitoring loop
        while (monitoring) {
            std::this_thread::sleep_for(std::chrono::seconds(checkInterval));
            
            if (!isProcessRunning(service.pid)) {
                logger.warning("Service crashed! PID: " + std::to_string(service.pid));
                service.isRunning = false;
                
                if (service.restartCount >= maxRestarts) {
                    logger.critical("Maximum restart limit reached (" + std::to_string(maxRestarts) + ")");
                    logger.critical("Service will not be restarted automatically");
                    monitoring = false;
                    break;
                }
                
                logger.info("Attempting to restart service...");
                
                if (startService()) {
                    logger.info("Service restarted successfully");
                } else {
                    logger.error("Failed to restart service");
                    monitoring = false;
                    break;
                }
            } else {
                // Service is running normally
                static int healthCheckCount = 0;
                healthCheckCount++;
                
                if (healthCheckCount % 12 == 0) { // Log every minute (if check interval is 5s)
                    logger.info("Service health check: OK (PID: " + std::to_string(service.pid) + ")");
                }
            }
        }
        
        logger.info("Monitoring stopped");
    }
    
    void stopMonitoring() {
        monitoring = false;
        stopService();
    }
    
    ServiceInfo getServiceInfo() const {
        return service;
    }
    
    void printStatus() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    SERVICE STATUS                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📛 Name: " << service.name << std::endl;
        std::cout << "🔧 Command: " << service.command << std::endl;
        std::cout << "🆔 PID: " << service.pid << std::endl;
        std::cout << "📊 Status: " << (service.isRunning ? "🟢 Running" : "🔴 Stopped") << std::endl;
        std::cout << "🔄 Restart Count: " << service.restartCount << std::endl;
        
        if (service.restartCount > 0) {
            std::cout << "🕒 Last Restart: " << service.getLastRestartTime() << std::endl;
        }
        
        std::cout << "📈 Max Restarts: " << maxRestarts << std::endl;
        std::cout << "⏱️  Check Interval: " << checkInterval << " seconds" << std::endl;
        std::cout << std::endl;
    }
};

// ============================================
// DEMO SERVICE (SIMPLE PROGRAM)
// ============================================

void createDemoService() {
    std::ofstream file("demo_service.cpp");
    
    file << R"(
#include <iostream>
#include <chrono>
#include <thread>
#include <ctime>
#include <cstdlib>

int main() {
    std::cout << "Demo service started (PID: " << getpid() << ")" << std::endl;
    
    int counter = 0;
    
    while (true) {
        std::cout << "[" << counter++ << "] Service running..." << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(2));
        
        // Simulate random crash (10% chance)
        if (rand() % 10 == 0 && counter > 5) {
            std::cout << "💥 Service crashed!" << std::endl;
            return 1;
        }
    }
    
    return 0;
}
)";
    
    file.close();
    
    std::cout << "✅ Demo service created: demo_service.cpp" << std::endl;
    std::cout << "📝 Compile with: g++ demo_service.cpp -o demo_service" << std::endl;
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      SERVICE MONITOR AND RESTARTER             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "--create-demo") {
        createDemoService();
        return 0;
    }
    
    std::string serviceName, command;
    int maxRestarts = 10;
    int checkInterval = 5;
    
    if (argc >= 3) {
        serviceName = argv[1];
        command = argv[2];
        
        if (argc >= 4) maxRestarts = std::atoi(argv[3]);
        if (argc >= 5) checkInterval = std::atoi(argv[4]);
    } else {
        std::cout << "\n📝 Enter service details:" << std::endl;
        
        std::cout << "Service name: ";
        std::getline(std::cin, serviceName);
        
        std::cout << "Command to run: ";
        std::getline(std::cin, command);
        
        std::cout << "Max restarts (default 10): ";
        std::string input;
        std::getline(std::cin, input);
        if (!input.empty()) maxRestarts = std::stoi(input);
        
        std::cout << "Check interval in seconds (default 5): ";
        std::getline(std::cin, input);
        if (!input.empty()) checkInterval = std::stoi(input);
    }
    
    std::string logFile = serviceName + "_monitor.log";
    
    ServiceMonitor monitor(serviceName, command, logFile, maxRestarts, checkInterval);
    
    monitor.printStatus();
    
    std::cout << "\n🚀 Starting monitoring..." << std::endl;
    std::cout << "💡 Press Ctrl+C to stop monitoring" << std::endl;
    std::cout << "\n" << std::string(80, '═') << std::endl;
    
    monitor.startMonitoring();
    
    return 0;
}