#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <queue>
#include <functional>

#ifdef _WIN32
    #include <windows.h>
    #include <psapi.h>
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    #pragma comment(lib, "psapi.lib")
    typedef int socklen_t;
#else
    #include <sys/types.h>
    #include <sys/sysinfo.h>
    #include <sys/statvfs.h>
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <netdb.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

using namespace std::chrono;

// System metrics structure
struct SystemMetrics {
    double cpuUsage;
    double memoryUsage;
    long long memoryTotal;
    long long memoryUsed;
    long long memoryFree;
    
    double diskUsage;
    long long diskTotal;
    long long diskUsed;
    long long diskFree;
    
    int processCount;
    double loadAverage1;
    double loadAverage5;
    double loadAverage15;
    
    system_clock::time_point timestamp;
    std::string hostname;
    
    SystemMetrics() : cpuUsage(0), memoryUsage(0), memoryTotal(0),
                     memoryUsed(0), memoryFree(0), diskUsage(0),
                     diskTotal(0), diskUsed(0), diskFree(0),
                     processCount(0), loadAverage1(0), loadAverage5(0),
                     loadAverage15(0) {
        timestamp = system_clock::now();
        
        char buffer[256];
#ifdef _WIN32
        DWORD size = sizeof(buffer);
        GetComputerNameA(buffer, &size);
#else
        gethostname(buffer, sizeof(buffer));
#endif
        hostname = buffer;
    }
    
    std::string toJSON() const {
        std::ostringstream oss;
        
        auto time = system_clock::to_time_t(timestamp);
        
        oss << "{\n";
        oss << "  \"hostname\": \"" << hostname << "\",\n";
        oss << "  \"timestamp\": " << time << ",\n";
        oss << "  \"cpu\": {\n";
        oss << "    \"usage\": " << std::fixed << std::setprecision(2) 
            << cpuUsage << ",\n";
        oss << "    \"loadAvg1\": " << loadAverage1 << ",\n";
        oss << "    \"loadAvg5\": " << loadAverage5 << ",\n";
        oss << "    \"loadAvg15\": " << loadAverage15 << "\n";
        oss << "  },\n";
        oss << "  \"memory\": {\n";
        oss << "    \"usage\": " << memoryUsage << ",\n";
        oss << "    \"total\": " << memoryTotal << ",\n";
        oss << "    \"used\": " << memoryUsed << ",\n";
        oss << "    \"free\": " << memoryFree << "\n";
        oss << "  },\n";
        oss << "  \"disk\": {\n";
        oss << "    \"usage\": " << diskUsage << ",\n";
        oss << "    \"total\": " << diskTotal << ",\n";
        oss << "    \"used\": " << diskUsed << ",\n";
        oss << "    \"free\": " << diskFree << "\n";
        oss << "  },\n";
        oss << "  \"processes\": " << processCount << "\n";
        oss << "}";
        
        return oss.str();
    }
    
    std::string toCSV() const {
        std::ostringstream oss;
        auto time = system_clock::to_time_t(timestamp);
        
        oss << time << ","
            << hostname << ","
            << std::fixed << std::setprecision(2)
            << cpuUsage << ","
            << memoryUsage << ","
            << memoryTotal << ","
            << memoryUsed << ","
            << diskUsage << ","
            << diskTotal << ","
            << diskUsed << ","
            << processCount;
        
        return oss.str();
    }
    
