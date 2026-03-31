// ============================================
// SYSTEM PROCESS MONITOR
// ============================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <iomanip>
#include <thread>
#include <chrono>
#include <cstring>

#ifdef _WIN32
    #include <windows.h>
    #include <psapi.h>
    #include <tlhelp32.h>
    #pragma comment(lib, "psapi.lib")
#else
    #include <unistd.h>
    #include <sys/types.h>
    #include <sys/sysinfo.h>
    #include <dirent.h>
#endif

// ============================================
// PROCESS INFORMATION STRUCTURE
// ============================================

struct ProcessInfo {
    int pid;
    std::string name;
    double cpuPercent;
    unsigned long memoryKB;
    unsigned long memoryMB;
    
    // For CPU calculation
    unsigned long long utime;
    unsigned long long stime;
    unsigned long long totalTime;
    
    ProcessInfo() : pid(0), cpuPercent(0.0), memoryKB(0), memoryMB(0),
                    utime(0), stime(0), totalTime(0) {}
};

// ============================================
// SYSTEM MONITOR CLASS (LINUX)
// ============================================

#ifndef _WIN32

class SystemMonitor {
private:
    std::map<int, ProcessInfo> previousProcesses;
    unsigned long long previousTotalCPU;
    
    // Read /proc/stat to get total CPU time
    unsigned long long getTotalCPUTime() {
        std::ifstream file("/proc/stat");
        std::string line;
        std::getline(file, line);
        
        std::istringstream iss(line);
        std::string cpu;
        unsigned long long user, nice, system, idle, iowait, irq, softirq, steal;
        
        iss >> cpu >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal;
        
        return user + nice + system + idle + iowait + irq + softirq + steal;
    }
    
    // Read process information from /proc/[pid]/stat
    bool readProcessStat(int pid, ProcessInfo& info) {
        std::string statPath = "/proc/" + std::to_string(pid) + "/stat";
        std::ifstream file(statPath);
        
        if (!file.is_open()) {
            return false;
        }
        
        std::string line;
        std::getline(file, line);
        
        // Parse the stat file
        size_t start = line.find('(');
        size_t end = line.rfind(')');
        
        if (start == std::string::npos || end == std::string::npos) {
            return false;
        }
        
        info.name = line.substr(start + 1, end - start - 1);
        
        std::istringstream iss(line.substr(end + 2));
        
        char state;
        int ppid, pgrp, session, tty_nr, tpgid;
        unsigned int flags;
        unsigned long minflt, cminflt, majflt, cmajflt;
        
        iss >> state >> ppid >> pgrp >> session >> tty_nr >> tpgid >> flags
            >> minflt >> cminflt >> majflt >> cmajflt
            >> info.utime >> info.stime;
        
        info.totalTime = info.utime + info.stime;
        info.pid = pid;
        
        return true;
    }
    
    // Read process memory from /proc/[pid]/status
    bool readProcessMemory(int pid, ProcessInfo& info) {
        std::string statusPath = "/proc/" + std::to_string(pid) + "/status";
        std::ifstream file(statusPath);
        
        if (!file.is_open()) {
            return false;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            if (line.find("VmRSS:") == 0) {
                std::istringstream iss(line);
                std::string label;
                iss >> label >> info.memoryKB;
                info.memoryMB = info.memoryKB / 1024;
                return true;
            }
        }
        
        return false;
    }
    
    // Calculate CPU percentage
    void calculateCPU(ProcessInfo& current) {
        unsigned long long totalCPU = getTotalCPUTime();
        
        auto it = previousProcesses.find(current.pid);
        if (it != previousProcesses.end()) {
            ProcessInfo& prev = it->second;
            
            unsigned long long processDiff = current.totalTime - prev.totalTime;
            unsigned long long totalDiff = totalCPU - previousTotalCPU;
            
            if (totalDiff > 0) {
                current.cpuPercent = (100.0 * processDiff) / totalDiff;
            }
        }
        
        previousTotalCPU = totalCPU;
    }
    
public:
    SystemMonitor() : previousTotalCPU(0) {
        previousTotalCPU = getTotalCPUTime();
    }
    
    std::vector<ProcessInfo> getAllProcesses() {
        std::vector<ProcessInfo> processes;
        
        DIR* dir = opendir("/proc");
        if (!dir) {
            return processes;
        }
        
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            // Check if directory name is a number (PID)
            if (entry->d_type == DT_DIR) {
                int pid = atoi(entry->d_name);
                if (pid > 0) {
                    ProcessInfo info;
                    
                    if (readProcessStat(pid, info) && readProcessMemory(pid, info)) {
                        calculateCPU(info);
                        processes.push_back(info);
                        previousProcesses[pid] = info;
                    }
                }
            }
        }
        
