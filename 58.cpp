// ============================================
// PROCESS MEMORY READER AND HOOKING TOOL
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <iomanip>
#include <thread>
#include <atomic>
#include <map>
#include <sstream>

#ifdef _WIN32
    #include <windows.h>
    #include <tlhelp32.h>
    #include <psapi.h>
#else
    #include <sys/ptrace.h>
    #include <sys/wait.h>
    #include <sys/types.h>
    #include <unistd.h>
    #include <dirent.h>
    #include <fstream>
#endif

// ============================================
// MEMORY REGION STRUCTURE
// ============================================

struct MemoryRegion {
    uintptr_t baseAddress;
    size_t size;
    std::string protection;
    std::string type;
    
    void print() const {
        std::cout << "  0x" << std::hex << std::setw(16) << std::setfill('0') 
                  << baseAddress << std::dec
                  << "  Size: " << std::setw(10) << size << " bytes"
                  << "  Protection: " << std::setw(10) << protection
                  << "  Type: " << type << std::endl;
    }
};

// ============================================
// PROCESS INFO
// ============================================

struct ProcessInfo {
    int pid;
    std::string name;
    
    void print() const {
        std::cout << "  PID: " << std::setw(8) << pid 
                  << "  Name: " << name << std::endl;
    }
};

// ============================================
// MEMORY READER CLASS (WINDOWS)
// ============================================

#ifdef _WIN32

class ProcessMemoryReader {
private:
    DWORD processId;
    HANDLE processHandle;
    bool attached;
    
    std::string getProtectionString(DWORD protect) {
        if (protect & PAGE_EXECUTE_READWRITE) return "RWX";
        if (protect & PAGE_EXECUTE_READ) return "R-X";
        if (protect & PAGE_EXECUTE_WRITECOPY) return "RWC";
        if (protect & PAGE_READWRITE) return "RW-";
        if (protect & PAGE_READONLY) return "R--";
        if (protect & PAGE_WRITECOPY) return "WC-";
        if (protect & PAGE_NOACCESS) return "---";
        return "???";
    }
    
    std::string getTypeString(DWORD type) {
        if (type & MEM_IMAGE) return "Image";
        if (type & MEM_MAPPED) return "Mapped";
        if (type & MEM_PRIVATE) return "Private";
        return "Unknown";
    }
    
public:
    ProcessMemoryReader() : processId(0), processHandle(NULL), attached(false) {}
    
    ~ProcessMemoryReader() {
        detach();
    }
    
    static std::vector<ProcessInfo> listProcesses() {
        std::vector<ProcessInfo> processes;
        
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot == INVALID_HANDLE_VALUE) {
            return processes;
        }
        
        PROCESSENTRY32 entry;
        entry.dwSize = sizeof(PROCESSENTRY32);
        
        if (Process32First(snapshot, &entry)) {
            do {
                ProcessInfo info;
                info.pid = entry.th32ProcessID;
                
                // Convert wide string to regular string
                char name[MAX_PATH];
                WideCharToMultiByte(CP_UTF8, 0, entry.szExeFile, -1, name, MAX_PATH, NULL, NULL);
                info.name = name;
                
                processes.push_back(info);
            } while (Process32Next(snapshot, &entry));
        }
        
        CloseHandle(snapshot);
        
