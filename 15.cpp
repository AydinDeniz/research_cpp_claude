// ============================================
// PRODUCER-CONSUMER MULTITHREADED PROGRAM
// ============================================

#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <chrono>
#include <atomic>
#include <random>
#include <iomanip>
#include <sstream>

// ============================================
// THREAD-SAFE QUEUE (BOUNDED BUFFER)
// ============================================

template<typename T>
class ThreadSafeQueue {
private:
    std::queue<T> queue;
    std::mutex mutex;
    std::condition_variable condVar;
    size_t maxSize;
    bool finished;
    
public:
    ThreadSafeQueue(size_t max = 10) : maxSize(max), finished(false) {}
    
    // Producer: Add item to queue (blocks if full)
    void push(const T& item) {
        std::unique_lock<std::mutex> lock(mutex);
        
        // Wait until queue has space
        condVar.wait(lock, [this]() {
            return queue.size() < maxSize || finished;
        });
        
        if (finished) return;
        
        queue.push(item);
        
        // Notify consumer that data is available
        condVar.notify_one();
    }
    
    // Consumer: Remove item from queue (blocks if empty)
    bool pop(T& item) {
        std::unique_lock<std::mutex> lock(mutex);
        
        // Wait until queue has data or production is finished
        condVar.wait(lock, [this]() {
            return !queue.empty() || finished;
        });
        
        if (queue.empty()) {
            return false;  // No more items and production finished
        }
        
        item = queue.front();
        queue.pop();
        
        // Notify producer that space is available
        condVar.notify_one();
        
        return true;
    }
    
    // Signal that production is complete
    void setFinished() {
        std::unique_lock<std::mutex> lock(mutex);
        finished = true;
        condVar.notify_all();
    }
    
    // Get current queue size
    size_t size() {
        std::lock_guard<std::mutex> lock(mutex);
        return queue.size();
    }
    
    // Check if queue is empty
    bool empty() {
        std::lock_guard<std::mutex> lock(mutex);
        return queue.empty();
    }
};

// ============================================
// THREAD-SAFE LOGGER
// ============================================

class Logger {
private:
    std::mutex mutex;
    
    std::string getTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S")
            << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
public:
    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex);
        std::cout << "[" << getTimestamp() << "] " << message << std::endl;
    }
    
    void logProducer(int threadId, int value) {
        std::ostringstream oss;
        oss << "🏭 Producer-" << threadId << " produced: " << std::setw(4) << value;
        log(oss.str());
    }
    
    void logConsumer(int threadId, int value) {
        std::ostringstream oss;
        oss << "📦 Consumer-" << threadId << " consumed: " << std::setw(4) << value;
        log(oss.str());
    }
    
    void logQueueStatus(size_t size, size_t maxSize) {
        std::ostringstream oss;
        oss << "📊 Queue status: [" << size << "/" << maxSize << "] ";
        
        // Visual representation
        int filled = (size * 20) / maxSize;
        oss << "[";
        for (int i = 0; i < 20; i++) {
            oss << (i < filled ? "█" : "░");
        }
        oss << "]";
        
        log(oss.str());
    }
};

// ============================================
// PRODUCER FUNCTION
// ============================================

void producer(int id, ThreadSafeQueue<int>& queue, Logger& logger, 
              int itemCount, int minDelay, int maxDelay) {
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> valueDist(1, 100);
    std::uniform_int_distribution<> delayDist(minDelay, maxDelay);
    
    logger.log("🚀 Producer-" + std::to_string(id) + " started");
    
    for (int i = 0; i < itemCount; i++) {
        int value = valueDist(gen);
        
        queue.push(value);
        logger.logProducer(id, value);
        
        // Simulate production time
        std::this_thread::sleep_for(std::chrono::milliseconds(delayDist(gen)));
    }
    
    logger.log("✅ Producer-" + std::to_string(id) + " finished");
}

// ============================================
// CONSUMER FUNCTION
// ============================================

void consumer(int id, ThreadSafeQueue<int>& queue, Logger& logger,
              int minDelay, int maxDelay, std::atomic<int>& totalConsumed) {
    
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> delayDist(minDelay, maxDelay);
    
    logger.log("🚀 Consumer-" + std::to_string(id) + " started");
    
    int localCount = 0;
    
    while (true) {
        int value;
        
        if (!queue.pop(value)) {
            break;  // Queue is empty and production finished
        }
        
        logger.logConsumer(id, value);
        localCount++;
        totalConsumed++;
        
        // Simulate consumption time
        std::this_thread::sleep_for(std::chrono::milliseconds(delayDist(gen)));
    }
    
    logger.log("✅ Consumer-" + std::to_string(id) + " finished (consumed " + 
               std::to_string(localCount) + " items)");
}