        closedir(dir);
        return processes;
    }
    
    void getSystemInfo(unsigned long& totalMemMB, unsigned long& freeMemMB, 
                       double& cpuUsage) {
        struct sysinfo si;
        sysinfo(&si);
        
        totalMemMB = si.totalram / (1024 * 1024);
        freeMemMB = si.freeram / (1024 * 1024);
        
        // Simple CPU usage calculation
        std::ifstream file("/proc/stat");
        std::string line;
        std::getline(file, line);
        
        std::istringstream iss(line);
        std::string cpu;
        unsigned long long user, nice, system, idle;
        
        iss >> cpu >> user >> nice >> system >> idle;
        
        unsigned long long total = user + nice + system + idle;
        unsigned long long busy = user + nice + system;
        
        cpuUsage = (100.0 * busy) / total;
    }
};

#else

// ============================================
// SYSTEM MONITOR CLASS (WINDOWS)
// ============================================

class SystemMonitor {
private:
    std::map<DWORD, ULARGE_INTEGER> previousCPUTimes;
    ULARGE_INTEGER previousSystemTime;
    
    ULARGE_INTEGER FileTimeToULargeInteger(const FILETIME& ft) {
        ULARGE_INTEGER uli;
        uli.LowPart = ft.dwLowDateTime;
        uli.HighPart = ft.dwHighDateTime;
        return uli;
    }
    
public:
    SystemMonitor() {
        FILETIME idleTime, kernelTime, userTime;
        GetSystemTimes(&idleTime, &kernelTime, &userTime);
        
        ULARGE_INTEGER kernel = FileTimeToULargeInteger(kernelTime);
        ULARGE_INTEGER user = FileTimeToULargeInteger(userTime);
        previousSystemTime.QuadPart = kernel.QuadPart + user.QuadPart;
    }
    
    std::vector<ProcessInfo> getAllProcesses() {
        std::vector<ProcessInfo> processes;
        
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return processes;
        }
        
        PROCESSENTRY32 pe32;
        pe32.dwSize = sizeof(PROCESSENTRY32);
        
        if (Process32First(snapshot, &pe32)) {
            do {
                ProcessInfo info;
                info.pid = pe32.th32ProcessID;
                
                // Convert process name from wide char to string
                char processName[MAX_PATH];
                wcstombs(processName, pe32.szExeFile, MAX_PATH);
                info.name = processName;
                
                // Open process to get more details
                HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, 
                                             FALSE, pe32.th32ProcessID);
                
                if (hProcess) {
                    // Get memory info
                    PROCESS_MEMORY_COUNTERS pmc;
                    if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
                        info.memoryKB = pmc.WorkingSetSize / 1024;
                        info.memoryMB = info.memoryKB / 1024;
                    }
                    
                    // Get CPU time
                    FILETIME creationTime, exitTime, kernelTime, userTime;
                    if (GetProcessTimes(hProcess, &creationTime, &exitTime, 
                                       &kernelTime, &userTime)) {
                        ULARGE_INTEGER kernel = FileTimeToULargeInteger(kernelTime);
                        ULARGE_INTEGER user = FileTimeToULargeInteger(userTime);
                        ULARGE_INTEGER totalTime;
                        totalTime.QuadPart = kernel.QuadPart + user.QuadPart;
                        
                        // Calculate CPU percentage
                        auto it = previousCPUTimes.find(info.pid);
                        if (it != previousCPUTimes.end()) {
                            ULONGLONG processDiff = totalTime.QuadPart - it->second.QuadPart;
                            
                            FILETIME sysIdle, sysKernel, sysUser;
                            GetSystemTimes(&sysIdle, &sysKernel, &sysUser);
                            
                            ULARGE_INTEGER sysK = FileTimeToULargeInteger(sysKernel);
                            ULARGE_INTEGER sysU = FileTimeToULargeInteger(sysUser);
                            ULARGE_INTEGER currentSystemTime;
                            currentSystemTime.QuadPart = sysK.QuadPart + sysU.QuadPart;
                            
                            ULONGLONG systemDiff = currentSystemTime.QuadPart - 
                                                  previousSystemTime.QuadPart;
                            
                            if (systemDiff > 0) {
                                info.cpuPercent = (100.0 * processDiff) / systemDiff;
                            }
                        }
                        
                        previousCPUTimes[info.pid] = totalTime;
                    }
                    
                    CloseHandle(hProcess);
                }
                
                processes.push_back(info);
                
            } while (Process32Next(snapshot, &pe32));
        }
        
        CloseHandle(snapshot);
        
        // Update system time
        FILETIME idleTime, kernelTime, userTime;
        GetSystemTimes(&idleTime, &kernelTime, &userTime);
        ULARGE_INTEGER kernel = FileTimeToULargeInteger(kernelTime);
        ULARGE_INTEGER user = FileTimeToULargeInteger(userTime);
        previousSystemTime.QuadPart = kernel.QuadPart + user.QuadPart;
        
        return processes;
    }
    
    void getSystemInfo(unsigned long& totalMemMB, unsigned long& freeMemMB, 
                       double& cpuUsage) {
        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);
        
        totalMemMB = memInfo.ullTotalPhys / (1024 * 1024);
        freeMemMB = memInfo.ullAvailPhys / (1024 * 1024);
        cpuUsage = 100.0 - memInfo.dwMemoryLoad;
    }
};

#endif

// ============================================
// PROCESS MONITOR
// ============================================

class ProcessMonitor {
private:
    SystemMonitor monitor;
    