        return processes;
    }
    
    bool attach(DWORD pid) {
        processId = pid;
        
        processHandle = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, 
                                    FALSE, processId);
        
        if (processHandle == NULL) {
            std::cerr << "❌ Failed to open process " << pid << std::endl;
            std::cerr << "   Error code: " << GetLastError() << std::endl;
            std::cerr << "   Make sure you have administrator privileges" << std::endl;
            return false;
        }
        
        attached = true;
        std::cout << "✅ Attached to process " << pid << std::endl;
        
        return true;
    }
    
    void detach() {
        if (attached && processHandle != NULL) {
            CloseHandle(processHandle);
            processHandle = NULL;
            attached = false;
            std::cout << "✅ Detached from process" << std::endl;
        }
    }
    
    std::vector<MemoryRegion> getMemoryRegions() {
        std::vector<MemoryRegion> regions;
        
        if (!attached) {
            std::cerr << "❌ Not attached to any process" << std::endl;
            return regions;
        }
        
        MEMORY_BASIC_INFORMATION mbi;
        uintptr_t address = 0;
        
        while (VirtualQueryEx(processHandle, (LPCVOID)address, &mbi, sizeof(mbi))) {
            if (mbi.State == MEM_COMMIT) {
                MemoryRegion region;
                region.baseAddress = (uintptr_t)mbi.BaseAddress;
                region.size = mbi.RegionSize;
                region.protection = getProtectionString(mbi.Protect);
                region.type = getTypeString(mbi.Type);
                
                regions.push_back(region);
            }
            
            address = (uintptr_t)mbi.BaseAddress + mbi.RegionSize;
        }
        
        return regions;
    }
    
    bool readMemory(uintptr_t address, void* buffer, size_t size) {
        if (!attached) {
            std::cerr << "❌ Not attached to any process" << std::endl;
            return false;
        }
        
        SIZE_T bytesRead;
        BOOL result = ReadProcessMemory(processHandle, (LPCVOID)address, 
                                       buffer, size, &bytesRead);
        
        if (!result || bytesRead != size) {
            std::cerr << "❌ Failed to read memory at 0x" << std::hex << address << std::dec << std::endl;
            return false;
        }
        
        return true;
    }
    
    template<typename T>
    bool readValue(uintptr_t address, T& value) {
        return readMemory(address, &value, sizeof(T));
    }
    
    std::string readString(uintptr_t address, size_t maxLength = 256) {
        std::vector<char> buffer(maxLength);
        
        if (!readMemory(address, buffer.data(), maxLength)) {
            return "";
        }
        
        // Find null terminator
        size_t length = 0;
        for (size_t i = 0; i < maxLength; i++) {
            if (buffer[i] == '\0') {
                length = i;
                break;
            }
        }
        
        return std::string(buffer.data(), length);
    }
    
    std::vector<uintptr_t> scanForValue(int value) {
        std::vector<uintptr_t> addresses;
        
        std::cout << "🔍 Scanning for value: " << value << std::endl;
        
        auto regions = getMemoryRegions();
        
        for (const auto& region : regions) {
            // Only scan readable regions
            if (region.protection.find('R') == std::string::npos) {
                continue;
            }
            
            // Skip very large regions
            if (region.size > 100 * 1024 * 1024) {
                continue;
            }
            
            std::vector<char> buffer(region.size);
            
            if (!readMemory(region.baseAddress, buffer.data(), region.size)) {
                continue;
            }
            
            // Scan for integer value
            for (size_t i = 0; i <= region.size - sizeof(int); i += sizeof(int)) {
                int* ptr = reinterpret_cast<int*>(&buffer[i]);
                if (*ptr == value) {
                    addresses.push_back(region.baseAddress + i);
                }
            }
        }
        
        std::cout << "✅ Found " << addresses.size() << " matches" << std::endl;
        
        return addresses;
    }
    
    void hexDump(uintptr_t address, size_t size) {
        std::vector<unsigned char> buffer(size);
        
        if (!readMemory(address, buffer.data(), size)) {
            return;
        }
        
        std::cout << "\n📊 Hex Dump at 0x" << std::hex << address << std::dec << ":" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (size_t i = 0; i < size; i += 16) {
            std::cout << std::hex << std::setw(8) << std::setfill('0') 
                      << (address + i) << ":  ";
            
            // Hex values
            for (size_t j = 0; j < 16 && (i + j) < size; j++) {
                std::cout << std::hex << std::setw(2) << std::setfill('0') 
                          << (int)buffer[i + j] << " ";
                
                if (j == 7) std::cout << " ";
            }
            
            // Padding
            for (size_t j = size - i; j < 16; j++) {
                std::cout << "   ";
                if (j == 7) std::cout << " ";
            }
            
            std::cout << " |";
            
            // ASCII representation
            for (size_t j = 0; j < 16 && (i + j) < size; j++) {
                unsigned char c = buffer[i + j];
                std::cout << (isprint(c) ? (char)c : '.');
            }
            
            std::cout << "|" << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << std::dec;
    }
    
    void monitorAddress(uintptr_t address, int intervalMs = 1000) {
        std::cout << "\n👁️  Monitoring address 0x" << std::hex << address << std::dec << std::endl;
        std::cout << "Press Ctrl+C to stop..." << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        int previousValue = 0;
        readValue(address, previousValue);
        
        for (int i = 0; i < 60; i++) { // Monitor for 60 iterations
            std::this_thread::sleep_for(std::chrono::milliseconds(intervalMs));
            
            int currentValue;
            if (readValue(address, currentValue)) {
                if (currentValue != previousValue) {
                    std::cout << "🔄 Value changed: " << previousValue 
                              << " → " << currentValue << std::endl;
                    previousValue = currentValue;
                } else {
                    std::cout << "📊 Current value: " << currentValue << std::endl;
                }
            }
        }
    }
};

