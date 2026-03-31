// ============================================
// LOCK-FREE CIRCULAR BUFFER
// ============================================

#include <iostream>
#include <atomic>
#include <thread>
#include <vector>
#include <chrono>
#include <iomanip>

// ============================================
// LOCK-FREE CIRCULAR BUFFER
// ============================================

template<typename T, size_t Size>
class LockFreeCircularBuffer {
private:
    struct Node {
        std::atomic<bool> ready{false};
        T data;
    };
    
    Node buffer[Size];
    std::atomic<size_t> writeIndex{0};
    std::atomic<size_t> readIndex{0};
    
    std::atomic<uint64_t> totalWrites{0};
    std::atomic<uint64_t> totalReads{0};
    std::atomic<uint64_t> writeFailures{0};
    std::atomic<uint64_t> readFailures{0};
    
public:
    LockFreeCircularBuffer() {
        for (size_t i = 0; i < Size; i++) {
            buffer[i].ready = false;
        }
    }
    
    bool push(const T& item) {
        size_t currentWrite = writeIndex.load(std::memory_order_relaxed);
        size_t nextWrite = (currentWrite + 1) % Size;
        
        // Check if buffer is full
        if (nextWrite == readIndex.load(std::memory_order_acquire)) {
            writeFailures++;
            return false;
        }
        
        // Try to claim this slot
        if (writeIndex.compare_exchange_strong(currentWrite, nextWrite, 
                                               std::memory_order_release,
                                               std::memory_order_relaxed)) {
            buffer[currentWrite].data = item;
            buffer[currentWrite].ready.store(true, std::memory_order_release);
            totalWrites++;
            return true;
        }
        
        writeFailures++;
        return false;
    }
    
    bool pop(T& item) {
        size_t currentRead = readIndex.load(std::memory_order_relaxed);
        
        // Check if buffer is empty
        if (currentRead == writeIndex.load(std::memory_order_acquire)) {
            readFailures++;
            return false;
        }
        
        // Wait for data to be ready
        while (!buffer[currentRead].ready.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        
        size_t nextRead = (currentRead + 1) % Size;
        
        // Try to claim this slot
        if (readIndex.compare_exchange_strong(currentRead, nextRead,
                                              std::memory_order_release,
                                              std::memory_order_relaxed)) {
            item = buffer[currentRead].data;
            buffer[currentRead].ready.store(false, std::memory_order_release);
            totalReads++;
            return true;
        }
        
        readFailures++;
        return false;
    }
    
    size_t size() const {
        size_t write = writeIndex.load(std::memory_order_acquire);
        size_t read = readIndex.load(std::memory_order_acquire);
        
        if (write >= read) {
            return write - read;
        } else {
            return Size - read + write;
        }
    }
    
    bool empty() const {
        return readIndex.load(std::memory_order_acquire) == 
               writeIndex.load(std::memory_order_acquire);
    }
    
    bool full() const {
        size_t write = writeIndex.load(std::memory_order_acquire);
        size_t nextWrite = (write + 1) % Size;
        return nextWrite == readIndex.load(std::memory_order_acquire);
    }
    
    void printStats() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          LOCK-FREE BUFFER STATISTICS                           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📊 Operations:" << std::endl;
        std::cout << "  Total writes: " << totalWrites << std::endl;
        std::cout << "  Total reads: " << totalReads << std::endl;
        std::cout << "  Write failures: " << writeFailures << std::endl;
        std::cout << "  Read failures: " << readFailures << std::endl;
        
        uint64_t totalOps = totalWrites + totalReads + writeFailures + readFailures;
        if (totalOps > 0) {
            std::cout << "\n📈 Success Rates:" << std::endl;
            std::cout << "  Write success: " << std::fixed << std::setprecision(2)
                      << (100.0 * totalWrites / (totalWrites + writeFailures)) << "%" << std::endl;
            std::cout << "  Read success: " 
                      << (100.0 * totalReads / (totalReads + readFailures)) << "%" << std::endl;
        }
        
        std::cout << "\n📦 Buffer State:" << std::endl;
        std::cout << "  Current size: " << size() << " / " << Size << std::endl;
        std::cout << "  Empty: " << (empty() ? "Yes" : "No") << std::endl;
        std::cout << "  Full: " << (full() ? "Yes" : "No") << std::endl;
        std::cout << std::endl;
    }
    
    void resetStats() {
        totalWrites = 0;
        totalReads = 0;
        writeFailures = 0;
        readFailures = 0;
    }
};

// ============================================
// BENCHMARK TESTS
// ============================================

