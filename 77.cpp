#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <memory>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <cstring>

// ============================================================================
// MEMORY TRACKER - DETECTS MEMORY LEAKS
// ============================================================================

class MemoryTracker {
private:
    struct AllocationInfo {
        void* address;
        size_t size;
        const char* file;
        int line;
        time_t timestamp;
        
        AllocationInfo(void* addr = nullptr, size_t sz = 0, 
                      const char* f = "", int l = 0)
            : address(addr), size(sz), file(f), line(l), 
              timestamp(time(nullptr)) {}
    };
    
    static std::map<void*, AllocationInfo> allocations_;
    static size_t totalAllocated_;
    static size_t totalFreed_;
    static size_t currentAllocated_;
    static size_t peakAllocated_;
    static size_t allocationCount_;
    static size_t freeCount_;
    static bool trackingEnabled_;
    
public:
    static void enable() {
        trackingEnabled_ = true;
    }
    
    static void disable() {
        trackingEnabled_ = false;
    }
    
    static void* allocate(size_t size, const char* file, int line) {
        void* ptr = malloc(size);
        
        if (ptr && trackingEnabled_) {
            allocations_[ptr] = AllocationInfo(ptr, size, file, line);
            totalAllocated_ += size;
            currentAllocated_ += size;
            allocationCount_++;
            
            if (currentAllocated_ > peakAllocated_) {
                peakAllocated_ = currentAllocated_;
            }
        }
        
        return ptr;
    }
    
    static void deallocate(void* ptr) {
        if (!ptr) return;
        
        if (trackingEnabled_) {
            auto it = allocations_.find(ptr);
            
            if (it != allocations_.end()) {
                totalFreed_ += it->second.size;
                currentAllocated_ -= it->second.size;
                freeCount_++;
                allocations_.erase(it);
            } else {
                std::cerr << "Warning: Attempting to free untracked memory at " 
                         << ptr << std::endl;
            }
        }
        
        free(ptr);
    }
    
    static void printStatistics() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    MEMORY STATISTICS                           ║" << std::endl;
        std::cout << "╠════════════════════════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Total Allocated:    " << std::left << std::setw(42) << totalAllocated_ << "║" << std::endl;
        std::cout << "║ Total Freed:        " << std::left << std::setw(42) << totalFreed_ << "║" << std::endl;
        std::cout << "║ Current Allocated:  " << std::left << std::setw(42) << currentAllocated_ << "║" << std::endl;
        std::cout << "║ Peak Allocated:     " << std::left << std::setw(42) << peakAllocated_ << "║" << std::endl;
        std::cout << "║ Allocation Count:   " << std::left << std::setw(42) << allocationCount_ << "║" << std::endl;
        std::cout << "║ Free Count:         " << std::left << std::setw(42) << freeCount_ << "║" << std::endl;
        std::cout << "║ Active Allocations: " << std::left << std::setw(42) << allocations_.size() << "║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    }
    
    static void printLeaks() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    MEMORY LEAK REPORT                          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        if (allocations_.empty()) {
            std::cout << "\n✓ No memory leaks detected!" << std::endl;
            return;
        }
        
        std::cout << "\n✗ Memory leaks detected: " << allocations_.size() << " allocation(s)" << std::endl;
        std::cout << std::string(80, '=') << std::endl;
        
        size_t totalLeaked = 0;
        int count = 0;
        
        for (const auto& [ptr, info] : allocations_) {
            count++;
            totalLeaked += info.size;
            
            char timeStr[80];
            strftime(timeStr, sizeof(timeStr), "%Y-%m-%d %H:%M:%S", 
                    localtime(&info.timestamp));
            
            std::cout << "\nLeak #" << count << ":" << std::endl;
            std::cout << "  Address:   " << ptr << std::endl;
            std::cout << "  Size:      " << info.size << " bytes" << std::endl;
            std::cout << "  Location:  " << info.file << ":" << info.line << std::endl;
            std::cout << "  Time:      " << timeStr << std::endl;
        }
        