#else // Linux implementation

class ProcessMemoryReader {
private:
    pid_t processId;
    bool attached;
    
public:
    ProcessMemoryReader() : processId(0), attached(false) {}
    
    ~ProcessMemoryReader() {
        detach();
    }
    
    static std::vector<ProcessInfo> listProcesses() {
        std::vector<ProcessInfo> processes;
        
        DIR* dir = opendir("/proc");
        if (!dir) return processes;
        
        struct dirent* entry;
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_type != DT_DIR) continue;
            
            int pid = atoi(entry->d_name);
            if (pid <= 0) continue;
            
            std::string cmdlinePath = "/proc/" + std::string(entry->d_name) + "/cmdline";
            std::ifstream cmdlineFile(cmdlinePath);
            
            if (cmdlineFile.is_open()) {
                std::string cmdline;
                std::getline(cmdlineFile, cmdline, '\0');
                
                ProcessInfo info;
                info.pid = pid;
                info.name = cmdline.empty() ? "[unknown]" : cmdline;
                
                processes.push_back(info);
            }
        }
        
        closedir(dir);
        
        return processes;
    }
    
    bool attach(pid_t pid) {
        processId = pid;
        
        if (ptrace(PTRACE_ATTACH, pid, NULL, NULL) == -1) {
            std::cerr << "❌ Failed to attach to process " << pid << std::endl;
            std::cerr << "   Make sure you have appropriate permissions" << std::endl;
            return false;
        }
        
        waitpid(pid, NULL, 0);
        
        attached = true;
        std::cout << "✅ Attached to process " << pid << std::endl;
        
        return true;
    }
    
    void detach() {
        if (attached) {
            ptrace(PTRACE_DETACH, processId, NULL, NULL);
            attached = false;
            std::cout << "✅ Detached from process" << std::endl;
        }
    }
    
    std::vector<MemoryRegion> getMemoryRegions() {
        std::vector<MemoryRegion> regions;
        
        if (!attached) {
            std::cerr << "❌ Not attached to any process" << std::endl;
            return regions;
        }
        
        std::string mapsPath = "/proc/" + std::to_string(processId) + "/maps";
        std::ifstream mapsFile(mapsPath);
        
        if (!mapsFile.is_open()) {
            std::cerr << "❌ Failed to read memory maps" << std::endl;
            return regions;
        }
        
        std::string line;
        while (std::getline(mapsFile, line)) {
            std::istringstream iss(line);
            
            std::string addressRange, perms, offset, dev, inode, pathname;
            iss >> addressRange >> perms >> offset >> dev >> inode;
            std::getline(iss, pathname);
            
            // Parse address range
            size_t dashPos = addressRange.find('-');
            if (dashPos == std::string::npos) continue;
            
            uintptr_t start = std::stoull(addressRange.substr(0, dashPos), nullptr, 16);
            uintptr_t end = std::stoull(addressRange.substr(dashPos + 1), nullptr, 16);
            
            MemoryRegion region;
            region.baseAddress = start;
            region.size = end - start;
            region.protection = perms;
            region.type = pathname.empty() ? "Anonymous" : "Mapped";
            
            regions.push_back(region);
        }
        
        return regions;
    }
    
    bool readMemory(uintptr_t address, void* buffer, size_t size) {
        if (!attached) {
            std::cerr << "❌ Not attached to any process" << std::endl;
            return false;
        }
        
        std::string memPath = "/proc/" + std::to_string(processId) + "/mem";
        std::ifstream memFile(memPath, std::ios::binary);
        
        if (!memFile.is_open()) {
            return false;
        }
        
        memFile.seekg(address);
        memFile.read((char*)buffer, size);
        
        return memFile.gcount() == (std::streamsize)size;
    }
    
    template<typename T>
    bool readValue(uintptr_t address, T& value) {
        return readMemory(address, &value, sizeof(T));
    }
    
    void hexDump(uintptr_t address, size_t size) {
        std::vector<unsigned char> buffer(size);
        
        if (!readMemory(address, buffer.data(), size)) {
            std::cerr << "❌ Failed to read memory" << std::endl;
            return;
        }
        
        std::cout << "\n📊 Hex Dump at 0x" << std::hex << address << std::dec << ":" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (size_t i = 0; i < size; i += 16) {
            std::cout << std::hex << std::setw(8) << std::setfill('0') 
                      << (address + i) << ":  ";
            
            for (size_t j = 0; j < 16 && (i + j) < size; j++) {
                std::cout << std::hex << std::setw(2) << std::setfill('0') 
                          << (int)buffer[i + j] << " ";
                if (j == 7) std::cout << " ";
            }
            
            for (size_t j = size - i; j < 16; j++) {
                std::cout << "   ";
                if (j == 7) std::cout << " ";
            }
            
            std::cout << " |";
            
            for (size_t j = 0; j < 16 && (i + j) < size; j++) {
                unsigned char c = buffer[i + j];
                std::cout << (isprint(c) ? (char)c : '.');
            }
            
            std::cout << "|" << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << std::dec;
    }
};

