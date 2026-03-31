// ============================================
// PRODUCER-CONSUMER SYSTEM WITH STATISTICS
// ============================================

#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <random>

// ============================================
// DATA ITEM
// ============================================

struct DataItem {
    int id;
    std::string data;
    std::chrono::system_clock::time_point producedTime;
    std::chrono::system_clock::time_point consumedTime;
    int producerId;
    int consumerId;
    
    DataItem(int itemId, const std::string& itemData, int prodId)
        : id(itemId), data(itemData), producerId(prodId), consumerId(-1) {
        producedTime = std::chrono::system_clock::now();
    }
    
    double getWaitTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            consumedTime - producedTime);
        return duration.count() / 1000.0;
    }
};

// ============================================
// THREAD-SAFE QUEUE
// ============================================

template<typename T>
class ThreadSafeQueue {
private:
    std::queue<T> queue;
    std::mutex mutex;
    std::condition_variable condVar;
    size_t maxSize;
    
public:
    ThreadSafeQueue(size_t max = 100) : maxSize(max) {}
    
    void push(const T& item) {
        std::unique_lock<std::mutex> lock(mutex);
        
        // Wait if queue is full
        condVar.wait(lock, [this] {
            return queue.size() < maxSize;
        });
        
        queue.push(item);
        condVar.notify_all();
    }
    
    bool tryPush(const T& item, int timeoutMs = 1000) {
        std::unique_lock<std::mutex> lock(mutex);
        
        if (!condVar.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] {
            return queue.size() < maxSize;
        })) {
            return false;
        }
        
        queue.push(item);
        condVar.notify_all();
        return true;
    }
    
    T pop() {
        std::unique_lock<std::mutex> lock(mutex);
        
        // Wait if queue is empty
        condVar.wait(lock, [this] {
            return !queue.empty();
        });
        
        T item = queue.front();
        queue.pop();
        condVar.notify_all();
        
        return item;
    }
    
    bool tryPop(T& item, int timeoutMs = 1000) {
        std::unique_lock<std::mutex> lock(mutex);
        
        if (!condVar.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this] {
            return !queue.empty();
        })) {
            return false;
        }
        
        item = queue.front();
        queue.pop();
        condVar.notify_all();
        return true;
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(mutex));
        return queue.size();
    }
    
    bool empty() const {
        std::lock_guard<std::mutex> lock(const_cast<std::mutex&>(mutex));
        return queue.empty();
    }
};

// ============================================
// STATISTICS TRACKER
// ============================================

class Statistics {
private:
    std::mutex mutex;
    
    std::atomic<int> itemsProduced{0};
    std::atomic<int> itemsConsumed{0};
    std::atomic<int> producerBlocks{0};
    std::atomic<int> consumerBlocks{0};
    
    std::vector<DataItem> processedItems;
    
    std::chrono::system_clock::time_point startTime;
    
public:
    Statistics() {
        startTime = std::chrono::system_clock::now();
    }
    
    void recordProduced() {
        itemsProduced++;
    }
    
    void recordConsumed() {
        itemsConsumed++;
    }
    
    void recordProducerBlock() {
        producerBlocks++;
    }
    
    void recordConsumerBlock() {
        consumerBlocks++;
    }
    
    void recordProcessedItem(const DataItem& item) {
        std::lock_guard<std::mutex> lock(mutex);
        processedItems.push_back(item);
    }
    