        std::cout << "\n" << std::string(80, '=') << std::endl;
        std::cout << "Total leaked memory: " << totalLeaked << " bytes" << std::endl;
    }
    
    static void reset() {
        allocations_.clear();
        totalAllocated_ = 0;
        totalFreed_ = 0;
        currentAllocated_ = 0;
        peakAllocated_ = 0;
        allocationCount_ = 0;
        freeCount_ = 0;
    }
    
    static size_t getCurrentAllocated() {
        return currentAllocated_;
    }
    
    static size_t getLeakCount() {
        return allocations_.size();
    }
};

// Initialize static members
std::map<void*, MemoryTracker::AllocationInfo> MemoryTracker::allocations_;
size_t MemoryTracker::totalAllocated_ = 0;
size_t MemoryTracker::totalFreed_ = 0;
size_t MemoryTracker::currentAllocated_ = 0;
size_t MemoryTracker::peakAllocated_ = 0;
size_t MemoryTracker::allocationCount_ = 0;
size_t MemoryTracker::freeCount_ = 0;
bool MemoryTracker::trackingEnabled_ = true;

// Macros for tracked allocation
#define TRACKED_NEW(size) MemoryTracker::allocate(size, __FILE__, __LINE__)
#define TRACKED_DELETE(ptr) MemoryTracker::deallocate(ptr)

// ============================================================================
// MEMORY LEAK EXAMPLES
// ============================================================================

class MemoryLeakExamples {
public:
    // Example 1: Simple memory leak
    static void simpleMemoryLeak() {
        std::cout << "\n=== Example 1: Simple Memory Leak ===" << std::endl;
        
        int* ptr = static_cast<int*>(TRACKED_NEW(sizeof(int) * 100));
        
        std::cout << "Allocated 100 integers at " << ptr << std::endl;
        
        // Memory leak: forgot to free!
        std::cout << "✗ Memory not freed - LEAK!" << std::endl;
    }
    
    // Example 2: Leak in loop
    static void loopMemoryLeak() {
        std::cout << "\n=== Example 2: Memory Leak in Loop ===" << std::endl;
        
        for (int i = 0; i < 5; i++) {
            char* str = static_cast<char*>(TRACKED_NEW(50));
            std::cout << "Iteration " << i << ": Allocated at " << (void*)str << std::endl;
            
            // Memory leak: forgot to free in loop!
        }
        
        std::cout << "✗ 5 allocations not freed - LEAK!" << std::endl;
    }
    
    // Example 3: Proper cleanup
    static void properCleanup() {
        std::cout << "\n=== Example 3: Proper Memory Management ===" << std::endl;
        
        int* data = static_cast<int*>(TRACKED_NEW(sizeof(int) * 50));
        std::cout << "Allocated 50 integers at " << data << std::endl;
        
        // Use the memory
        for (int i = 0; i < 50; i++) {
            data[i] = i * 2;
        }
        
        // Proper cleanup
        TRACKED_DELETE(data);
        std::cout << "✓ Memory properly freed - No leak!" << std::endl;
    }
    
    // Example 4: Exception causing leak
    static void exceptionLeak() {
        std::cout << "\n=== Example 4: Exception Causing Leak ===" << std::endl;
        
        char* buffer = static_cast<char*>(TRACKED_NEW(1000));
        std::cout << "Allocated buffer at " << (void*)buffer << std::endl;
        
        try {
            // Simulate exception
            throw std::runtime_error("Simulated error");
            
            // This cleanup never happens!
            TRACKED_DELETE(buffer);
        } catch (const std::exception& e) {
            std::cout << "✗ Exception caught: " << e.what() << std::endl;
            std::cout << "✗ Buffer not freed - LEAK!" << std::endl;
        }
    }
    
    // Example 5: Smart pointer (no leak)
    static void smartPointerExample() {
        std::cout << "\n=== Example 5: Smart Pointers (No Leak) ===" << std::endl;
        
        {
            auto ptr = std::make_unique<int[]>(100);
            std::cout << "Created smart pointer for 100 integers" << std::endl;
            
            // Automatic cleanup when going out of scope
        }
        
        std::cout << "✓ Smart pointer automatically freed - No leak!" << std::endl;
    }
};

