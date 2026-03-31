#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <map>
#include <set>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <condition_variable>
#include <atomic>

// ============================================================================
// DEADLOCK DETECTOR
// ============================================================================

class DeadlockDetector {
private:
    struct ResourceNode {
        int threadId;
        std::set<int> waitingFor;
        std::set<int> holding;
    };
    
    static std::map<int, ResourceNode> resourceGraph_;
    static std::mutex graphMutex_;
    
    static bool hasCycle(int node, std::set<int>& visited, std::set<int>& recursionStack) {
        visited.insert(node);
        recursionStack.insert(node);
        
        auto it = resourceGraph_.find(node);
        if (it != resourceGraph_.end()) {
            for (int neighbor : it->second.waitingFor) {
                if (recursionStack.find(neighbor) != recursionStack.end()) {
                    return true;  // Cycle detected
                }
                
                if (visited.find(neighbor) == visited.end()) {
                    if (hasCycle(neighbor, visited, recursionStack)) {
                        return true;
                    }
                }
            }
        }
        
        recursionStack.erase(node);
        return false;
    }
    
public:
    static void registerThread(int threadId) {
        std::lock_guard<std::mutex> lock(graphMutex_);
        resourceGraph_[threadId] = ResourceNode{threadId, {}, {}};
    }
    
    static void addWaitingFor(int threadId, int resourceId) {
        std::lock_guard<std::mutex> lock(graphMutex_);
        resourceGraph_[threadId].waitingFor.insert(resourceId);
    }
    
    static void removeWaitingFor(int threadId, int resourceId) {
        std::lock_guard<std::mutex> lock(graphMutex_);
        auto it = resourceGraph_.find(threadId);
        if (it != resourceGraph_.end()) {
            it->second.waitingFor.erase(resourceId);
        }
    }
    
    static void addHolding(int threadId, int resourceId) {
        std::lock_guard<std::mutex> lock(graphMutex_);
        resourceGraph_[threadId].holding.insert(resourceId);
    }
    
    static void removeHolding(int threadId, int resourceId) {
        std::lock_guard<std::mutex> lock(graphMutex_);
        auto it = resourceGraph_.find(threadId);
        if (it != resourceGraph_.end()) {
            it->second.holding.erase(resourceId);
        }
    }
    
    static bool detectDeadlock() {
        std::lock_guard<std::mutex> lock(graphMutex_);
        
        std::set<int> visited;
        std::set<int> recursionStack;
        
        for (const auto& [threadId, node] : resourceGraph_) {
            if (visited.find(threadId) == visited.end()) {
                if (hasCycle(threadId, visited, recursionStack)) {
                    return true;
                }
            }
        }
        
        return false;
    }
    
    static void printGraph() {
        std::lock_guard<std::mutex> lock(graphMutex_);
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              RESOURCE ALLOCATION GRAPH                         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        if (resourceGraph_.empty()) {
            std::cout << "\nNo threads registered" << std::endl;
            return;
        }
        
        std::cout << "\n" << std::left << std::setw(12) << "Thread"
                 << std::setw(25) << "Holding"
                 << "Waiting For" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        for (const auto& [threadId, node] : resourceGraph_) {
            std::ostringstream holding, waiting;
            
            for (int res : node.holding) {
                holding << res << " ";
            }
            
            for (int res : node.waitingFor) {
                waiting << res << " ";
            }
            
            std::cout << std::left << std::setw(12) << threadId
                     << std::setw(25) << holding.str()
                     << waiting.str() << std::endl;
        }
    }
    
    static void clear() {
        std::lock_guard<std::mutex> lock(graphMutex_);
        resourceGraph_.clear();
    }
};

std::map<int, DeadlockDetector::ResourceNode> DeadlockDetector::resourceGraph_;
std::mutex DeadlockDetector::graphMutex_;

// ============================================================================
// MONITORED MUTEX
// ============================================================================

class MonitoredMutex {
private:
    std::mutex mutex_;
    int resourceId_;
    std::atomic<int> currentOwner_;
    
public:
    MonitoredMutex(int id) : resourceId_(id), currentOwner_(-1) {}
    
    void lock(int threadId) {
        DeadlockDetector::addWaitingFor(threadId, resourceId_);
        
        mutex_.lock();
        
        DeadlockDetector::removeWaitingFor(threadId, resourceId_);
        DeadlockDetector::addHolding(threadId, resourceId_);
        
        currentOwner_ = threadId;
    }
    
    void unlock(int threadId) {
        DeadlockDetector::removeHolding(threadId, resourceId_);
        currentOwner_ = -1;
        mutex_.unlock();
    }
    