template<typename T, size_t Size>
void benchmarkSingleProducerSingleConsumer(int iterations) {
    std::cout << "\n" << std::string(80, '═') << std::endl;
    std::cout << "BENCHMARK: Single Producer - Single Consumer" << std::endl;
    std::cout << std::string(80, '═') << std::endl;
    
    LockFreeCircularBuffer<T, Size> buffer;
    
    auto producer = [&buffer, iterations]() {
        for (int i = 0; i < iterations; i++) {
            while (!buffer.push(i)) {
                std::this_thread::yield();
            }
        }
    };
    
    auto consumer = [&buffer, iterations]() {
        for (int i = 0; i < iterations; i++) {
            T value;
            while (!buffer.pop(value)) {
                std::this_thread::yield();
            }
        }
    };
    
    auto start = std::chrono::high_resolution_clock::now();
    
    std::thread prodThread(producer);
    std::thread consThread(consumer);
    
    prodThread.join();
    consThread.join();
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    std::cout << "\n⏱️  Duration: " << duration.count() << " ms" << std::endl;
    std::cout << "📊 Throughput: " << (iterations * 2 * 1000.0 / duration.count()) 
              << " ops/sec" << std::endl;
    
    buffer.printStats();
}

template<typename T, size_t Size>
void benchmarkMultiProducerMultiConsumer(int numProducers, int numConsumers, int itemsPerThread) {
    std::cout << "\n" << std::string(80, '═') << std::endl;
    std::cout << "BENCHMARK: " << numProducers << " Producers - " << numConsumers << " Consumers" << std::endl;
    std::cout << std::string(80, '═') << std::endl;
    
    LockFreeCircularBuffer<T, Size> buffer;
    std::atomic<int> itemsProduced{0};
    std::atomic<int> itemsConsumed{0};
    
    auto producer = [&buffer, &itemsProduced, itemsPerThread](int id) {
        for (int i = 0; i < itemsPerThread; i++) {
            T value = id * 10000 + i;
            while (!buffer.push(value)) {
                std::this_thread::yield();
            }
            itemsProduced++;
        }
    };
    
    auto consumer = [&buffer, &itemsConsumed, itemsPerThread, numProducers]() {
        int totalItems = itemsPerThread * numProducers;
        while (itemsConsumed < totalItems) {
            T value;
            if (buffer.pop(value)) {
                itemsConsumed++;
            } else {
                std::this_thread::yield();
            }
        }
    };
    
    auto start = std::chrono::high_resolution_clock::now();
    
    std::vector<std::thread> producers;
    std::vector<std::thread> consumers;
    
    for (int i = 0; i < numProducers; i++) {
        producers.emplace_back(producer, i);
    }
    
    for (int i = 0; i < numConsumers; i++) {
        consumers.emplace_back(consumer);
    }
    
    for (auto& thread : producers) {
        thread.join();
    }
    
    for (auto& thread : consumers) {
        thread.join();
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    int totalOps = numProducers * itemsPerThread * 2; // writes + reads
    
    std::cout << "\n⏱️  Duration: " << duration.count() << " ms" << std::endl;
    std::cout << "📊 Throughput: " << (totalOps * 1000.0 / duration.count()) 
              << " ops/sec" << std::endl;
    std::cout << "✅ Items produced: " << itemsProduced << std::endl;
    std::cout << "✅ Items consumed: " << itemsConsumed << std::endl;
    
    buffer.printStats();
}

// ============================================
// INTERACTIVE DEMO
// ============================================

class InteractiveLockFreeBuffer {
private:
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      LOCK-FREE BUFFER MENU                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Single Producer - Single Consumer (1M items)" << std::endl;
        std::cout << "  2. Multi Producer - Multi Consumer (balanced)" << std::endl;
        std::cout << "  3. High contention test (many threads)" << std::endl;
        std::cout << "  4. Custom benchmark" << std::endl;
        std::cout << "  5. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      LOCK-FREE CIRCULAR BUFFER                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    benchmarkSingleProducerSingleConsumer<int, 1024>(1000000);
                    break;
                
                case 2:
                    benchmarkMultiProducerMultiConsumer<int, 1024>(4, 4, 100000);
                    break;
                
                case 3:
                    benchmarkMultiProducerMultiConsumer<int, 512>(8, 8, 50000);
                    break;
                
                case 4: {
                    std::cout << "\n⚙️  Custom Configuration:" << std::endl;
                    
                    std::cout << "Number of producers: ";
                    int producers;
                    std::cin >> producers;
                    
                    std::cout << "Number of consumers: ";
                    int consumers;
                    std::cin >> consumers;
                    
                    std::cout << "Items per producer: ";
                    int items;
                    std::cin >> items;
                    
                    std::cin.ignore();
                    
                    benchmarkMultiProducerMultiConsumer<int, 1024>(producers, consumers, items);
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
    InteractiveLockFreeBuffer demo;
    demo.run();
    
    return 0;
}