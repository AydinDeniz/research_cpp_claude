#include <iostream>
#include <thread>
#include <mutex>
#include <shared_mutex>
#include <atomic>
#include <vector>
#include <chrono>
#include <iomanip>
#include <random>
#include <condition_variable>

// ============================================================================
// THREAD-SAFE COUNTER
// ============================================================================

class UnsafeCounter {
private:
    int count_;
    
public:
    UnsafeCounter() : count_(0) {}
    
    void increment() {
        // RACE CONDITION: Not thread-safe!
        int temp = count_;
        std::this_thread::sleep_for(std::chrono::microseconds(1));
        count_ = temp + 1;
    }
    
    int get() const {
        return count_;
    }
};

class SafeCounter {
private:
    int count_;
    mutable std::mutex mutex_;
    
public:
    SafeCounter() : count_(0) {}
    
    void increment() {
        std::lock_guard<std::mutex> lock(mutex_);
        count_++;
    }
    
    int get() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return count_;
    }
};

class AtomicCounter {
private:
    std::atomic<int> count_;
    
public:
    AtomicCounter() : count_(0) {}
    
    void increment() {
        count_.fetch_add(1, std::memory_order_relaxed);
    }
    
    int get() const {
        return count_.load(std::memory_order_relaxed);
    }
};

// ============================================================================
// THREAD-SAFE BANK ACCOUNT
// ============================================================================

class BankAccount {
private:
    double balance_;
    mutable std::mutex mutex_;
    std::string accountId_;
    
public:
    BankAccount(const std::string& id, double initialBalance = 0.0)
        : balance_(initialBalance), accountId_(id) {}
    
    bool deposit(double amount) {
        if (amount <= 0) return false;
        
        std::lock_guard<std::mutex> lock(mutex_);
        balance_ += amount;
        
        std::cout << "[" << accountId_ << "] Deposited $" << amount 
                 << " | Balance: $" << balance_ << std::endl;
        
        return true;
    }
    
    bool withdraw(double amount) {
        if (amount <= 0) return false;
        
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (balance_ >= amount) {
            balance_ -= amount;
            
            std::cout << "[" << accountId_ << "] Withdrew $" << amount 
                     << " | Balance: $" << balance_ << std::endl;
            
            return true;
        }
        
        std::cout << "[" << accountId_ << "] Insufficient funds for $" << amount << std::endl;
        return false;
    }
    
    bool transfer(BankAccount& other, double amount) {
        if (amount <= 0) return false;
        
        // Prevent deadlock by locking in consistent order
        std::mutex& first = (this < &other) ? mutex_ : other.mutex_;
        std::mutex& second = (this < &other) ? other.mutex_ : mutex_;
        
        std::lock_guard<std::mutex> lock1(first);
        std::lock_guard<std::mutex> lock2(second);
        
        if (balance_ >= amount) {
            balance_ -= amount;
            other.balance_ += amount;
            
            std::cout << "[" << accountId_ << "] Transferred $" << amount 
                     << " to [" << other.accountId_ << "]" << std::endl;
            
            return true;
        }
        
        return false;
    }
    
    double getBalance() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return balance_;
    }
    
    std::string getId() const {
        return accountId_;
    }
};

// ============================================================================
// READER-WRITER LOCK EXAMPLE
// ============================================================================

class ThreadSafeDatabase {
private:
    std::map<std::string, std::string> data_;
    mutable std::shared_mutex mutex_;
    
public:
    void write(const std::string& key, const std::string& value) {
        std::unique_lock<std::shared_mutex> lock(mutex_);
        
        data_[key] = value;
        
        std::cout << "[WRITE] " << key << " = " << value << std::endl;
        
        // Simulate slow write
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    
    std::string read(const std::string& key) const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        
        auto it = data_.find(key);
        std::string value = (it != data_.end()) ? it->second : "NOT_FOUND";
        
        std::cout << "[READ] " << key << " = " << value << std::endl;
        
        // Simulate read operation
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        
        return value;
    }
    