    bool try_lock(int threadId) {
        if (mutex_.try_lock()) {
            DeadlockDetector::addHolding(threadId, resourceId_);
            currentOwner_ = threadId;
            return true;
        }
        return false;
    }
    
    int getResourceId() const { return resourceId_; }
    int getCurrentOwner() const { return currentOwner_; }
};

// ============================================================================
// DEADLOCK EXAMPLES
// ============================================================================

class DeadlockExamples {
public:
    // Example 1: Classic deadlock (two threads, two resources)
    static void classicDeadlock() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              CLASSIC DEADLOCK EXAMPLE                          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        MonitoredMutex resource1(1);
        MonitoredMutex resource2(2);
        
        std::atomic<bool> deadlockDetected{false};
        
        // Thread 1: locks resource1, then resource2
        std::thread t1([&]() {
            int tid = 1;
            DeadlockDetector::registerThread(tid);
            
            std::cout << "[Thread 1] Acquiring resource 1..." << std::endl;
            resource1.lock(tid);
            std::cout << "[Thread 1] ✓ Acquired resource 1" << std::endl;
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
            std::cout << "[Thread 1] Waiting for resource 2..." << std::endl;
            resource2.lock(tid);
            std::cout << "[Thread 1] ✓ Acquired resource 2" << std::endl;
            
            resource2.unlock(tid);
            resource1.unlock(tid);
        });
        
        // Thread 2: locks resource2, then resource1
        std::thread t2([&]() {
            int tid = 2;
            DeadlockDetector::registerThread(tid);
            
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            
            std::cout << "[Thread 2] Acquiring resource 2..." << std::endl;
            resource2.lock(tid);
            std::cout << "[Thread 2] ✓ Acquired resource 2" << std::endl;
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
            std::cout << "[Thread 2] Waiting for resource 1..." << std::endl;
            resource1.lock(tid);
            std::cout << "[Thread 2] ✓ Acquired resource 1" << std::endl;
            
            resource1.unlock(tid);
            resource2.unlock(tid);
        });
        