#endif

// ============================================
// DEMO TARGET PROGRAM
// ============================================

class DemoTargetProgram {
private:
    std::atomic<bool> running{true};
    
    struct GameData {
        int playerHealth;
        int playerScore;
        float playerX;
        float playerY;
        char playerName[32];
    };
    
    GameData gameData;
    
public:
    DemoTargetProgram() {
        gameData.playerHealth = 100;
        gameData.playerScore = 0;
        gameData.playerX = 0.0f;
        gameData.playerY = 0.0f;
        strcpy(gameData.playerName, "Player1");
    }
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      DEMO TARGET PROGRAM                       ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "🎮 Simulated game running..." << std::endl;
        std::cout << "📍 Game data address: 0x" << std::hex << (uintptr_t)&gameData << std::dec << std::endl;
        std::cout << "   - Health address: 0x" << std::hex << (uintptr_t)&gameData.playerHealth << std::dec << std::endl;
        std::cout << "   - Score address:  0x" << std::hex << (uintptr_t)&gameData.playerScore << std::dec << std::endl;
        std::cout << "\nPress Ctrl+C to stop..." << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        int frame = 0;
        
        while (running) {
            // Simulate game logic
            gameData.playerScore += rand() % 10;
            gameData.playerHealth = 100 - (frame % 100);
            gameData.playerX += 0.1f;
            gameData.playerY += 0.05f;
            
            if (frame % 10 == 0) {
                std::cout << "🎮 Frame " << std::setw(4) << frame 
                          << " | Health: " << std::setw(3) << gameData.playerHealth
                          << " | Score: " << std::setw(6) << gameData.playerScore
                          << " | Pos: (" << std::fixed << std::setprecision(2) 
                          << gameData.playerX << ", " << gameData.playerY << ")" 
                          << std::endl;
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            frame++;
            
            if (frame >= 600) break; // Run for 60 seconds
        }
        
        std::cout << "\n✅ Demo program finished" << std::endl;
    }
    
    void stop() {
        running = false;
    }
};

// ============================================
// INTERACTIVE MEMORY READER
// ============================================

class InteractiveMemoryReader {
private:
    ProcessMemoryReader reader;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      PROCESS MEMORY READER                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. List all processes" << std::endl;
        std::cout << "  2. Attach to process" << std::endl;
        std::cout << "  3. List memory regions" << std::endl;
        std::cout << "  4. Read integer value" << std::endl;
        std::cout << "  5. Read string value" << std::endl;
        std::cout << "  6. Hex dump memory" << std::endl;
        std::cout << "  7. Scan for value" << std::endl;
        std::cout << "  8. Monitor address" << std::endl;
        std::cout << "  9. Detach from process" << std::endl;
        std::cout << " 10. Run demo target program" << std::endl;
        std::cout << " 11. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void listProcesses() {
        auto processes = ProcessMemoryReader::listProcesses();
        