    size_t size() const {
        std::shared_lock<std::shared_mutex> lock(mutex_);
        return data_.size();
    }
};

// ============================================================================
// PRODUCER-CONSUMER PATTERN
// ============================================================================

template<typename T>
class ThreadSafeQueue {
private:
    std::queue<T> queue_;
    mutable std::mutex mutex_;
    std::condition_variable condVar_;
    size_t maxSize_;
    
public:
    ThreadSafeQueue(size_t maxSize = 100) : maxSize_(maxSize) {}
    
    void push(const T& item) {
        std::unique_lock<std::mutex> lock(mutex_);
        
        // Wait if queue is full
        condVar_.wait(lock, [this] { return queue_.size() < maxSize_; });
        
        queue_.push(item);
        
        std::cout << "[PRODUCER] Added item | Queue size: " << queue_.size() << std::endl;
        
        condVar_.notify_one();
    }
    
    T pop() {
        std::unique_lock<std::mutex> lock(mutex_);
        
        // Wait if queue is empty
        condVar_.wait(lock, [this] { return !queue_.empty(); });
        
        T item = queue_.front();
        queue_.pop();
        
        std::cout << "[CONSUMER] Removed item | Queue size: " << queue_.size() << std::endl;
        
        condVar_.notify_one();
        
        return item;
    }
    
    bool tryPop(T& item) {
        std::lock_guard<std::mutex> lock(mutex_);
        
        if (queue_.empty()) {
            return false;
        }
        
        item = queue_.front();
        queue_.pop();
        
        condVar_.notify_one();
        
        return true;
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.size();
    }
    
    bool empty() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return queue_.empty();
    }
};

// ============================================================================
// DEMONSTRATION FUNCTIONS
// ============================================================================

void demonstrateRaceCondition() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              RACE CONDITION DEMONSTRATION                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    const int numThreads = 10;
    const int incrementsPerThread = 100;
    
    // Unsafe counter
    {
        std::cout << "\n=== Unsafe Counter (Race Condition) ===" << std::endl;
        
        UnsafeCounter counter;
        std::vector<std::thread> threads;
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back([&counter, incrementsPerThread]() {
                for (int j = 0; j < incrementsPerThread; j++) {
                    counter.increment();
                }
            });
        }
        
        for (auto& t : threads) {
            t.join();
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        int expected = numThreads * incrementsPerThread;
        int actual = counter.get();
        
        std::cout << "Expected: " << expected << std::endl;
        std::cout << "Actual:   " << actual << std::endl;
        std::cout << "Lost:     " << (expected - actual) << " increments" << std::endl;
        std::cout << "Time:     " << duration.count() << " ms" << std::endl;
        
        if (actual != expected) {
            std::cout << "✗ RACE CONDITION DETECTED!" << std::endl;
        }
    }
    
    // Safe counter with mutex
    {
        std::cout << "\n=== Safe Counter (Mutex Protection) ===" << std::endl;
        
        SafeCounter counter;
        std::vector<std::thread> threads;
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back([&counter, incrementsPerThread]() {
                for (int j = 0; j < incrementsPerThread; j++) {
                    counter.increment();
                }
            });
        }
        
        for (auto& t : threads) {
            t.join();
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        int expected = numThreads * incrementsPerThread;
        int actual = counter.get();
        
        std::cout << "Expected: " << expected << std::endl;
        std::cout << "Actual:   " << actual << std::endl;
        std::cout << "Time:     " << duration.count() << " ms" << std::endl;
        
        if (actual == expected) {
            std::cout << "✓ NO RACE CONDITION!" << std::endl;
        }
    }
    
    // Atomic counter
    {
        std::cout << "\n=== Atomic Counter (Lock-Free) ===" << std::endl;
        
        AtomicCounter counter;
        std::vector<std::thread> threads;
        
        auto start = std::chrono::high_resolution_clock::now();
        
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back([&counter, incrementsPerThread]() {
                for (int j = 0; j < incrementsPerThread; j++) {
                    counter.increment();
                }
            });
        }
        
        for (auto& t : threads) {
            t.join();
        }
        
        auto end = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        
        int expected = numThreads * incrementsPerThread;
        int actual = counter.get();
        
        std::cout << "Expected: " << expected << std::endl;
        std::cout << "Actual:   " << actual << std::endl;
        std::cout << "Time:     " << duration.count() << " ms" << std::endl;
        
        if (actual == expected) {
            std::cout << "✓ NO RACE CONDITION (Fastest)!" << std::endl;
        }
    }
}