    void print() const {
        std::cout << "\n=== System Metrics ===" << std::endl;
        std::cout << "Hostname: " << hostname << std::endl;
        std::cout << "Timestamp: " << formatTime(timestamp) << std::endl;
        std::cout << "\nCPU:" << std::endl;
        std::cout << "  Usage: " << std::fixed << std::setprecision(2) 
                 << cpuUsage << "%" << std::endl;
        std::cout << "  Load Avg (1/5/15): " << loadAverage1 << " / " 
                 << loadAverage5 << " / " << loadAverage15 << std::endl;
        
        std::cout << "\nMemory:" << std::endl;
        std::cout << "  Usage: " << memoryUsage << "%" << std::endl;
        std::cout << "  Total: " << formatBytes(memoryTotal) << std::endl;
        std::cout << "  Used:  " << formatBytes(memoryUsed) << std::endl;
        std::cout << "  Free:  " << formatBytes(memoryFree) << std::endl;
        
        std::cout << "\nDisk:" << std::endl;
        std::cout << "  Usage: " << diskUsage << "%" << std::endl;
        std::cout << "  Total: " << formatBytes(diskTotal) << std::endl;
        std::cout << "  Used:  " << formatBytes(diskUsed) << std::endl;
        std::cout << "  Free:  " << formatBytes(diskFree) << std::endl;
        
        std::cout << "\nProcesses: " << processCount << std::endl;
        std::cout << std::string(50, '=') << std::endl;
    }
    
private:
    std::string formatTime(const system_clock::time_point& tp) const {
        auto time = system_clock::to_time_t(tp);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
    
    std::string formatBytes(long long bytes) const {
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        int unit = 0;
        double size = static_cast<double>(bytes);
        
        while (size >= 1024 && unit < 4) {
            size /= 1024;
            unit++;
        }
        
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << size << " " << units[unit];
        return oss.str();
    }
};

// System Monitor
class SystemMonitor {
private:
#ifdef _WIN32
    ULARGE_INTEGER lastCPU, lastSysCPU, lastUserCPU;
    int numProcessors;
    HANDLE self;
#else
    unsigned long long lastTotalUser, lastTotalUserLow, lastTotalSys, lastTotalIdle;
#endif
    
    void initCPU() {
#ifdef _WIN32
        SYSTEM_INFO sysInfo;
        FILETIME ftime, fsys, fuser;
        
        GetSystemInfo(&sysInfo);
        numProcessors = sysInfo.dwNumberOfProcessors;
        
        GetSystemTimeAsFileTime(&ftime);
        memcpy(&lastCPU, &ftime, sizeof(FILETIME));
        
        self = GetCurrentProcess();
        GetProcessTimes(self, &ftime, &ftime, &fsys, &fuser);
        memcpy(&lastSysCPU, &fsys, sizeof(FILETIME));
        memcpy(&lastUserCPU, &fuser, sizeof(FILETIME));
#else
        std::ifstream file("/proc/stat");
        std::string line;
        std::getline(file, line);
        
        std::istringstream iss(line);
        std::string cpu;
        iss >> cpu >> lastTotalUser >> lastTotalUserLow >> lastTotalSys >> lastTotalIdle;
#endif
    }
    
public:
    SystemMonitor() {
        initCPU();
    }
    
    double getCPUUsage() {
#ifdef _WIN32
        FILETIME ftime, fsys, fuser;
        ULARGE_INTEGER now, sys, user;
        
        GetSystemTimeAsFileTime(&ftime);
        memcpy(&now, &ftime, sizeof(FILETIME));
        
        GetProcessTimes(self, &ftime, &ftime, &fsys, &fuser);
        memcpy(&sys, &fsys, sizeof(FILETIME));
        memcpy(&user, &fuser, sizeof(FILETIME));
        
        double percent = (sys.QuadPart - lastSysCPU.QuadPart) +
                        (user.QuadPart - lastUserCPU.QuadPart);
        percent /= (now.QuadPart - lastCPU.QuadPart);
        percent /= numProcessors;
        
        lastCPU = now;
        lastUserCPU = user;
        lastSysCPU = sys;
        
        return percent * 100;
#else
        std::ifstream file("/proc/stat");
        std::string line;
        std::getline(file, line);
        
        unsigned long long totalUser, totalUserLow, totalSys, totalIdle;
        std::istringstream iss(line);
        std::string cpu;
        iss >> cpu >> totalUser >> totalUserLow >> totalSys >> totalIdle;
        
        if (totalUser < lastTotalUser || totalUserLow < lastTotalUserLow ||
            totalSys < lastTotalSys || totalIdle < lastTotalIdle) {
            return 0.0;
        }
        
        unsigned long long total = (totalUser - lastTotalUser) + 
                                  (totalUserLow - lastTotalUserLow) +
                                  (totalSys - lastTotalSys);
        
        unsigned long long totalTime = total + (totalIdle - lastTotalIdle);
        
        double percent = total;
        percent /= totalTime;
        
        lastTotalUser = totalUser;
        lastTotalUserLow = totalUserLow;
        lastTotalSys = totalSys;
        lastTotalIdle = totalIdle;
        
        return percent * 100;
#endif
    }
    
    void getMemoryInfo(long long& total, long long& used, long long& free) {
#ifdef _WIN32
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);
        
