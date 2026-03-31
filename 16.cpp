// ============================================
// CONCURRENT JOB SCHEDULER
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <chrono>
#include <atomic>
#include <iomanip>
#include <sstream>
#include <memory>
#include <map>
#include <algorithm>

// ============================================
// JOB STRUCTURE
// ============================================

enum class JobStatus {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

enum class JobPriority {
    LOW = 1,
    NORMAL = 2,
    HIGH = 3,
    CRITICAL = 4
};

struct Job {
    int id;
    std::string name;
    std::function<void()> task;
    JobPriority priority;
    JobStatus status;
    
    std::chrono::steady_clock::time_point submitTime;
    std::chrono::steady_clock::time_point startTime;
    std::chrono::steady_clock::time_point endTime;
    
    int workerId;
    std::string errorMessage;
    
    Job(int jobId, const std::string& jobName, std::function<void()> jobTask, 
        JobPriority jobPriority = JobPriority::NORMAL)
        : id(jobId), name(jobName), task(jobTask), priority(jobPriority),
          status(JobStatus::PENDING), workerId(-1) {
        submitTime = std::chrono::steady_clock::now();
    }
    
    double getWaitTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            startTime - submitTime);
        return duration.count() / 1000.0;
    }
    
    double getExecutionTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            endTime - startTime);
        return duration.count() / 1000.0;
    }
    
    double getTotalTime() const {
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            endTime - submitTime);
        return duration.count() / 1000.0;
    }
    
    bool operator<(const Job& other) const {
        // Higher priority first, then FIFO
        if (priority != other.priority) {
            return priority < other.priority;
        }
        return id > other.id;
    }
};

// ============================================
// THREAD-SAFE LOGGER
// ============================================

class Logger {
private:
    std::mutex mutex;
    bool enableColors;
    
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
    
    std::string colorize(const std::string& text, const std::string& color) {
        if (!enableColors) return text;
        
        static const std::map<std::string, std::string> colors = {
            {"reset", "\033[0m"},
            {"red", "\033[31m"},
            {"green", "\033[32m"},
            {"yellow", "\033[33m"},
            {"blue", "\033[34m"},
            {"magenta", "\033[35m"},
            {"cyan", "\033[36m"},
            {"white", "\033[37m"},
            {"bold", "\033[1m"}
        };
        
        auto it = colors.find(color);
        if (it != colors.end()) {
            return it->second + text + colors.at("reset");
        }
        return text;
    }
    
public:
    Logger(bool colors = true) : enableColors(colors) {}
    
    void log(const std::string& message, const std::string& color = "white") {
        std::lock_guard<std::mutex> lock(mutex);
        std::cout << "[" << getTimestamp() << "] " << colorize(message, color) << std::endl;
    }
    
    void logJobSubmit(const Job& job) {
        std::ostringstream oss;
        oss << "📥 Job #" << job.id << " '" << job.name << "' submitted "
            << "(Priority: " << static_cast<int>(job.priority) << ")";
        log(oss.str(), "cyan");
    }
    
    void logJobStart(const Job& job) {
        std::ostringstream oss;
        oss << "▶️  Job #" << job.id << " '" << job.name << "' started "
            << "on Worker-" << job.workerId;
        log(oss.str(), "blue");
    }
    
    void logJobComplete(const Job& job) {
        std::ostringstream oss;
        oss << "✅ Job #" << job.id << " '" << job.name << "' completed "
            << "(Exec: " << std::fixed << std::setprecision(2) << job.getExecutionTime() << "s, "
            << "Wait: " << job.getWaitTime() << "s)";
        log(oss.str(), "green");
    }
    
    void logJobFailed(const Job& job) {
        std::ostringstream oss;
        oss << "❌ Job #" << job.id << " '" << job.name << "' failed: " 
            << job.errorMessage;
        log(oss.str(), "red");
    }
    
    void logWorkerStart(int workerId) {
        log("🔧 Worker-" + std::to_string(workerId) + " started", "magenta");
    }
    
    void logWorkerStop(int workerId) {
        log("🛑 Worker-" + std::to_string(workerId) + " stopped", "magenta");
    }
};

// ============================================
// JOB SCHEDULER
// ============================================

class JobScheduler {
private:
    std::priority_queue<Job> jobQueue;
    std::vector<std::thread> workers;
    std::vector<std::shared_ptr<Job>> completedJobs;
    
    std::mutex queueMutex;
    std::condition_variable queueCV;
    
    std::mutex completedMutex;
    
    std::atomic<bool> running;
    std::atomic<int> activeJobs;
    std::atomic<int> nextJobId;
    
    int numWorkers;
    Logger logger;
    
    void workerThread(int workerId) {
        logger.logWorkerStart(workerId);
        
        while (running) {
            Job job(0, "", nullptr);
            
            {
                std::unique_lock<std::mutex> lock(queueMutex);
                
                queueCV.wait(lock, [this]() {
                    return !jobQueue.empty() || !running;
                });
                
                if (!running && jobQueue.empty()) {
                    break;
                }
                
                if (!jobQueue.empty()) {
                    job = jobQueue.top();
                    jobQueue.pop();
                } else {
                    continue;
                }
            }
            
            // Execute job
            executeJob(job, workerId);
        }
        
        logger.logWorkerStop(workerId);
    }
    