void demonstrateBankAccount() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              BANK ACCOUNT DEMONSTRATION                        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    BankAccount account1("ACC001", 1000.0);
    BankAccount account2("ACC002", 500.0);
    
    std::vector<std::thread> threads;
    
    // Multiple deposits
    for (int i = 0; i < 5; i++) {
        threads.emplace_back([&account1, i]() {
            account1.deposit(50.0 + i * 10);
        });
    }
    
    // Multiple withdrawals
    for (int i = 0; i < 5; i++) {
        threads.emplace_back([&account1, i]() {
            account1.withdraw(30.0 + i * 5);
        });
    }
    
    // Transfers
    for (int i = 0; i < 3; i++) {
        threads.emplace_back([&account1, &account2]() {
            account1.transfer(account2, 100.0);
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    std::cout << "\n=== Final Balances ===" << std::endl;
    std::cout << account1.getId() << ": $" << account1.getBalance() << std::endl;
    std::cout << account2.getId() << ": $" << account2.getBalance() << std::endl;
}

void demonstrateReaderWriter() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           READER-WRITER LOCK DEMONSTRATION                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    ThreadSafeDatabase db;
    std::vector<std::thread> threads;
    
    // Writers
    for (int i = 0; i < 3; i++) {
        threads.emplace_back([&db, i]() {
            db.write("key" + std::to_string(i), "value" + std::to_string(i));
        });
    }
    
    // Readers (can run concurrently)
    for (int i = 0; i < 10; i++) {
        threads.emplace_back([&db, i]() {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            db.read("key" + std::to_string(i % 3));
        });
    }
    
    for (auto& t : threads) {
        t.join();
    }
    
    std::cout << "\nDatabase size: " << db.size() << std::endl;
}

void demonstrateProducerConsumer() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║         PRODUCER-CONSUMER PATTERN DEMONSTRATION                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    ThreadSafeQueue<int> queue(10);
    std::atomic<bool> done{false};
    
    // Producer thread
    std::thread producer([&queue, &done]() {
        for (int i = 0; i < 20; i++) {
            queue.push(i);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        done = true;
    });
    
    // Consumer threads
    std::vector<std::thread> consumers;
    for (int i = 0; i < 3; i++) {
        consumers.emplace_back([&queue, &done, i]() {
            while (!done || !queue.empty()) {
                int item;
                if (queue.tryPop(item)) {
                    std::cout << "[Consumer " << i << "] Got item: " << item << std::endl;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        });
    }
    
    producer.join();
    for (auto& c : consumers) {
        c.join();
    }
    
    std::cout << "\n✓ All items processed!" << std::endl;
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║           RACE CONDITION PREVENTION DEMONSTRATION              ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    while (true) {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Race Condition Demo                 ║" << std::endl;
        std::cout << "║ 2. Bank Account Demo                   ║" << std::endl;
        std::cout << "║ 3. Reader-Writer Lock Demo             ║" << std::endl;
        std::cout << "║ 4. Producer-Consumer Demo              ║" << std::endl;
        std::cout << "║ 5. Exit                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 5) break;
        
        switch (choice) {
            case 1:
                demonstrateRaceCondition();
                break;
                
            case 2:
                demonstrateBankAccount();
                break;
                
            case 3:
                demonstrateReaderWriter();
                break;
                
            case 4:
                demonstrateProducerConsumer();
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
    
    std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Program completed successfully!      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    
    return 0;
}