        total = memInfo.ullTotalPhys;
        free = memInfo.ullAvailPhys;
        used = total - free;
#else
        struct sysinfo memInfo;
        sysinfo(&memInfo);
        
        total = memInfo.totalram * memInfo.mem_unit;
        free = memInfo.freeram * memInfo.mem_unit;
        used = total - free;
#endif
    }
    
    void getDiskInfo(long long& total, long long& used, long long& free) {
#ifdef _WIN32
        ULARGE_INTEGER freeBytesAvailable, totalBytes, totalFreeBytes;
        
        if (GetDiskFreeSpaceExA("C:\\", &freeBytesAvailable, &totalBytes, &totalFreeBytes)) {
            total = totalBytes.QuadPart;
            free = totalFreeBytes.QuadPart;
            used = total - free;
        }
#else
        struct statvfs stat;
        
        if (statvfs("/", &stat) == 0) {
            total = stat.f_blocks * stat.f_frsize;
            free = stat.f_bfree * stat.f_frsize;
            used = total - free;
        }
#endif
    }
    
    int getProcessCount() {
#ifdef _WIN32
        DWORD processes[1024], needed, processCount;
        
        if (EnumProcesses(processes, sizeof(processes), &needed)) {
            processCount = needed / sizeof(DWORD);
            return processCount;
        }
        return 0;
#else
        int count = 0;
        std::ifstream file("/proc/loadavg");
        std::string line;
        std::getline(file, line);
        
        std::istringstream iss(line);
        double load1, load5, load15;
        std::string running;
        iss >> load1 >> load5 >> load15 >> running;
        
        size_t pos = running.find('/');
        if (pos != std::string::npos) {
            count = std::stoi(running.substr(pos + 1));
        }
        
        return count;
#endif
    }
    
    void getLoadAverage(double& load1, double& load5, double& load15) {
#ifdef _WIN32
        // Windows doesn't have load average, use CPU usage approximation
        load1 = load5 = load15 = getCPUUsage() / 100.0;
#else
        std::ifstream file("/proc/loadavg");
        file >> load1 >> load5 >> load15;
#endif
    }
    
    SystemMetrics collectMetrics() {
        SystemMetrics metrics;
        
        metrics.cpuUsage = getCPUUsage();
        
        getMemoryInfo(metrics.memoryTotal, metrics.memoryUsed, metrics.memoryFree);
        metrics.memoryUsage = (static_cast<double>(metrics.memoryUsed) / 
                              metrics.memoryTotal) * 100;
        
        getDiskInfo(metrics.diskTotal, metrics.diskUsed, metrics.diskFree);
        metrics.diskUsage = (static_cast<double>(metrics.diskUsed) / 
                            metrics.diskTotal) * 100;
        
        metrics.processCount = getProcessCount();
        
        getLoadAverage(metrics.loadAverage1, metrics.loadAverage5, 
                      metrics.loadAverage15);
        
        return metrics;
    }
};

// Remote sender
class RemoteSender {
private:
    std::string serverAddress;
    int serverPort;
    bool useHTTP;
    
#ifdef _WIN32
    bool wsaInitialized;
#endif
    
    SOCKET connectToServer() {
#ifdef _WIN32
        if (!wsaInitialized) {
            WSADATA wsaData;
            wsaInitialized = (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0);
        }
#endif
        
        SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            throw std::runtime_error("Failed to create socket");
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        serverAddr.sin_addr.s_addr = inet_addr(serverAddress.c_str());
        
        if (connect(sock, (struct sockaddr*)&serverAddr, 
                   sizeof(serverAddr)) == SOCKET_ERROR) {
            closesocket(sock);
            throw std::runtime_error("Failed to connect to server");
        }
        
        return sock;
    }
    
public:
    RemoteSender(const std::string& addr, int port, bool http = false)
        : serverAddress(addr), serverPort(port), useHTTP(http) {
#ifdef _WIN32
        wsaInitialized = false;
#endif
    }
    
    ~RemoteSender() {
#ifdef _WIN32
        if (wsaInitialized) {
            WSACleanup();
        }
#endif
    }
    