// ============================================
// QUEUE MONITOR (OPTIONAL)
// ============================================

void queueMonitor(ThreadSafeQueue<int>& queue, Logger& logger, 
                  std::atomic<bool>& running, size_t maxSize) {
    
    logger.log("📊 Queue monitor started");
    
    while (running) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
        logger.logQueueStatus(queue.size(), maxSize);
    }
    
    logger.log("📊 Queue monitor stopped");
}

// ============================================
// DEMO 1: BASIC PRODUCER-CONSUMER
// ============================================

void demo1_basic() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Producer-Consumer Pattern     ║" << std::endl;
    std::cout << "║   1 Producer → Queue → 1 Consumer              ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;
    
    Logger logger;
    ThreadSafeQueue<int> queue(5);  // Max 5 items in queue
    std::atomic<int> totalConsumed(0);
    
    const int ITEMS_TO_PRODUCE = 10;
    
    // Start consumer thread
    std::thread consumerThread(consumer, 1, std::ref(queue), std::ref(logger), 
                               100, 300, std::ref(totalConsumed));
    
    // Start producer thread
    std::thread producerThread(producer, 1, std::ref(queue), std::ref(logger), 
                               ITEMS_TO_PRODUCE, 50, 200);
    
    // Wait for producer to finish
    producerThread.join();
    
    // Signal that production is complete
    queue.setFinished();
    
    // Wait for consumer to finish
    consumerThread.join();
    
    std::cout << "\n";
    logger.log("═══════════════════════════════════════════════");
    logger.log("Total items consumed: " + std::to_string(totalConsumed.load()));
    logger.log("═══════════════════════════════════════════════");
}

// ============================================
// DEMO 2: MULTIPLE PRODUCERS AND CONSUMERS
// ============================================

void demo2_multiple() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Multiple Producers & Consumers       ║" << std::endl;
    std::cout << "║   3 Producers → Queue → 2 Consumers            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;
    
    Logger logger;
    ThreadSafeQueue<int> queue(10);  // Max 10 items in queue
    std::atomic<int> totalConsumed(0);
    std::atomic<bool> monitorRunning(true);
    
    const int NUM_PRODUCERS = 3;
    const int NUM_CONSUMERS = 2;
    const int ITEMS_PER_PRODUCER = 15;
    
    std::vector<std::thread> threads;
    
    // Start queue monitor
    threads.emplace_back(queueMonitor, std::ref(queue), std::ref(logger), 
                        std::ref(monitorRunning), 10);
    
    // Start consumer threads
    for (int i = 1; i <= NUM_CONSUMERS; i++) {
        threads.emplace_back(consumer, i, std::ref(queue), std::ref(logger), 
                           150, 400, std::ref(totalConsumed));
    }
    
    // Start producer threads
    for (int i = 1; i <= NUM_PRODUCERS; i++) {
        threads.emplace_back(producer, i, std::ref(queue), std::ref(logger), 
                           ITEMS_PER_PRODUCER, 100, 300);
    }
    
    // Wait for all producers to finish
    for (int i = NUM_CONSUMERS + 1; i < threads.size(); i++) {
        threads[i].join();
    }
    
    // Signal that production is complete
    queue.setFinished();
    
    // Wait for all consumers to finish
    for (int i = 1; i <= NUM_CONSUMERS; i++) {
        threads[i].join();
    }
    
    // Stop monitor
    monitorRunning = false;
    threads[0].join();
    
    std::cout << "\n";
    logger.log("═══════════════════════════════════════════════");
    logger.log("Total items produced: " + std::to_string(NUM_PRODUCERS * ITEMS_PER_PRODUCER));
    logger.log("Total items consumed: " + std::to_string(totalConsumed.load()));
    logger.log("═══════════════════════════════════════════════");
}

// ============================================
// DEMO 3: PIPELINE PROCESSING
// ============================================