        std::cout << "\n📋 Running Processes:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (size_t i = 0; i < std::min(processes.size(), (size_t)20); i++) {
            processes[i].print();
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "Showing " << std::min(processes.size(), (size_t)20) 
                  << " of " << processes.size() << " processes" << std::endl;
    }
    
    void runDemoTarget() {
        std::cout << "\n🎮 Starting demo target program..." << std::endl;
        std::cout << "⚠️  Use another instance of this program to read its memory" << std::endl;
        
        DemoTargetProgram demo;
        demo.run();
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      PROCESS MEMORY READER                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n⚠️  WARNING: This tool requires elevated privileges" << std::endl;
        std::cout << "⚠️  Only use on processes you own or have permission to inspect" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    listProcesses();
                    break;
                
                case 2: {
                    std::cout << "\n🔧 Enter process ID: ";
                    int pid;
                    std::cin >> pid;
                    std::cin.ignore();
                    
                    reader.attach(pid);
                    break;
                }
                
                case 3: {
                    auto regions = reader.getMemoryRegions();
                    
                    std::cout << "\n📊 Memory Regions:" << std::endl;
                    std::cout << std::string(80, '─') << std::endl;
                    
                    for (size_t i = 0; i < std::min(regions.size(), (size_t)20); i++) {
                        regions[i].print();
                    }
                    
                    std::cout << std::string(80, '─') << std::endl;
                    std::cout << "Showing " << std::min(regions.size(), (size_t)20) 
                              << " of " << regions.size() << " regions" << std::endl;
                    break;
                }
                
                case 4: {
                    std::cout << "\n📍 Enter address (hex): 0x";
                    std::string addrStr;
                    std::cin >> addrStr;
                    std::cin.ignore();
                    
                    uintptr_t address = std::stoull(addrStr, nullptr, 16);
                    
                    int value;
                    if (reader.readValue(address, value)) {
                        std::cout << "✅ Value at 0x" << std::hex << address << std::dec 
                                  << ": " << value << std::endl;
                    }
                    break;
                }
                
                case 5: {
                    std::cout << "\n📍 Enter address (hex): 0x";
                    std::string addrStr;
                    std::cin >> addrStr;
                    std::cin.ignore();
                    
                    uintptr_t address = std::stoull(addrStr, nullptr, 16);
                    
                    std::string value = reader.readString(address);
                    std::cout << "✅ String at 0x" << std::hex << address << std::dec 
                              << ": \"" << value << "\"" << std::endl;
                    break;
                }
                
                case 6: {
                    std::cout << "\n📍 Enter address (hex): 0x";
                    std::string addrStr;
                    std::cin >> addrStr;
                    
                    std::cout << "📏 Enter size (bytes): ";
                    size_t size;
                    std::cin >> size;
                    std::cin.ignore();
                    
                    uintptr_t address = std::stoull(addrStr, nullptr, 16);
                    
                    reader.hexDump(address, size);
                    break;
                }
                
                case 7: {
#ifdef _WIN32
                    std::cout << "\n🔍 Enter value to search for: ";
                    int value;
                    std::cin >> value;
                    std::cin.ignore();
                    
                    auto addresses = reader.scanForValue(value);
                    
                    std::cout << "\n📍 Found addresses:" << std::endl;
                    for (size_t i = 0; i < std::min(addresses.size(), (size_t)10); i++) {
                        std::cout << "  0x" << std::hex << addresses[i] << std::dec << std::endl;
                    }
                    
                    if (addresses.size() > 10) {
                        std::cout << "  ... and " << (addresses.size() - 10) << " more" << std::endl;
                    }
#else
                    std::cout << "⚠️  Memory scanning not implemented for Linux" << std::endl;
#endif
                    break;
                }
                
                case 8: {
#ifdef _WIN32
                    std::cout << "\n📍 Enter address (hex): 0x";
                    std::string addrStr;
                    std::cin >> addrStr;
                    std::cin.ignore();
                    
                    uintptr_t address = std::stoull(addrStr, nullptr, 16);
                    
                    reader.monitorAddress(address);
#else
                    std::cout << "⚠️  Address monitoring not implemented for Linux" << std::endl;
#endif
                    break;
                }
                
                case 9:
                    reader.detach();
                    break;
                
                case 10:
                    runDemoTarget();
                    break;
                
                case 11:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice!" << std::endl;
            }
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    InteractiveMemoryReader app;
    app.run();
    
    return 0;
}