    bool sendMetrics(const SystemMetrics& metrics) {
        try {
            SOCKET sock = connectToServer();
            
            std::string data = metrics.toJSON();
            
            if (useHTTP) {
                std::ostringstream request;
                request << "POST /metrics HTTP/1.1\r\n";
                request << "Host: " << serverAddress << "\r\n";
                request << "Content-Type: application/json\r\n";
                request << "Content-Length: " << data.length() << "\r\n";
                request << "\r\n";
                request << data;
                
                data = request.str();
            }
            
            send(sock, data.c_str(), data.length(), 0);
            
            char buffer[1024];
            int bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0);
            
            closesocket(sock);
            
            if (bytesReceived > 0) {
                buffer[bytesReceived] = '\0';
                std::cout << "Server response: " << buffer << std::endl;
            }
            
            return true;
            
        } catch (const std::exception& e) {
            std::cerr << "Error sending metrics: " << e.what() << std::endl;
            return false;
        }
    }
};

// Monitoring daemon
class MonitoringDaemon {
private:
    SystemMonitor monitor;
    RemoteSender* sender;
    
    std::atomic<bool> running;
    std::thread monitorThread;
    
    int collectionInterval;
    bool saveToFile;
    std::string logFile;
    
    std::mutex metricsMutex;
    std::queue<SystemMetrics> metricsQueue;
    int maxQueueSize;
    
    std::atomic<int> totalCollections;
    std::atomic<int> successfulSends;
    std::atomic<int> failedSends;
    
    void monitorLoop() {
        while (running) {
            try {
                SystemMetrics metrics = monitor.collectMetrics();
                
                {
                    std::lock_guard<std::mutex> lock(metricsMutex);
                    metricsQueue.push(metrics);
                    
                    if (metricsQueue.size() > maxQueueSize) {
                        metricsQueue.pop();
                    }
                }
                
                totalCollections++;
                
                std::cout << "[" << getCurrentTime() << "] Collected metrics" 
                         << std::endl;
                
                if (saveToFile) {
                    saveMetrics(metrics);
                }
                
                if (sender) {
                    if (sender->sendMetrics(metrics)) {
                        successfulSends++;
                        std::cout << "[" << getCurrentTime() 
                                 << "] Metrics sent successfully" << std::endl;
                    } else {
                        failedSends++;
                    }
                }
                
            } catch (const std::exception& e) {
                std::cerr << "Error in monitor loop: " << e.what() << std::endl;
            }
            
            std::this_thread::sleep_for(seconds(collectionInterval));
        }
    }
    
    void saveMetrics(const SystemMetrics& metrics) {
        std::ofstream file(logFile, std::ios::app);
        if (file.is_open()) {
            file << metrics.toCSV() << std::endl;
            file.close();
        }
    }
    
    std::string getCurrentTime() const {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S");
        return oss.str();
    }
    
public:
    MonitoringDaemon(int interval = 5, bool saveFile = true,
                     const std::string& file = "metrics.csv")
        : sender(nullptr), running(false), collectionInterval(interval),
          saveToFile(saveFile), logFile(file), maxQueueSize(100),
          totalCollections(0), successfulSends(0), failedSends(0) {}
    
    ~MonitoringDaemon() {
        stop();
        if (sender) {
            delete sender;
        }
    }
    
    void setRemoteServer(const std::string& address, int port, bool useHTTP = false) {
        if (sender) {
            delete sender;
        }
        sender = new RemoteSender(address, port, useHTTP);
    }
    
    void start() {
        if (running) return;
        
        running = true;
        
        if (saveToFile) {
            std::ofstream file(logFile);
            file << "timestamp,hostname,cpu_usage,memory_usage,memory_total,"
                 << "memory_used,disk_usage,disk_total,disk_used,processes\n";
            file.close();
        }
        
        monitorThread = std::thread(&MonitoringDaemon::monitorLoop, this);
        
        std::cout << "[" << getCurrentTime() << "] Monitoring daemon started" 
                 << std::endl;
        std::cout << "Collection interval: " << collectionInterval << " seconds" 
                 << std::endl;
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        
        if (monitorThread.joinable()) {
            monitorThread.join();
        }
        
        std::cout << "[" << getCurrentTime() << "] Monitoring daemon stopped" 
                 << std::endl;
    }
    
    SystemMetrics getCurrentMetrics() {
        return monitor.collectMetrics();
    }
    
    std::vector<SystemMetrics> getRecentMetrics(int count = 10) {
        std::lock_guard<std::mutex> lock(metricsMutex);
        
        std::vector<SystemMetrics> recent;
        std::queue<SystemMetrics> temp = metricsQueue;
        
        while (!temp.empty() && recent.size() < count) {
            recent.push_back(temp.front());
            temp.pop();
        }
        
        return recent;
    }
    