    void executeJob(Job& job, int workerId) {
        job.workerId = workerId;
        job.status = JobStatus::RUNNING;
        job.startTime = std::chrono::steady_clock::now();
        
        activeJobs++;
        logger.logJobStart(job);
        
        try {
            // Execute the task
            job.task();
            
            job.status = JobStatus::COMPLETED;
            job.endTime = std::chrono::steady_clock::now();
            
            logger.logJobComplete(job);
            
        } catch (const std::exception& e) {
            job.status = JobStatus::FAILED;
            job.errorMessage = e.what();
            job.endTime = std::chrono::steady_clock::now();
            
            logger.logJobFailed(job);
        }
        
        activeJobs--;
        
        // Store completed job
        {
            std::lock_guard<std::mutex> lock(completedMutex);
            completedJobs.push_back(std::make_shared<Job>(job));
        }
    }
    
public:
    JobScheduler(int workers = 4, bool enableColors = true) 
        : numWorkers(workers), running(false), activeJobs(0), nextJobId(1), logger(enableColors) {}
    
    ~JobScheduler() {
        stop();
    }
    
    void start() {
        if (running) return;
        
        running = true;
        
        for (int i = 0; i < numWorkers; i++) {
            workers.emplace_back(&JobScheduler::workerThread, this, i);
        }
        
        logger.log("🚀 Scheduler started with " + std::to_string(numWorkers) + " workers", "bold");
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        queueCV.notify_all();
        
        for (auto& worker : workers) {
            if (worker.joinable()) {
                worker.join();
            }
        }
        
        workers.clear();
        logger.log("🛑 Scheduler stopped", "bold");
    }
    
    int submitJob(const std::string& name, std::function<void()> task, 
                  JobPriority priority = JobPriority::NORMAL) {
        int jobId = nextJobId++;
        Job job(jobId, name, task, priority);
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            jobQueue.push(job);
        }
        
        logger.logJobSubmit(job);
        queueCV.notify_one();
        
        return jobId;
    }
    
    void waitForCompletion() {
        while (true) {
            {
                std::lock_guard<std::mutex> lock(queueMutex);
                if (jobQueue.empty() && activeJobs == 0) {
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
    }
    
    void printStatistics() {
        std::lock_guard<std::mutex> lock(completedMutex);
        
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    JOB EXECUTION REPORT                        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << std::left << std::setw(6) << "ID"
                  << std::setw(25) << "Job Name"
                  << std::setw(10) << "Status"
                  << std::setw(10) << "Worker"
                  << std::setw(12) << "Wait (s)"
                  << std::setw(12) << "Exec (s)"
                  << "Total (s)" << std::endl;
        
        std::cout << std::string(85, '-') << std::endl;
        
        double totalWait = 0, totalExec = 0, totalTime = 0;
        int completed = 0, failed = 0;
        
        for (const auto& jobPtr : completedJobs) {
            const Job& job = *jobPtr;
            
            std::string statusStr;
            switch (job.status) {
                case JobStatus::COMPLETED: statusStr = "✅ Done"; completed++; break;
                case JobStatus::FAILED: statusStr = "❌ Failed"; failed++; break;
                default: statusStr = "Unknown";
            }
            
            std::cout << std::left << std::setw(6) << job.id
                      << std::setw(25) << job.name
                      << std::setw(10) << statusStr
                      << std::setw(10) << ("W-" + std::to_string(job.workerId))
                      << std::setw(12) << std::fixed << std::setprecision(3) << job.getWaitTime()
                      << std::setw(12) << job.getExecutionTime()
                      << job.getTotalTime() << std::endl;
            
            if (job.status == JobStatus::COMPLETED) {
                totalWait += job.getWaitTime();
                totalExec += job.getExecutionTime();
                totalTime += job.getTotalTime();
            }
        }
        
        std::cout << std::string(85, '-') << std::endl;
        
        std::cout << "\n📊 Summary Statistics:" << std::endl;
        std::cout << "  Total Jobs: " << completedJobs.size() << std::endl;
        std::cout << "  Completed: " << completed << std::endl;
        std::cout << "  Failed: " << failed << std::endl;
        
        if (completed > 0) {
            std::cout << "\n⏱️  Average Times:" << std::endl;
            std::cout << "  Wait Time: " << std::fixed << std::setprecision(3) 
                      << (totalWait / completed) << " seconds" << std::endl;
            std::cout << "  Execution Time: " << (totalExec / completed) << " seconds" << std::endl;
            std::cout << "  Total Time: " << (totalTime / completed) << " seconds" << std::endl;
        }
        
        std::cout << "\n";
    }
    
    int getPendingJobCount() {
        std::lock_guard<std::mutex> lock(queueMutex);
        return jobQueue.size();
    }
    
    int getActiveJobCount() {
        return activeJobs;
    }
};

// ============================================
// SAMPLE TASKS
// ============================================

void cpuIntensiveTask(int duration) {
    auto start = std::chrono::steady_clock::now();
    auto end = start + std::chrono::milliseconds(duration);
    
    // Simulate CPU work
    volatile long long sum = 0;
    while (std::chrono::steady_clock::now() < end) {
        for (int i = 0; i < 10000; i++) {
            sum += i;
        }
    }
}

void ioTask(int duration) {
    // Simulate I/O operation
    std::this_thread::sleep_for(std::chrono::milliseconds(duration));
}

void dataProcessingTask(const std::string& data) {
    // Simulate data processing
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    
    // Do some work
    size_t hash = 0;
    for (char c : data) {
        hash = hash * 31 + c;
    }
}

void databaseQueryTask(int queryId) {
    // Simulate database query
    std::this_thread::sleep_for(std::chrono::milliseconds(300 + (queryId % 500)));
}

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicScheduling() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Job Scheduling                 ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    JobScheduler scheduler(3);  // 3 worker threads
    scheduler.start();
    
    // Submit various jobs
    scheduler.submitJob("Data Processing", []() {
        dataProcessingTask("Sample data for processing");
    });
    
    scheduler.submitJob("Database Query", []() {
        databaseQueryTask(1);
    });
    
    scheduler.submitJob("CPU Task", []() {
        cpuIntensiveTask(800);
    });
    
    scheduler.submitJob("I/O Task", []() {
        ioTask(600);
    });
    
    scheduler.submitJob("Quick Task", []() {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    });
    
    scheduler.waitForCompletion();
    scheduler.stop();
    scheduler.printStatistics();
}

void demo2_priorityScheduling() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Priority-Based Scheduling            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    JobScheduler scheduler(2);
    scheduler.start();
    
    // Submit jobs with different priorities
    scheduler.submitJob("Low Priority Task", []() {
        ioTask(500);
    }, JobPriority::LOW);
    
    scheduler.submitJob("Normal Task 1", []() {
        ioTask(400);
    }, JobPriority::NORMAL);
    
    scheduler.submitJob("High Priority Task", []() {
        ioTask(300);
    }, JobPriority::HIGH);
    
    scheduler.submitJob("Critical Task", []() {
        ioTask(200);
    }, JobPriority::CRITICAL);
    
    scheduler.submitJob("Normal Task 2", []() {
        ioTask(400);
    }, JobPriority::NORMAL);
    
    scheduler.submitJob("Another High Priority", []() {
        ioTask(350);
    }, JobPriority::HIGH);
    
    scheduler.waitForCompletion();
    scheduler.stop();
    scheduler.printStatistics();
}

