// ============================================
// THREAD POOL WITH JOB PRIORITIZATION
// ============================================

#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <vector>
#include <functional>
#include <atomic>
#include <chrono>
#include <iomanip>

// ============================================
// JOB STRUCTURE
// ============================================

struct Job {
    int id;
    int priority;
    std::function<void()> task;
    std::chrono::system_clock::time_point submittedTime;
    std::chrono::system_clock::time_point startTime;
    std::chrono::system_clock::time_point endTime;
    
    Job(int jobId, int prio, std::function<void()> t) 
        : id(jobId), priority(prio), task(t) {
        submittedTime = std::chrono::system_clock::now();
    }
    
    bool operator<(const Job& other) const {
        return priority < other.priority; // Higher priority first
    }
    
    double getWaitTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            startTime - submittedTime);
        return duration.count() / 1000.0;
    }
    
    double getExecutionTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            endTime - startTime);
        return duration.count() / 1000.0;
    }
};

// ============================================
// THREAD POOL CLASS
// ============================================

class ThreadPool {
private:
    std::vector<std::thread> workers;
    std::priority_queue<Job> jobQueue;
    
    std::mutex queueMutex;
    std::condition_variable condition;
    
    std::atomic<bool> stop;
    std::atomic<int> activeThreads;
    std::atomic<int> totalJobsProcessed;
    
    int minThreads;
    int maxThreads;
    int currentThreads;
    
    std::mutex statsMutex;
    std::vector<Job> completedJobs;
    
    void workerThread(int threadId) {
        std::cout << "🔧 Worker thread " << threadId << " started" << std::endl;
        
        while (true) {
            Job job(0, 0, nullptr);
            
            {
                std::unique_lock<std::mutex> lock(queueMutex);
                
                condition.wait(lock, [this] {
                    return stop || !jobQueue.empty();
                });
                
                if (stop && jobQueue.empty()) {
                    break;
                }
                
                if (!jobQueue.empty()) {
                    job = jobQueue.top();
                    jobQueue.pop();
                }
            }
            
            if (job.task) {
                activeThreads++;
                
                job.startTime = std::chrono::system_clock::now();
                
                std::cout << "⚙️  Thread " << threadId << " executing job " 
                          << job.id << " (priority " << job.priority << ")" << std::endl;
                
                try {
                    job.task();
                } catch (const std::exception& e) {
                    std::cerr << "❌ Job " << job.id << " failed: " << e.what() << std::endl;
                }
                
                job.endTime = std::chrono::system_clock::now();
                
                {
                    std::lock_guard<std::mutex> lock(statsMutex);
                    completedJobs.push_back(job);
                }
                
                totalJobsProcessed++;
                activeThreads--;
                
                std::cout << "✅ Thread " << threadId << " completed job " 
                          << job.id << std::endl;
            }
        }
        
        std::cout << "🛑 Worker thread " << threadId << " stopped" << std::endl;
    }
    
    void scaleThreads() {
        int queueSize = 0;
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            queueSize = jobQueue.size();
        }
        
        // Scale up if queue is large and we're below max threads
        if (queueSize > currentThreads * 2 && currentThreads < maxThreads) {
            int newThreads = std::min(maxThreads - currentThreads, 2);
            
            for (int i = 0; i < newThreads; i++) {
                int threadId = currentThreads++;
                workers.emplace_back(&ThreadPool::workerThread, this, threadId);
                std::cout << "📈 Scaled up: Added thread " << threadId << std::endl;
            }
        }
        // Scale down if queue is small and we're above min threads
        else if (queueSize == 0 && activeThreads == 0 && currentThreads > minThreads) {
            // Note: Actual thread removal is complex; this is simplified
            std::cout << "📉 Scale down opportunity detected" << std::endl;
        }
    }
    
