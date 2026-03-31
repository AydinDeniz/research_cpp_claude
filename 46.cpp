// ============================================
// SHARED MEMORY MANAGER WITH SEMAPHORES
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <ctime>
#include <iomanip>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <sys/mman.h>
    #include <sys/stat.h>
    #include <fcntl.h>
    #include <unistd.h>
    #include <semaphore.h>
#endif

// ============================================
// SHARED MEMORY STRUCTURE
// ============================================

struct SharedData {
    int messageCount;
    char message[256];
    time_t timestamp;
    int processId;
    bool isReady;
    
    void print() const {
        std::cout << "📊 Shared Memory Contents:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Message Count: " << messageCount << std::endl;
        std::cout << "  Message: " << message << std::endl;
        std::cout << "  Process ID: " << processId << std::endl;
        std::cout << "  Timestamp: " << ctime(&timestamp);
        std::cout << "  Ready: " << (isReady ? "Yes" : "No") << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// SHARED MEMORY MANAGER CLASS
// ============================================

class SharedMemoryManager {
private:
    std::string name;
    size_t size;
    void* memoryPtr;
    
#ifdef _WIN32
    HANDLE hMapFile;
    HANDLE hMutex;
#else
    int shmFd;
    sem_t* semaphore;
    std::string semName;
#endif
    
    bool isCreator;
    
public:
    SharedMemoryManager(const std::string& shmName, size_t shmSize) 
        : name(shmName), size(shmSize), memoryPtr(nullptr), isCreator(false) {
        
#ifdef _WIN32
        hMapFile = INVALID_HANDLE_VALUE;
        hMutex = NULL;
#else
        shmFd = -1;
        semaphore = SEM_FAILED;
        semName = "/" + name + "_sem";
#endif
    }
    
    ~SharedMemoryManager() {
        cleanup();
    }
    
    bool create() {
        std::cout << "🔧 Creating shared memory: " << name << std::endl;
        
#ifdef _WIN32
        // Windows implementation
        hMapFile = CreateFileMappingA(
            INVALID_HANDLE_VALUE,
            NULL,
            PAGE_READWRITE,
            0,
            size,
            name.c_str()
        );
        
        if (hMapFile == NULL) {
            std::cerr << "❌ CreateFileMapping failed: " << GetLastError() << std::endl;
            return false;
        }
        
        memoryPtr = MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, size);
        
        if (memoryPtr == NULL) {
            std::cerr << "❌ MapViewOfFile failed: " << GetLastError() << std::endl;
            CloseHandle(hMapFile);
            return false;
        }
        
        // Create mutex for synchronization
        std::string mutexName = name + "_mutex";
        hMutex = CreateMutexA(NULL, FALSE, mutexName.c_str());
        
        if (hMutex == NULL) {
            std::cerr << "❌ CreateMutex failed: " << GetLastError() << std::endl;
            UnmapViewOfFile(memoryPtr);
            CloseHandle(hMapFile);
            return false;
        }
        
        // Initialize memory
        memset(memoryPtr, 0, size);
        
#else
        // POSIX implementation
        shmFd = shm_open(name.c_str(), O_CREAT | O_RDWR, 0666);
        
        if (shmFd == -1) {
            std::cerr << "❌ shm_open failed: " << strerror(errno) << std::endl;
            return false;
        }
        
        if (ftruncate(shmFd, size) == -1) {
            std::cerr << "❌ ftruncate failed: " << strerror(errno) << std::endl;
            close(shmFd);
            shm_unlink(name.c_str());
            return false;
        }
        
        memoryPtr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, shmFd, 0);
        
        if (memoryPtr == MAP_FAILED) {
            std::cerr << "❌ mmap failed: " << strerror(errno) << std::endl;
            close(shmFd);
            shm_unlink(name.c_str());
            return false;
        }
        
        // Create semaphore for synchronization
        semaphore = sem_open(semName.c_str(), O_CREAT, 0666, 1);
        
        if (semaphore == SEM_FAILED) {
            std::cerr << "❌ sem_open failed: " << strerror(errno) << std::endl;
            munmap(memoryPtr, size);
            close(shmFd);
            shm_unlink(name.c_str());
            return false;
        }
        
        // Initialize memory
        memset(memoryPtr, 0, size);
#endif
        
        isCreator = true;
        std::cout << "✅ Shared memory created successfully!" << std::endl;
        std::cout << "📊 Size: " << size << " bytes" << std::endl;
        std::cout << "📍 Address: " << memoryPtr << std::endl;
        
        return true;
    }
    
    bool open() {
        std::cout << "🔓 Opening existing shared memory: " << name << std::endl;
        
#ifdef _WIN32
        hMapFile = OpenFileMappingA(FILE_MAP_ALL_ACCESS, FALSE, name.c_str());
        
        if (hMapFile == NULL) {
            std::cerr << "❌ OpenFileMapping failed: " << GetLastError() << std::endl;
            return false;
        }
        
        memoryPtr = MapViewOfFile(hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, size);
        
        if (memoryPtr == NULL) {
            std::cerr << "❌ MapViewOfFile failed: " << GetLastError() << std::endl;
            CloseHandle(hMapFile);
            return false;
        }
        
        // Open mutex
        std::string mutexName = name + "_mutex";
        hMutex = OpenMutexA(SYNCHRONIZE, FALSE, mutexName.c_str());
        
        if (hMutex == NULL) {
            std::cerr << "❌ OpenMutex failed: " << GetLastError() << std::endl;
            UnmapViewOfFile(memoryPtr);
            CloseHandle(hMapFile);
            return false;
        }
        
#else
        shmFd = shm_open(name.c_str(), O_RDWR, 0666);
        
        if (shmFd == -1) {
            std::cerr << "❌ shm_open failed: " << strerror(errno) << std::endl;
            return false;
        }
        
        memoryPtr = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, shmFd, 0);
        