        // Detector thread
        std::thread detector([&]() {
            for (int i = 0; i < 20; i++) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                
                if (DeadlockDetector::detectDeadlock()) {
                    std::cout << "\n⚠️  DEADLOCK DETECTED!" << std::endl;
                    DeadlockDetector::printGraph();
                    deadlockDetected = true;
                    break;
                }
            }
        });
        
        // Wait with timeout
        auto start = std::chrono::steady_clock::now();
        bool timeout = false;
        
        while (!deadlockDetected && !timeout) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start);
            
            if (elapsed.count() > 3) {
                timeout = true;
                std::cout << "\n⚠️  TIMEOUT: Threads are likely deadlocked!" << std::endl;
            }
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        // Force cleanup (in real scenario, would need proper handling)
        t1.detach();
        t2.detach();
        detector.detach();
        
        std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
    
    // Example 2: Deadlock prevention using lock ordering
    static void preventedDeadlock() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           DEADLOCK PREVENTION (LOCK ORDERING)                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        MonitoredMutex resource1(1);
        MonitoredMutex resource2(2);
        
        // Both threads acquire locks in the same order
        std::thread t1([&]() {
            int tid = 1;
            DeadlockDetector::registerThread(tid);
            
            std::cout << "[Thread 1] Acquiring resource 1..." << std::endl;
            resource1.lock(tid);
            std::cout << "[Thread 1] ✓ Acquired resource 1" << std::endl;
            
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
            std::cout << "[Thread 1] Acquiring resource 2..." << std::endl;
            resource2.lock(tid);
            std::cout << "[Thread 1] ✓ Acquired resource 2" << std::endl;
            
            std::cout << "[Thread 1] Working..." << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
            resource2.unlock(tid);
            resource1.unlock(tid);
            std::cout << "[Thread 1] ✓ Released all resources" << std::endl;
        });
        
        std::thread t2([&]() {
            int tid = 2;
            DeadlockDetector::registerThread(tid);
            
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            
            // Same order as thread 1
            std::cout << "[Thread 2] Acquiring resource 1..." << std::endl;
            resource1.lock(tid);
            std::cout << "[Thread 2] ✓ Acquired resource 1" << std::endl;
            
            std::cout << "[Thread 2] Acquiring resource 2..." << std::endl;
            resource2.lock(tid);
            std::cout << "[Thread 2] ✓ Acquired resource 2" << std::endl;
            
            std::cout << "[Thread 2] Working..." << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            
            resource2.unlock(tid);
            resource1.unlock(tid);
            std::cout << "[Thread 2] ✓ Released all resources" << std::endl;
        });
        
        t1.join();
        t2.join();
        
        std::cout << "\n✓ No deadlock - proper lock ordering!" << std::endl;
    }
    
    // Example 3: Deadlock prevention using try_lock
    static void tryLockPrevention() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           DEADLOCK PREVENTION (TRY_LOCK)                       ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        MonitoredMutex resource1(1);
        MonitoredMutex resource2(2);
        
        auto tryAcquireBoth = [](MonitoredMutex& r1, MonitoredMutex& r2, int tid, const std::string& name) {
            DeadlockDetector::registerThread(tid);
            
            int attempts = 0;
            const int maxAttempts = 10;
            
            while (attempts < maxAttempts) {
                std::cout << "[" << name << "] Attempt " << (attempts + 1) << std::endl;
                
                r1.lock(tid);
                std::cout << "[" << name << "] ✓ Acquired resource 1" << std::endl;
                
                if (r2.try_lock(tid)) {
                    std::cout << "[" << name << "] ✓ Acquired resource 2" << std::endl;
                    
                    // Do work
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                    
                    r2.unlock(tid);
                    r1.unlock(tid);
                    std::cout << "[" << name << "] ✓ Completed successfully" << std::endl;
                    return;
                } else {
                    std::cout << "[" << name << "] ✗ Failed to acquire resource 2, backing off..." << std::endl;
                    r1.unlock(tid);
                    
                    // Exponential backoff
                    std::this_thread::sleep_for(std::chrono::milliseconds(10 * (1 << attempts)));
                    attempts++;
                }
            }
            
            std::cout << "[" << name << "] ✗ Failed after " << maxAttempts << " attempts" << std::endl;
        };
        
        std::thread t1([&]() { tryAcquireBoth(resource1, resource2, 1, "Thread 1"); });
        std::thread t2([&]() { tryAcquireBoth(resource2, resource1, 2, "Thread 2"); });
        
        t1.join();
        t2.join();
        
        std::cout << "\n✓ Deadlock avoided using try_lock with backoff!" << std::endl;
    }
    
    // Example 4: Circular wait deadlock
    static void circularWaitDeadlock() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              CIRCULAR WAIT DEADLOCK                            ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        const int numThreads = 4;
        std::vector<MonitoredMutex> resources;
        
        for (int i = 0; i < numThreads; i++) {
            resources.emplace_back(i);
        }
        
        std::vector<std::thread> threads;
        
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back([&, i]() {
                int tid = i + 1;
                DeadlockDetector::registerThread(tid);
                
                int current = i;
                int next = (i + 1) % numThreads;
                
                std::cout << "[Thread " << tid << "] Acquiring resource " << current << std::endl;
                resources[current].lock(tid);
                std::cout << "[Thread " << tid << "] ✓ Acquired resource " << current << std::endl;
                
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                
                std::cout << "[Thread " << tid << "] Waiting for resource " << next << std::endl;
                resources[next].lock(tid);
                std::cout << "[Thread " << tid << "] ✓ Acquired resource " << next << std::endl;
                
                resources[next].unlock(tid);
                resources[current].unlock(tid);
            });
        }
        
        // Monitor for deadlock
        std::thread monitor([&]() {
            for (int i = 0; i < 30; i++) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
                
                if (DeadlockDetector::detectDeadlock()) {
                    std::cout << "\n⚠️  CIRCULAR DEADLOCK DETECTED!" << std::endl;
                    DeadlockDetector::printGraph();
                    break;
                }
            }
        });
        
        // Cleanup
        for (auto& t : threads) {
            t.detach();
        }
        monitor.detach();
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
};

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║              DEADLOCK DETECTION SYSTEM                         ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    while (true) {
        DeadlockDetector::clear();
        
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Classic Deadlock Example            ║" << std::endl;
        std::cout << "║ 2. Prevention (Lock Ordering)          ║" << std::endl;
        std::cout << "║ 3. Prevention (Try Lock)               ║" << std::endl;
        std::cout << "║ 4. Circular Wait Deadlock              ║" << std::endl;
        std::cout << "║ 5. Exit                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 5) break;
        
        switch (choice) {
            case 1:
                DeadlockExamples::classicDeadlock();
                break;
                
            case 2:
                DeadlockExamples::preventedDeadlock();
                break;
                
            case 3:
                DeadlockExamples::tryLockPrevention();
                break;
                
            case 4:
                DeadlockExamples::circularWaitDeadlock();
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
        
        std::cout << "\nPress Enter to continue...";
        std::cin.get();
    }
    
    std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Program completed successfully!      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    
    return 0;
}