    void clearScreen() {
#ifdef _WIN32
        system("cls");
#else
        system("clear");
#endif
    }
    
    std::string formatMemory(unsigned long mb) {
        std::ostringstream oss;
        if (mb >= 1024) {
            oss << std::fixed << std::setprecision(2) << (mb / 1024.0) << " GB";
        } else {
            oss << mb << " MB";
        }
        return oss.str();
    }
    
    void printHeader() {
        std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           SYSTEM PROCESS MONITOR - TOP 5 CONSUMERS             ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    }
    
    void printSystemInfo() {
        unsigned long totalMem, freeMem;
        double cpuUsage;
        
        monitor.getSystemInfo(totalMem, freeMem, cpuUsage);
        
        unsigned long usedMem = totalMem - freeMem;
        double memPercent = (100.0 * usedMem) / totalMem;
        
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        
        std::cout << "\n📅 " << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S") << std::endl;
        std::cout << "\n💻 System Overview:" << std::endl;
        std::cout << "   Total Memory: " << formatMemory(totalMem) << std::endl;
        std::cout << "   Used Memory:  " << formatMemory(usedMem) 
                  << " (" << std::fixed << std::setprecision(1) << memPercent << "%)" << std::endl;
        std::cout << "   Free Memory:  " << formatMemory(freeMem) << std::endl;
        std::cout << std::endl;
    }
    
    void printTopProcesses(const std::vector<ProcessInfo>& processes, 
                          const std::string& title, bool sortByCPU) {
        std::cout << "\n" << title << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        std::cout << std::left << std::setw(8) << "PID"
                  << std::setw(30) << "Process Name"
                  << std::right << std::setw(12) << "CPU %"
                  << std::setw(15) << "Memory (MB)"
                  << std::setw(15) << "Memory %" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        unsigned long totalMem, freeMem;
        double cpuUsage;
        monitor.getSystemInfo(totalMem, freeMem, cpuUsage);
        
        for (size_t i = 0; i < std::min(size_t(5), processes.size()); i++) {
            const auto& proc = processes[i];
            double memPercent = (100.0 * proc.memoryMB) / totalMem;
            
            std::cout << std::left << std::setw(8) << proc.pid
                      << std::setw(30) << proc.name.substr(0, 28)
                      << std::right << std::fixed << std::setprecision(2)
                      << std::setw(12) << proc.cpuPercent
                      << std::setw(15) << proc.memoryMB
                      << std::setw(14) << memPercent << "%" << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
public:
    void run(int intervalSeconds = 10, int iterations = -1) {
        int count = 0;
        
        while (iterations == -1 || count < iterations) {
            clearScreen();
            printHeader();
            printSystemInfo();
            
            auto processes = monitor.getAllProcesses();
            
            // Sort by CPU usage
            auto cpuSorted = processes;
            std::sort(cpuSorted.begin(), cpuSorted.end(),
                     [](const ProcessInfo& a, const ProcessInfo& b) {
                         return a.cpuPercent > b.cpuPercent;
                     });
            
            printTopProcesses(cpuSorted, "🔥 TOP 5 CPU CONSUMERS:", true);
            
            // Sort by memory usage
            auto memSorted = processes;
            std::sort(memSorted.begin(), memSorted.end(),
                     [](const ProcessInfo& a, const ProcessInfo& b) {
                         return a.memoryMB > b.memoryMB;
                     });
            
            printTopProcesses(memSorted, "\n💾 TOP 5 MEMORY CONSUMERS:", false);
            
            std::cout << "\n⏱️  Refreshing in " << intervalSeconds 
                      << " seconds... (Press Ctrl+C to exit)" << std::endl;
            
            std::this_thread::sleep_for(std::chrono::seconds(intervalSeconds));
            count++;
        }
    }
    
    void runOnce() {
        printHeader();
        printSystemInfo();
        
        auto processes = monitor.getAllProcesses();
        
        auto cpuSorted = processes;
        std::sort(cpuSorted.begin(), cpuSorted.end(),
                 [](const ProcessInfo& a, const ProcessInfo& b) {
                     return a.cpuPercent > b.cpuPercent;
                 });
        
        printTopProcesses(cpuSorted, "🔥 TOP 5 CPU CONSUMERS:", true);
        
        auto memSorted = processes;
        std::sort(memSorted.begin(), memSorted.end(),
                 [](const ProcessInfo& a, const ProcessInfo& b) {
                     return a.memoryMB > b.memoryMB;
                 });
        
        printTopProcesses(memSorted, "\n💾 TOP 5 MEMORY CONSUMERS:", false);
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    ProcessMonitor monitor;
    
    if (argc > 1 && std::string(argv[1]) == "--once") {
        monitor.runOnce();
    } else {
        int interval = 10;
        if (argc > 1) {
            interval = std::atoi(argv[1]);
            if (interval < 1) interval = 10;
        }
        
        std::cout << "Starting process monitor (interval: " << interval << " seconds)..." << std::endl;
        std::this_thread::sleep_for(std::chrono::seconds(2));
        
        monitor.run(interval);
    }
    
    return 0;
}