// ============================================================================
// RAII WRAPPER FOR TRACKED MEMORY
// ============================================================================

template<typename T>
class TrackedPtr {
private:
    T* ptr_;
    
public:
    TrackedPtr(size_t count = 1) {
        ptr_ = static_cast<T*>(TRACKED_NEW(sizeof(T) * count));
    }
    
    ~TrackedPtr() {
        if (ptr_) {
            TRACKED_DELETE(ptr_);
        }
    }
    
    // Disable copy
    TrackedPtr(const TrackedPtr&) = delete;
    TrackedPtr& operator=(const TrackedPtr&) = delete;
    
    // Enable move
    TrackedPtr(TrackedPtr&& other) noexcept : ptr_(other.ptr_) {
        other.ptr_ = nullptr;
    }
    
    TrackedPtr& operator=(TrackedPtr&& other) noexcept {
        if (this != &other) {
            if (ptr_) {
                TRACKED_DELETE(ptr_);
            }
            ptr_ = other.ptr_;
            other.ptr_ = nullptr;
        }
        return *this;
    }
    
    T* get() { return ptr_; }
    const T* get() const { return ptr_; }
    
    T& operator*() { return *ptr_; }
    const T& operator*() const { return *ptr_; }
    
    T* operator->() { return ptr_; }
    const T* operator->() const { return ptr_; }
    
    T& operator[](size_t index) { return ptr_[index]; }
    const T& operator[](size_t index) const { return ptr_[index]; }
};

// ============================================================================
// MAIN DEMONSTRATION
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║              MEMORY LEAK DETECTION SYSTEM                      ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    MemoryTracker::enable();
    
    while (true) {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Simple Memory Leak                  ║" << std::endl;
        std::cout << "║ 2. Loop Memory Leak                    ║" << std::endl;
        std::cout << "║ 3. Proper Cleanup Example              ║" << std::endl;
        std::cout << "║ 4. Exception Leak Example              ║" << std::endl;
        std::cout << "║ 5. Smart Pointer Example               ║" << std::endl;
        std::cout << "║ 6. RAII Wrapper Example                ║" << std::endl;
        std::cout << "║ 7. Show Memory Statistics              ║" << std::endl;
        std::cout << "║ 8. Show Memory Leaks                   ║" << std::endl;
        std::cout << "║ 9. Reset Tracker                       ║" << std::endl;
        std::cout << "║ 10. Exit                               ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nCurrent allocated: " << MemoryTracker::getCurrentAllocated() 
                 << " bytes" << std::endl;
        std::cout << "Active leaks: " << MemoryTracker::getLeakCount() << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 10) break;
        
        switch (choice) {
            case 1:
                MemoryLeakExamples::simpleMemoryLeak();
                break;
                
            case 2:
                MemoryLeakExamples::loopMemoryLeak();
                break;
                
            case 3:
                MemoryLeakExamples::properCleanup();
                break;
                
            case 4:
                MemoryLeakExamples::exceptionLeak();
                break;
                
            case 5:
                MemoryLeakExamples::smartPointerExample();
                break;
                
            case 6: {
                std::cout << "\n=== RAII Wrapper Example ===" << std::endl;
                {
                    TrackedPtr<int> ptr(100);
                    std::cout << "Created TrackedPtr for 100 integers" << std::endl;
                    
                    ptr[0] = 42;
                    std::cout << "Set first element to: " << ptr[0] << std::endl;
                }
                std::cout << "✓ TrackedPtr automatically freed - No leak!" << std::endl;
                break;
            }
                
            case 7:
                MemoryTracker::printStatistics();
                break;
                
            case 8:
                MemoryTracker::printLeaks();
                break;
                
            case 9:
                MemoryTracker::reset();
                std::cout << "✓ Memory tracker reset" << std::endl;
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Final Memory Report ===" << std::endl;
    MemoryTracker::printStatistics();
    MemoryTracker::printLeaks();
    
    std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Program completed!                   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    
    return 0;
}