        if (memoryPtr == MAP_FAILED) {
            std::cerr << "❌ mmap failed: " << strerror(errno) << std::endl;
            close(shmFd);
            return false;
        }
        
        // Open semaphore
        semaphore = sem_open(semName.c_str(), 0);
        
        if (semaphore == SEM_FAILED) {
            std::cerr << "❌ sem_open failed: " << strerror(errno) << std::endl;
            munmap(memoryPtr, size);
            close(shmFd);
            return false;
        }
#endif
        
        std::cout << "✅ Shared memory opened successfully!" << std::endl;
        std::cout << "📍 Address: " << memoryPtr << std::endl;
        
        return true;
    }
    
    void lock() {
#ifdef _WIN32
        WaitForSingleObject(hMutex, INFINITE);
#else
        sem_wait(semaphore);
#endif
    }
    
    void unlock() {
#ifdef _WIN32
        ReleaseMutex(hMutex);
#else
        sem_post(semaphore);
#endif
    }
    
    void* getMemory() {
        return memoryPtr;
    }
    
    void writeData(const SharedData& data) {
        lock();
        
        if (memoryPtr) {
            memcpy(memoryPtr, &data, sizeof(SharedData));
            std::cout << "✅ Data written to shared memory" << std::endl;
        }
        
        unlock();
    }
    
    SharedData readData() {
        SharedData data;
        
        lock();
        
        if (memoryPtr) {
            memcpy(&data, memoryPtr, sizeof(SharedData));
            std::cout << "✅ Data read from shared memory" << std::endl;
        }
        
        unlock();
        
        return data;
    }
    
    void cleanup() {
        std::cout << "🧹 Cleaning up shared memory..." << std::endl;
        
#ifdef _WIN32
        if (memoryPtr) {
            UnmapViewOfFile(memoryPtr);
            memoryPtr = nullptr;
        }
        
        if (hMapFile != INVALID_HANDLE_VALUE) {
            CloseHandle(hMapFile);
            hMapFile = INVALID_HANDLE_VALUE;
        }
        
        if (hMutex != NULL) {
            CloseHandle(hMutex);
            hMutex = NULL;
        }
#else
        if (memoryPtr && memoryPtr != MAP_FAILED) {
            munmap(memoryPtr, size);
            memoryPtr = nullptr;
        }
        
        if (shmFd != -1) {
            close(shmFd);
            shmFd = -1;
        }
        
        if (semaphore != SEM_FAILED) {
            sem_close(semaphore);
            semaphore = SEM_FAILED;
        }
        
        if (isCreator) {
            shm_unlink(name.c_str());
            sem_unlink(semName.c_str());
        }
#endif
        
        std::cout << "✅ Cleanup complete" << std::endl;
    }
};

// ============================================
// DEMO PROGRAMS
// ============================================

void runWriter() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          SHARED MEMORY WRITER                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    SharedMemoryManager shm("/my_shared_memory", sizeof(SharedData));
    
    if (!shm.create()) {
        std::cerr << "❌ Failed to create shared memory" << std::endl;
        return;
    }
    
    std::cout << "\n📝 Enter messages to write (type 'quit' to exit):" << std::endl;
    
    int messageCount = 0;
    std::string input;
    
    while (true) {
        std::cout << "\nMessage> ";
        std::getline(std::cin, input);
        
        if (input == "quit") {
            break;
        }
        
        SharedData data;
        data.messageCount = ++messageCount;
        strncpy(data.message, input.c_str(), sizeof(data.message) - 1);
        data.message[sizeof(data.message) - 1] = '\0';
        data.timestamp = time(nullptr);
        data.processId = getpid();
        data.isReady = true;
        
        shm.writeData(data);
        
        std::cout << "✅ Message #" << messageCount << " written" << std::endl;
    }
    
    std::cout << "\n👋 Writer exiting..." << std::endl;
}

void runReader() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          SHARED MEMORY READER                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    SharedMemoryManager shm("/my_shared_memory", sizeof(SharedData));
    
    if (!shm.open()) {
        std::cerr << "❌ Failed to open shared memory" << std::endl;
        std::cerr << "💡 Make sure the writer process is running first!" << std::endl;
        return;
    }
    
    std::cout << "\n👂 Monitoring shared memory (press Enter to read, 'quit' to exit):" << std::endl;
    
    std::string input;
    int lastMessageCount = 0;
    
    while (true) {
        std::cout << "\nPress Enter to read (or type 'quit'): ";
        std::getline(std::cin, input);
        
        if (input == "quit") {
            break;
        }
        
        SharedData data = shm.readData();
        
        std::cout << "\n";
        data.print();
        
        if (data.messageCount > lastMessageCount) {
            std::cout << "🆕 New message detected!" << std::endl;
            lastMessageCount = data.messageCount;
        }
    }
    
    std::cout << "\n👋 Reader exiting..." << std::endl;
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║    SHARED MEMORY MANAGER WITH SEMAPHORES       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "writer" || mode == "w") {
            runWriter();
        } else if (mode == "reader" || mode == "r") {
            runReader();
        } else {
            std::cout << "\nUsage:" << std::endl;
            std::cout << "  Writer: " << argv[0] << " writer" << std::endl;
            std::cout << "  Reader: " << argv[0] << " reader" << std::endl;
        }
    } else {
        std::cout << "\nSelect mode:" << std::endl;
        std::cout << "  1. Writer (creates shared memory)" << std::endl;
        std::cout << "  2. Reader (reads from shared memory)" << std::endl;
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 1) {
            runWriter();
        } else if (choice == 2) {
            runReader();
        }
    }
    
    return 0;
}