public:
    ThreadPool(int minWorkers = 2, int maxWorkers = 8) 
        : stop(false), activeThreads(0), totalJobsProcessed(0),
          minThreads(minWorkers), maxThreads(maxWorkers), currentThreads(0) {
        
        // Start with minimum threads
        for (int i = 0; i < minThreads; i++) {
            workers.emplace_back(&ThreadPool::workerThread, this, i);
            currentThreads++;
        }
        
        std::cout << "✅ Thread pool created with " << minThreads 
                  << " threads (max: " << maxThreads << ")" << std::endl;
    }
    
    ~ThreadPool() {
        shutdown();
    }
    
    void submitJob(int priority, std::function<void()> task) {
        static int jobIdCounter = 0;
        
        Job job(++jobIdCounter, priority, task);
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            jobQueue.push(job);
        }
        
        condition.notify_one();
        
        std::cout << "📥 Job " << job.id << " submitted (priority " 
                  << priority << ")" << std::endl;
        
        // Check if we should scale
        scaleThreads();
    }
    
    void waitForCompletion() {
        while (true) {
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                if (jobQueue.empty() && activeThreads == 0) {
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
        std::cout << "✅ All jobs completed" << std::endl;
    }
    
    void shutdown() {
        std::cout << "🛑 Shutting down thread pool..." << std::endl;
        
        stop = true;
        condition.notify_all();
        
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        
        std::cout << "✅ Thread pool shut down" << std::endl;
    }
    
    void printStats() {
        std::lock_guard<std::mutex> lock(statsMutex);
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    THREAD POOL STATISTICS                      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << "📊 General Statistics:" << std::endl;
        std::cout << "  Total jobs processed: " << totalJobsProcessed << std::endl;
        std::cout << "  Current threads: " << currentThreads << std::endl;
        std::cout << "  Active threads: " << activeThreads << std::endl;
        std::cout << "  Queue size: " << jobQueue.size() << std::endl;
        
        if (!completedJobs.empty()) {
            double totalWait = 0;
            double totalExec = 0;
            
            std::cout << "\n📋 Completed Jobs:" << std::endl;
            std::cout << std::left << std::setw(10) << "Job ID"
                      << std::setw(12) << "Priority"
                      << std::setw(15) << "Wait (s)"
                      << std::setw(15) << "Exec (s)" << std::endl;
            std::cout << std::string(52, '─') << std::endl;
            
            for (const auto& job : completedJobs) {
                double wait = job.getWaitTime();
                double exec = job.getExecutionTime();
                
                totalWait += wait;
                totalExec += exec;
                
                std::cout << std::left << std::setw(10) << job.id
                          << std::setw(12) << job.priority
                          << std::setw(15) << std::fixed << std::setprecision(3) << wait
                          << std::setw(15) << exec << std::endl;
            }
            
            std::cout << std::string(52, '─') << std::endl;
            std::cout << "Average wait time: " << (totalWait / completedJobs.size()) << " s" << std::endl;
            std::cout << "Average execution time: " << (totalExec / completedJobs.size()) << " s" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    int getQueueSize() const {
        return jobQueue.size();
    }
    
    int getActiveThreads() const {
        return activeThreads;
    }
};

// ============================================
// DEMO TASKS
// ============================================

void cpuIntensiveTask(int duration) {
    auto start = std::chrono::high_resolution_clock::now();
    
    while (true) {
        auto now = std::chrono::high_resolution_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - start);
        
        if (elapsed.count() >= duration) {
            break;
        }
        
        // Simulate CPU work
        volatile int dummy = 0;
        for (int i = 0; i < 100000; i++) {
            dummy += i;
        }
    }
}

void ioTask(int duration) {
    std::this_thread::sleep_for(std::chrono::milliseconds(duration));
}

// ============================================
// INTERACTIVE DEMO
// ============================================

class InteractiveThreadPool {
private:
    ThreadPool* pool;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          THREAD POOL MENU                      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Submit CPU-intensive job" << std::endl;
        std::cout << "  2. Submit I/O job" << std::endl;
        std::cout << "  3. Submit batch jobs" << std::endl;
        std::cout << "  4. Wait for completion" << std::endl;
        std::cout << "  5. View statistics" << std::endl;
        std::cout << "  6. Run demo scenario" << std::endl;
        std::cout << "  7. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void runDemoScenario() {
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO: Mixed Priority Jobs" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        // Submit high priority jobs
        for (int i = 0; i < 3; i++) {
            pool->submitJob(10, [i]() {
                std::cout << "🔴 High priority job " << i << " executing" << std::endl;
                cpuIntensiveTask(500);
            });
        }
        
        // Submit low priority jobs
        for (int i = 0; i < 5; i++) {
            pool->submitJob(1, [i]() {
                std::cout << "🔵 Low priority job " << i << " executing" << std::endl;
                ioTask(300);
            });
        }
        
        // Submit medium priority jobs
        for (int i = 0; i < 4; i++) {
            pool->submitJob(5, [i]() {
                std::cout << "🟡 Medium priority job " << i << " executing" << std::endl;
                cpuIntensiveTask(400);
            });
        }
        
        std::cout << "\n📊 Submitted 12 jobs with different priorities" << std::endl;
        std::cout << "⏳ Waiting for completion..." << std::endl;
        
        pool->waitForCompletion();
        pool->printStats();
    }
    
public:
    InteractiveThreadPool() : pool(nullptr) {}
    
    ~InteractiveThreadPool() {
        delete pool;
    }
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      THREAD POOL WITH PRIORITIZATION           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\n⚙️  Configure thread pool:" << std::endl;
        std::cout << "Min threads (default 2): ";
        std::string input;
        std::getline(std::cin, input);
        int minThreads = input.empty() ? 2 : std::stoi(input);
        
        std::cout << "Max threads (default 8): ";
        std::getline(std::cin, input);
        int maxThreads = input.empty() ? 8 : std::stoi(input);
        
        pool = new ThreadPool(minThreads, maxThreads);
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n🔧 Priority (1-10): ";
                    int priority;
                    std::cin >> priority;
                    std::cin.ignore();
                    
                    std::cout << "Duration (ms): ";
                    int duration;
                    std::cin >> duration;
                    std::cin.ignore();
                    
                    pool->submitJob(priority, [duration]() {
                        cpuIntensiveTask(duration);
                    });
                    break;
                }
                
                case 2: {
                    std::cout << "\n🔧 Priority (1-10): ";
                    int priority;
                    std::cin >> priority;
                    std::cin.ignore();
                    
                    std::cout << "Duration (ms): ";
                    int duration;
                    std::cin >> duration;
                    std::cin.ignore();
                    
                    pool->submitJob(priority, [duration]() {
                        ioTask(duration);
                    });
                    break;
                }
                
                case 3: {
                    std::cout << "\n🔧 Number of jobs: ";
                    int count;
                    std::cin >> count;
                    std::cin.ignore();
                    
                    for (int i = 0; i < count; i++) {
                        int priority = (rand() % 10) + 1;
                        int duration = (rand() % 1000) + 100;
                        
                        pool->submitJob(priority, [duration, i]() {
                            std::cout << "Batch job " << i << " executing" << std::endl;
                            cpuIntensiveTask(duration);
                        });
                    }
                    break;
                }
                
                case 4:
                    pool->waitForCompletion();
                    break;
                
                case 5:
                    pool->printStats();
                    break;
                
                case 6:
                    runDemoScenario();
                    break;
                
                case 7:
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
    InteractiveThreadPool demo;
    demo.run();
    
    return 0;
}