void demo3_batchProcessing() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Batch Processing (20 Jobs)           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    JobScheduler scheduler(4);
    scheduler.start();
    
    // Submit batch of jobs
    for (int i = 1; i <= 20; i++) {
        std::string jobName = "Batch Job #" + std::to_string(i);
        
        scheduler.submitJob(jobName, [i]() {
            int duration = 200 + (i * 50) % 600;
            ioTask(duration);
        });
    }
    
    scheduler.waitForCompletion();
    scheduler.stop();
    scheduler.printStatistics();
}

void demo4_errorHandling() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Error Handling                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    JobScheduler scheduler(2);
    scheduler.start();
    
    scheduler.submitJob("Success Task 1", []() {
        ioTask(300);
    });
    
    scheduler.submitJob("Failing Task", []() {
        ioTask(200);
        throw std::runtime_error("Simulated error in task");
    });
    
    scheduler.submitJob("Success Task 2", []() {
        ioTask(400);
    });
    
    scheduler.submitJob("Another Failing Task", []() {
        throw std::runtime_error("Another simulated error");
    });
    
    scheduler.submitJob("Success Task 3", []() {
        ioTask(250);
    });
    
    scheduler.waitForCompletion();
    scheduler.stop();
    scheduler.printStatistics();
}

void demo5_realWorldSimulation() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: Real-World Simulation                ║" << std::endl;
    std::cout << "║   (Image Processing Pipeline)                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    JobScheduler scheduler(4);
    scheduler.start();
    
    // Simulate image processing pipeline
    std::vector<std::string> images = {
        "photo1.jpg", "photo2.jpg", "photo3.jpg", "photo4.jpg", "photo5.jpg"
    };
    
    for (const auto& image : images) {
        // Load image
        scheduler.submitJob("Load: " + image, [image]() {
            ioTask(200);
        }, JobPriority::HIGH);
        
        // Resize
        scheduler.submitJob("Resize: " + image, [image]() {
            cpuIntensiveTask(400);
        }, JobPriority::NORMAL);
        
        // Apply filter
        scheduler.submitJob("Filter: " + image, [image]() {
            cpuIntensiveTask(600);
        }, JobPriority::NORMAL);
        
        // Save
        scheduler.submitJob("Save: " + image, [image]() {
            ioTask(300);
        }, JobPriority::LOW);
    }
    
    scheduler.waitForCompletion();
    scheduler.stop();
    scheduler.printStatistics();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      CONCURRENT JOB SCHEDULER DEMOS            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicScheduling();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo2_priorityScheduling();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo3_batchProcessing();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo4_errorHandling();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo5_realWorldSimulation();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}