    void printStatistics() {
        std::cout << "\n=== Monitoring Statistics ===" << std::endl;
        std::cout << "Total Collections: " << totalCollections.load() << std::endl;
        std::cout << "Successful Sends: " << successfulSends.load() << std::endl;
        std::cout << "Failed Sends: " << failedSends.load() << std::endl;
        std::cout << "Queue Size: " << metricsQueue.size() << std::endl;
        std::cout << std::endl;
    }
    
    bool isRunning() const {
        return running.load();
    }
};

// Simple monitoring server
class MonitoringServer {
private:
    int port;
    SOCKET serverSocket;
    std::atomic<bool> running;
    std::thread serverThread;
    std::vector<std::thread> clientThreads;
    
    std::vector<SystemMetrics> receivedMetrics;
    std::mutex metricsMutex;
    
    void handleClient(SOCKET clientSocket) {
        char buffer[4096];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            
            std::cout << "\n=== Received Metrics ===" << std::endl;
            std::cout << buffer << std::endl;
            std::cout << std::string(50, '=') << std::endl;
            
            std::string response = "OK";
            send(clientSocket, response.c_str(), response.length(), 0);
        }
        
        closesocket(clientSocket);
    }
    
    void serverLoop() {
        while (running) {
            struct sockaddr_in clientAddr;
            socklen_t clientAddrLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket,
                                        (struct sockaddr*)&clientAddr,
                                        &clientAddrLen);
            
            if (clientSocket != INVALID_SOCKET) {
                clientThreads.emplace_back(&MonitoringServer::handleClient,
                                          this, clientSocket);
            }
        }
    }
    
public:
    MonitoringServer(int p) : port(p), running(false) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
        
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR,
                  (const char*)&opt, sizeof(opt));
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr));
        listen(serverSocket, 10);
    }
    
    ~MonitoringServer() {
        stop();
        closesocket(serverSocket);
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    void start() {
        running = true;
        serverThread = std::thread(&MonitoringServer::serverLoop, this);
        std::cout << "Monitoring server listening on port " << port << std::endl;
    }
    
    void stop() {
        running = false;
        
        if (serverThread.joinable()) {
            serverThread.join();
        }
        
        for (auto& thread : clientThreads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
    }
};

int main(int argc, char* argv[]) {
    std::cout << "=== System Monitoring Tool ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "server") {
        int port = (argc > 2) ? std::stoi(argv[2]) : 8888;
        
        MonitoringServer server(port);
        server.start();
        
        std::cout << "\nPress Enter to stop server..." << std::endl;
        std::cin.get();
        
        server.stop();
        
    } else {
        std::cout << "1. Monitor locally" << std::endl;
        std::cout << "2. Monitor and send to remote server" << std::endl;
        std::cout << "3. Single metrics collection" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 3) {
            SystemMonitor monitor;
            SystemMetrics metrics = monitor.collectMetrics();
            metrics.print();
            
        } else {
            std::cout << "Collection interval (seconds): ";
            int interval;
            std::cin >> interval;
            std::cin.ignore();
            
            MonitoringDaemon daemon(interval);
            
            if (choice == 2) {
                std::cout << "Server address: ";
                std::string address;
                std::getline(std::cin, address);
                
                std::cout << "Server port: ";
                int port;
                std::cin >> port;
                std::cin.ignore();
                
                daemon.setRemoteServer(address, port);
            }
            
            daemon.start();
            
            std::cout << "\nCommands:" << std::endl;
            std::cout << "  current - Show current metrics" << std::endl;
            std::cout << "  stats   - Show statistics" << std::endl;
            std::cout << "  quit    - Stop monitoring" << std::endl;
            
            std::string command;
            while (daemon.isRunning()) {
                std::cout << "\n> ";
                std::getline(std::cin, command);
                
                if (command == "current") {
                    SystemMetrics metrics = daemon.getCurrentMetrics();
                    metrics.print();
                } else if (command == "stats") {
                    daemon.printStatistics();
                } else if (command == "quit") {
                    daemon.stop();
                    break;
                }
            }
        }
    }
    
    std::cout << "\n=== Monitoring completed! ===" << std::endl;
    
    return 0;
}