    void printStats() {
        auto now = std::chrono::system_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              PRODUCER-CONSUMER STATISTICS                      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << "⏱️  Runtime: " << duration.count() << " seconds" << std::endl;
        std::cout << "\n📊 Throughput:" << std::endl;
        std::cout << "  Items produced: " << itemsProduced << std::endl;
        std::cout << "  Items consumed: " << itemsConsumed << std::endl;
        
        if (duration.count() > 0) {
            std::cout << "  Production rate: " << (itemsProduced.load() / duration.count()) << " items/sec" << std::endl;
            std::cout << "  Consumption rate: " << (itemsConsumed.load() / duration.count()) << " items/sec" << std::endl;
        }
        
        std::cout << "\n🚧 Blocking Events:" << std::endl;
        std::cout << "  Producer blocks: " << producerBlocks << std::endl;
        std::cout << "  Consumer blocks: " << consumerBlocks << std::endl;
        
        std::lock_guard<std::mutex> lock(mutex);
        
        if (!processedItems.empty()) {
            double totalWait = 0;
            double minWait = processedItems[0].getWaitTime();
            double maxWait = processedItems[0].getWaitTime();
            
            for (const auto& item : processedItems) {
                double wait = item.getWaitTime();
                totalWait += wait;
                minWait = std::min(minWait, wait);
                maxWait = std::max(maxWait, wait);
            }
            
            std::cout << "\n⏳ Wait Times:" << std::endl;
            std::cout << "  Average: " << std::fixed << std::setprecision(3) 
                      << (totalWait / processedItems.size()) << " seconds" << std::endl;
            std::cout << "  Minimum: " << minWait << " seconds" << std::endl;
            std::cout << "  Maximum: " << maxWait << " seconds" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    void printRealtimeStats(size_t queueSize) {
        std::cout << "\r📊 Produced: " << std::setw(6) << itemsProduced 
                  << " | Consumed: " << std::setw(6) << itemsConsumed
                  << " | Queue: " << std::setw(4) << queueSize
                  << " | P-Blocks: " << std::setw(4) << producerBlocks
                  << " | C-Blocks: " << std::setw(4) << consumerBlocks
                  << std::flush;
    }
};

// ============================================
// PRODUCER-CONSUMER SYSTEM
// ============================================

class ProducerConsumerSystem {
private:
    ThreadSafeQueue<DataItem> queue;
    Statistics stats;
    
    std::atomic<bool> running{true};
    std::vector<std::thread> producers;
    std::vector<std::thread> consumers;
    
    void producerThread(int producerId, int itemCount, int delayMs) {
        std::cout << "🏭 Producer " << producerId << " started" << std::endl;
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(delayMs / 2, delayMs * 2);
        
        for (int i = 0; i < itemCount && running; i++) {
            std::string data = "Data-P" + std::to_string(producerId) + "-" + std::to_string(i);
            DataItem item(i, data, producerId);
            
            if (!queue.tryPush(item, 5000)) {
                stats.recordProducerBlock();
                std::cout << "⚠️  Producer " << producerId << " blocked" << std::endl;
            }
            
            stats.recordProduced();
            
            // Simulate production time
            std::this_thread::sleep_for(std::chrono::milliseconds(dist(gen)));
        }
        
        std::cout << "✅ Producer " << producerId << " finished" << std::endl;
    }
    
    void consumerThread(int consumerId, int delayMs) {
        std::cout << "🛒 Consumer " << consumerId << " started" << std::endl;
        
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(delayMs / 2, delayMs * 2);
        
        while (running) {
            DataItem item(0, "", 0);
            
            if (queue.tryPop(item, 1000)) {
                item.consumedTime = std::chrono::system_clock::now();
                item.consumerId = consumerId;
                
                // Simulate consumption time
                std::this_thread::sleep_for(std::chrono::milliseconds(dist(gen)));
                
                stats.recordConsumed();
                stats.recordProcessedItem(item);
            } else {
                stats.recordConsumerBlock();
            }
        }
        
        std::cout << "✅ Consumer " << consumerId << " finished" << std::endl;
    }
    
    void monitorThread() {
        while (running) {
            stats.printRealtimeStats(queue.size());
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
        }
    }
    
public:
    ProducerConsumerSystem(size_t queueSize = 10) : queue(queueSize) {}
    
    void start(int numProducers, int numConsumers, int itemsPerProducer, 
               int producerDelay, int consumerDelay) {
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║    STARTING PRODUCER-CONSUMER SYSTEM           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "⚙️  Configuration:" << std::endl;
        std::cout << "  Producers: " << numProducers << std::endl;
        std::cout << "  Consumers: " << numConsumers << std::endl;
        std::cout << "  Items per producer: " << itemsPerProducer << std::endl;
        std::cout << "  Queue size: " << queue.size() << std::endl;
        std::cout << "\n";
        
        running = true;
        
        // Start monitor thread
        std::thread monitor(&ProducerConsumerSystem::monitorThread, this);
        
        // Start producers
        for (int i = 0; i < numProducers; i++) {
            producers.emplace_back(&ProducerConsumerSystem::producerThread, 
                                  this, i, itemsPerProducer, producerDelay);
        }
        
        // Start consumers
        for (int i = 0; i < numConsumers; i++) {
            consumers.emplace_back(&ProducerConsumerSystem::consumerThread, 
                                  this, i, consumerDelay);
        }
        
        // Wait for producers to finish
        for (auto& producer : producers) {
            producer.join();
        }
        
        std::cout << "\n\n✅ All producers finished" << std::endl;
        std::cout << "⏳ Waiting for consumers to drain queue..." << std::endl;
        
        // Wait for queue to be empty
        while (!queue.empty()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        std::this_thread::sleep_for(std::chrono::seconds(1));
        
        // Stop consumers
        running = false;
        
        for (auto& consumer : consumers) {
            consumer.join();
        }
        
        monitor.join();
        
        std::cout << "\n\n✅ All consumers finished" << std::endl;
        
        stats.printStats();
    }
};

// ============================================
// INTERACTIVE DEMO
// ============================================

class InteractiveProducerConsumer {
private:
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      PRODUCER-CONSUMER MENU                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Run balanced scenario (equal producers/consumers)" << std::endl;
        std::cout << "  2. Run producer-heavy scenario" << std::endl;
        std::cout << "  3. Run consumer-heavy scenario" << std::endl;
        std::cout << "  4. Run custom scenario" << std::endl;
        std::cout << "  5. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void runScenario(int numProducers, int numConsumers, int itemsPerProducer,
                    int queueSize, int producerDelay, int consumerDelay) {
        ProducerConsumerSystem system(queueSize);
        system.start(numProducers, numConsumers, itemsPerProducer, 
                    producerDelay, consumerDelay);
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      PRODUCER-CONSUMER SYSTEM                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    std::cout << "\n📊 Running balanced scenario..." << std::endl;
                    runScenario(3, 3, 20, 10, 100, 100);
                    break;
                
                case 2:
                    std::cout << "\n📊 Running producer-heavy scenario..." << std::endl;
                    runScenario(5, 2, 15, 10, 50, 150);
                    break;
                
                case 3:
                    std::cout << "\n📊 Running consumer-heavy scenario..." << std::endl;
                    runScenario(2, 5, 20, 10, 150, 50);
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
                    
                    std::cout << "Queue size: ";
                    int queueSize;
                    std::cin >> queueSize;
                    
                    std::cout << "Producer delay (ms): ";
                    int prodDelay;
                    std::cin >> prodDelay;
                    
                    std::cout << "Consumer delay (ms): ";
                    int consDelay;
                    std::cin >> consDelay;
                    
                    std::cin.ignore();
                    
                    runScenario(producers, consumers, items, queueSize, prodDelay, consDelay);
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
    InteractiveProducerConsumer demo;
    demo.run();
    
    return 0;
}