void demo3_pipeline() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Pipeline Processing                  ║" << std::endl;
    std::cout << "║   Producer → Stage1 → Stage2 → Consumer        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;
    
    Logger logger;
    ThreadSafeQueue<int> queue1(5);
    ThreadSafeQueue<int> queue2(5);
    ThreadSafeQueue<int> queue3(5);
    std::atomic<int> totalConsumed(0);
    
    const int ITEMS_TO_PRODUCE = 10;
    
    // Stage 1: Producer
    std::thread stage1([&]() {
        logger.log("🚀 Stage 1 (Producer) started");
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dist(1, 50);
        
        for (int i = 0; i < ITEMS_TO_PRODUCE; i++) {
            int value = dist(gen);
            queue1.push(value);
            logger.log("Stage 1: Generated " + std::to_string(value));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        queue1.setFinished();
        logger.log("✅ Stage 1 finished");
    });
    
    // Stage 2: Multiply by 2
    std::thread stage2([&]() {
        logger.log("🚀 Stage 2 (Multiply x2) started");
        int value;
        
        while (queue1.pop(value)) {
            int result = value * 2;
            queue2.push(result);
            logger.log("Stage 2: " + std::to_string(value) + " × 2 = " + std::to_string(result));
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
        }
        queue2.setFinished();
        logger.log("✅ Stage 2 finished");
    });
    
    // Stage 3: Add 10
    std::thread stage3([&]() {
        logger.log("🚀 Stage 3 (Add +10) started");
        int value;
        
        while (queue2.pop(value)) {
            int result = value + 10;
            queue3.push(result);
            logger.log("Stage 3: " + std::to_string(value) + " + 10 = " + std::to_string(result));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        queue3.setFinished();
        logger.log("✅ Stage 3 finished");
    });
    
    // Stage 4: Final Consumer
    std::thread stage4([&]() {
        logger.log("🚀 Stage 4 (Consumer) started");
        int value;
        
        while (queue3.pop(value)) {
            logger.log("Stage 4: Final result = " + std::to_string(value));
            totalConsumed++;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        logger.log("✅ Stage 4 finished");
    });
    
    stage1.join();
    stage2.join();
    stage3.join();
    stage4.join();
    
    std::cout << "\n";
    logger.log("═══════════════════════════════════════════════");
    logger.log("Pipeline processed " + std::to_string(totalConsumed.load()) + " items");
    logger.log("═══════════════════════════════════════════════");
}

// ============================================
// DEMO 4: PRIORITY QUEUE
// ============================================

struct PriorityItem {
    int value;
    int priority;
    
    bool operator<(const PriorityItem& other) const {
        return priority < other.priority;  // Higher priority first
    }
};

template<typename T>
class PriorityThreadSafeQueue {
private:
    std::priority_queue<T> queue;
    std::mutex mutex;
    std::condition_variable condVar;
    bool finished;
    
public:
    PriorityThreadSafeQueue() : finished(false) {}
    
    void push(const T& item) {
        std::unique_lock<std::mutex> lock(mutex);
        queue.push(item);
        condVar.notify_one();
    }
    
    bool pop(T& item) {
        std::unique_lock<std::mutex> lock(mutex);
        
        condVar.wait(lock, [this]() {
            return !queue.empty() || finished;
        });
        
        if (queue.empty()) return false;
        
        item = queue.top();
        queue.pop();
        return true;
    }
    
    void setFinished() {
        std::unique_lock<std::mutex> lock(mutex);
        finished = true;
        condVar.notify_all();
    }
};

void demo4_priority() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Priority Queue                       ║" << std::endl;
    std::cout << "║   Items processed by priority                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;
    
    Logger logger;
    PriorityThreadSafeQueue<PriorityItem> queue;
    
    // Producer
    std::thread producerThread([&]() {
        logger.log("🚀 Priority Producer started");
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> valueDist(1, 100);
        std::uniform_int_distribution<> priorityDist(1, 5);
        
        for (int i = 0; i < 10; i++) {
            PriorityItem item;
            item.value = valueDist(gen);
            item.priority = priorityDist(gen);
            
            queue.push(item);
            logger.log("Produced: Value=" + std::to_string(item.value) + 
                      ", Priority=" + std::to_string(item.priority));
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        queue.setFinished();
        logger.log("✅ Priority Producer finished");
    });
    
    // Consumer
    std::thread consumerThread([&]() {
        logger.log("🚀 Priority Consumer started");
        PriorityItem item;
        
        while (queue.pop(item)) {
            logger.log("Consumed: Value=" + std::to_string(item.value) + 
                      ", Priority=" + std::to_string(item.priority) + " ⭐");
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        logger.log("✅ Priority Consumer finished");
    });
    
    producerThread.join();
    consumerThread.join();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   MULTITHREADED PRODUCER-CONSUMER PATTERNS     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    // Run all demos
    demo1_basic();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo2_multiple();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo3_pipeline();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo4_priority();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << std::endl;
    
    return 0;
}