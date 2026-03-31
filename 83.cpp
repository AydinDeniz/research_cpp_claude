#include <iostream>
#include <string>
#include <vector>
#include <queue>
#include <map>
#include <functional>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <atomic>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <ctime>

using namespace std::chrono;

// Task types
enum class TaskType {
    ONE_TIME,
    RECURRING,
    CRON_LIKE
};

// Task status
enum class TaskStatus {
    PENDING,
    RUNNING,
    COMPLETED,
    FAILED,
    CANCELLED
};

// Task structure
struct Task {
    std::string id;
    std::string name;
    std::function<void()> function;
    TaskType type;
    TaskStatus status;
    
    system_clock::time_point scheduledTime;
    milliseconds interval;
    
    int executionCount;
    int maxExecutions;
    
    std::string lastError;
    system_clock::time_point lastExecutionTime;
    system_clock::time_point createdTime;
    
    Task(const std::string& taskId, const std::string& taskName,
         std::function<void()> func, TaskType t = TaskType::ONE_TIME)
        : id(taskId), name(taskName), function(func), type(t),
          status(TaskStatus::PENDING), interval(0),
          executionCount(0), maxExecutions(-1) {
        createdTime = system_clock::now();
        scheduledTime = system_clock::now();
    }
    
    bool operator>(const Task& other) const {
        return scheduledTime > other.scheduledTime;
    }
};

// Task Scheduler
class TaskScheduler {
private:
    std::priority_queue<Task, std::vector<Task>, std::greater<Task>> taskQueue;
    std::map<std::string, Task> tasks;
    
    std::mutex queueMutex;
    std::condition_variable cv;
    
    std::atomic<bool> running;
    std::atomic<int> taskIdCounter;
    
    std::thread schedulerThread;
    std::vector<std::thread> workerThreads;
    
    std::atomic<int> completedTasks;
    std::atomic<int> failedTasks;
    
    // Statistics
    struct Statistics {
        int totalScheduled = 0;
        int totalExecuted = 0;
        int totalFailed = 0;
        int totalCancelled = 0;
        milliseconds totalExecutionTime{0};
    } stats;
    
    std::mutex statsMutex;
    
    std::string generateTaskId() {
        return "TASK-" + std::to_string(++taskIdCounter);
    }
    
    std::string getCurrentTime() const {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        auto ms = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        oss << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
    void schedulerLoop() {
        while (running) {
            std::unique_lock<std::mutex> lock(queueMutex);
            
            if (taskQueue.empty()) {
                cv.wait_for(lock, seconds(1));
                continue;
            }
            
            Task task = taskQueue.top();
            auto now = system_clock::now();
            
            if (task.scheduledTime <= now) {
                taskQueue.pop();
                lock.unlock();
                
                // Execute task in worker thread
                workerThreads.emplace_back(&TaskScheduler::executeTask, this, task);
                
                // Clean up finished threads
                workerThreads.erase(
                    std::remove_if(workerThreads.begin(), workerThreads.end(),
                        [](std::thread& t) {
                            if (t.joinable()) {
                                t.join();
                                return true;
                            }
                            return false;
                        }),
                    workerThreads.end()
                );
            } else {
                auto waitTime = task.scheduledTime - now;
                cv.wait_for(lock, waitTime);
            }
        }
    }
    
    void executeTask(Task task) {
        auto startTime = system_clock::now();
        
        std::cout << "[" << getCurrentTime() << "] Executing task: " 
                 << task.name << " (ID: " << task.id << ")" << std::endl;
        
        task.status = TaskStatus::RUNNING;
        updateTaskStatus(task.id, task.status);
        
        try {
            task.function();
            
            task.status = TaskStatus::COMPLETED;
            task.executionCount++;
            task.lastExecutionTime = system_clock::now();
            
            completedTasks++;
            
            auto endTime = system_clock::now();
            auto duration = duration_cast<milliseconds>(endTime - startTime);
            
            {
                std::lock_guard<std::mutex> lock(statsMutex);
                stats.totalExecuted++;
                stats.totalExecutionTime += duration;
            }
            
            std::cout << "[" << getCurrentTime() << "] Task completed: " 
                     << task.name << " (Duration: " << duration.count() << "ms)" 
                     << std::endl;
            
            // Reschedule if recurring
            if (task.type == TaskType::RECURRING) {
                if (task.maxExecutions < 0 || task.executionCount < task.maxExecutions) {
                    task.scheduledTime = system_clock::now() + task.interval;
                    task.status = TaskStatus::PENDING;
                    
                    std::lock_guard<std::mutex> lock(queueMutex);
                    taskQueue.push(task);
                    tasks[task.id] = task;
                    cv.notify_one();
                    
                    std::cout << "[" << getCurrentTime() << "] Task rescheduled: " 
                             << task.name << " at " 
                             << formatTime(task.scheduledTime) << std::endl;
                }
            }
            
        } catch (const std::exception& e) {
            task.status = TaskStatus::FAILED;
            task.lastError = e.what();
            
            failedTasks++;
            
            {
                std::lock_guard<std::mutex> lock(statsMutex);
                stats.totalFailed++;
            }
            
            std::cerr << "[" << getCurrentTime() << "] Task failed: " 
                     << task.name << " - " << e.what() << std::endl;
        }
        
        updateTaskStatus(task.id, task.status);
    }
    
    void updateTaskStatus(const std::string& taskId, TaskStatus status) {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (tasks.find(taskId) != tasks.end()) {
            tasks[taskId].status = status;
        }
    }
    
    std::string formatTime(const system_clock::time_point& tp) const {
        auto time = system_clock::to_time_t(tp);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
    
public:
    TaskScheduler() : running(false), taskIdCounter(0), 
                      completedTasks(0), failedTasks(0) {}
    
    ~TaskScheduler() {
        stop();
    }
    
    void start() {
        if (running) return;
        
        running = true;
        schedulerThread = std::thread(&TaskScheduler::schedulerLoop, this);
        
        std::cout << "[" << getCurrentTime() << "] Task Scheduler started" 
                 << std::endl;
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        cv.notify_all();
        
        if (schedulerThread.joinable()) {
            schedulerThread.join();
        }
        
        for (auto& thread : workerThreads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        workerThreads.clear();
        
        std::cout << "[" << getCurrentTime() << "] Task Scheduler stopped" 
                 << std::endl;
    }
    
    // Schedule task at specific time
    std::string scheduleAt(const std::string& name, 
                          std::function<void()> func,
                          const system_clock::time_point& time) {
        std::string taskId = generateTaskId();
        
        Task task(taskId, name, func, TaskType::ONE_TIME);
        task.scheduledTime = time;
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            taskQueue.push(task);
            tasks[taskId] = task;
            
            std::lock_guard<std::mutex> statsLock(statsMutex);
            stats.totalScheduled++;
        }
        
        cv.notify_one();
        
        std::cout << "[" << getCurrentTime() << "] Scheduled task: " 
                 << name << " (ID: " << taskId << ") at " 
                 << formatTime(time) << std::endl;
        
        return taskId;
    }
    
    // Schedule task after delay
    std::string scheduleAfter(const std::string& name,
                             std::function<void()> func,
                             milliseconds delay) {
        auto scheduledTime = system_clock::now() + delay;
        return scheduleAt(name, func, scheduledTime);
    }
    
    // Schedule recurring task
    std::string scheduleRecurring(const std::string& name,
                                 std::function<void()> func,
                                 milliseconds interval,
                                 int maxExecutions = -1) {
        std::string taskId = generateTaskId();
        
        Task task(taskId, name, func, TaskType::RECURRING);
        task.scheduledTime = system_clock::now() + interval;
        task.interval = interval;
        task.maxExecutions = maxExecutions;
        
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            taskQueue.push(task);
            tasks[taskId] = task;
            
            std::lock_guard<std::mutex> statsLock(statsMutex);
            stats.totalScheduled++;
        }
        
        cv.notify_one();
        
        std::cout << "[" << getCurrentTime() << "] Scheduled recurring task: " 
                 << name << " (ID: " << taskId << ") every " 
                 << interval.count() << "ms";
        if (maxExecutions > 0) {
            std::cout << " (max " << maxExecutions << " times)";
        }
        std::cout << std::endl;
        
        return taskId;
    }
    
    // Schedule daily task
    std::string scheduleDaily(const std::string& name,
                             std::function<void()> func,
                             int hour, int minute) {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        auto tm = *std::localtime(&time);
        
        tm.tm_hour = hour;
        tm.tm_min = minute;
        tm.tm_sec = 0;
        
        auto scheduledTime = system_clock::from_time_t(std::mktime(&tm));
        
        // If time has passed today, schedule for tomorrow
        if (scheduledTime <= now) {
            scheduledTime += hours(24);
        }
        
        return scheduleRecurring(name, func, hours(24));
    }
    
    // Cancel task
    bool cancelTask(const std::string& taskId) {
        std::lock_guard<std::mutex> lock(queueMutex);
        
        if (tasks.find(taskId) != tasks.end()) {
            tasks[taskId].status = TaskStatus::CANCELLED;
            
            std::lock_guard<std::mutex> statsLock(statsMutex);
            stats.totalCancelled++;
            
            std::cout << "[" << getCurrentTime() << "] Cancelled task: " 
                     << taskId << std::endl;
            return true;
        }
        
        return false;
    }
    
    // Get task info
    bool getTaskInfo(const std::string& taskId, Task& task) {
        std::lock_guard<std::mutex> lock(queueMutex);
        
        if (tasks.find(taskId) != tasks.end()) {
            task = tasks[taskId];
            return true;
        }
        
        return false;
    }
    
    // List all tasks
    std::vector<Task> listTasks() {
        std::lock_guard<std::mutex> lock(queueMutex);
        
        std::vector<Task> taskList;
        for (const auto& pair : tasks) {
            taskList.push_back(pair.second);
        }
        
        return taskList;
    }
    
    // Print statistics
    void printStatistics() {
        std::lock_guard<std::mutex> lock(statsMutex);
        
        std::cout << "\n=== Task Scheduler Statistics ===" << std::endl;
        std::cout << "Total Scheduled: " << stats.totalScheduled << std::endl;
        std::cout << "Total Executed: " << stats.totalExecuted << std::endl;
        std::cout << "Total Failed: " << stats.totalFailed << std::endl;
        std::cout << "Total Cancelled: " << stats.totalCancelled << std::endl;
        std::cout << "Pending Tasks: " << taskQueue.size() << std::endl;
        
        if (stats.totalExecuted > 0) {
            auto avgTime = stats.totalExecutionTime.count() / stats.totalExecuted;
            std::cout << "Average Execution Time: " << avgTime << "ms" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    // Print task list
    void printTasks() {
        auto taskList = listTasks();
        
        std::cout << "\n=== Scheduled Tasks ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        std::cout << std::left << std::setw(15) << "ID"
                 << std::setw(20) << "Name"
                 << std::setw(12) << "Status"
                 << std::setw(10) << "Type"
                 << std::setw(8) << "Exec"
                 << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        for (const auto& task : taskList) {
            std::string statusStr;
            switch (task.status) {
                case TaskStatus::PENDING: statusStr = "PENDING"; break;
                case TaskStatus::RUNNING: statusStr = "RUNNING"; break;
                case TaskStatus::COMPLETED: statusStr = "COMPLETED"; break;
                case TaskStatus::FAILED: statusStr = "FAILED"; break;
                case TaskStatus::CANCELLED: statusStr = "CANCELLED"; break;
            }
            
            std::string typeStr;
            switch (task.type) {
                case TaskType::ONE_TIME: typeStr = "ONE-TIME"; break;
                case TaskType::RECURRING: typeStr = "RECURRING"; break;
                case TaskType::CRON_LIKE: typeStr = "CRON"; break;
            }
            
            std::cout << std::left << std::setw(15) << task.id
                     << std::setw(20) << task.name
                     << std::setw(12) << statusStr
                     << std::setw(10) << typeStr
                     << std::setw(8) << task.executionCount
                     << std::endl;
        }
        
        std::cout << std::string(80, '-') << std::endl;
        std::cout << std::endl;
    }
};

// Demo functions
void demonstrateOneTimeTasks() {
    std::cout << "=== One-Time Task Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    TaskScheduler scheduler;
    scheduler.start();
    
    // Schedule tasks at different delays
    scheduler.scheduleAfter("Quick Task", []() {
        std::cout << "  -> Quick task executed!" << std::endl;
    }, seconds(1));
    
    scheduler.scheduleAfter("Medium Task", []() {
        std::cout << "  -> Medium task executed!" << std::endl;
    }, seconds(2));
    
    scheduler.scheduleAfter("Slow Task", []() {
        std::cout << "  -> Slow task executed!" << std::endl;
        std::this_thread::sleep_for(milliseconds(500));
    }, seconds(3));
    
    std::this_thread::sleep_for(seconds(5));
    
    scheduler.printStatistics();
    scheduler.stop();
}

void demonstrateRecurringTasks() {
    std::cout << "\n=== Recurring Task Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    TaskScheduler scheduler;
    scheduler.start();
    
    int counter = 0;
    
    // Schedule recurring task
    scheduler.scheduleRecurring("Counter Task", [&counter]() {
        counter++;
        std::cout << "  -> Counter: " << counter << std::endl;
    }, seconds(1), 5);
    
    scheduler.scheduleRecurring("Heartbeat", []() {
        std::cout << "  -> Heartbeat..." << std::endl;
    }, milliseconds(1500), 3);
    
    std::this_thread::sleep_for(seconds(8));
    
    scheduler.printStatistics();
    scheduler.stop();
}

void demonstrateTaskCancellation() {
    std::cout << "\n=== Task Cancellation Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    TaskScheduler scheduler;
    scheduler.start();
    
    auto taskId = scheduler.scheduleAfter("Cancellable Task", []() {
        std::cout << "  -> This should not execute!" << std::endl;
    }, seconds(5));
    
    std::this_thread::sleep_for(seconds(2));
    
    std::cout << "Cancelling task..." << std::endl;
    scheduler.cancelTask(taskId);
    
    std::this_thread::sleep_for(seconds(4));
    
    scheduler.printStatistics();
    scheduler.stop();
}

void demonstrateComplexScheduling() {
    std::cout << "\n=== Complex Scheduling Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    TaskScheduler scheduler;
    scheduler.start();
    
    // Data processing pipeline
    scheduler.scheduleAfter("Load Data", []() {
        std::cout << "  -> Loading data..." << std::endl;
        std::this_thread::sleep_for(milliseconds(300));
    }, seconds(1));
    
    scheduler.scheduleAfter("Process Data", []() {
        std::cout << "  -> Processing data..." << std::endl;
        std::this_thread::sleep_for(milliseconds(500));
    }, seconds(2));
    
    scheduler.scheduleAfter("Save Results", []() {
        std::cout << "  -> Saving results..." << std::endl;
        std::this_thread::sleep_for(milliseconds(200));
    }, seconds(3));
    
    // Monitoring task
    scheduler.scheduleRecurring("Monitor", []() {
        std::cout << "  -> System check..." << std::endl;
    }, milliseconds(1500), 3);
    
    std::this_thread::sleep_for(seconds(6));
    
    scheduler.printTasks();
    scheduler.printStatistics();
    scheduler.stop();
}

void interactiveMode() {
    std::cout << "\n=== Interactive Task Scheduler ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    TaskScheduler scheduler;
    scheduler.start();
    
    while (true) {
        std::cout << "\n1. Schedule one-time task" << std::endl;
        std::cout << "2. Schedule recurring task" << std::endl;
        std::cout << "3. List tasks" << std::endl;
        std::cout << "4. Cancel task" << std::endl;
        std::cout << "5. Show statistics" << std::endl;
        std::cout << "6. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 6) break;
        
        switch (choice) {
            case 1: {
                std::cout << "Task name: ";
                std::string name;
                std::getline(std::cin, name);
                
                std::cout << "Delay (seconds): ";
                int delay;
                std::cin >> delay;
                std::cin.ignore();
                
                scheduler.scheduleAfter(name, [name]() {
                    std::cout << "  -> Executing: " << name << std::endl;
                }, seconds(delay));
                
                break;
            }
            
            case 2: {
                std::cout << "Task name: ";
                std::string name;
                std::getline(std::cin, name);
                
                std::cout << "Interval (seconds): ";
                int interval;
                std::cin >> interval;
                
                std::cout << "Max executions (-1 for infinite): ";
                int maxExec;
                std::cin >> maxExec;
                std::cin.ignore();
                
                scheduler.scheduleRecurring(name, [name]() {
                    std::cout << "  -> Executing: " << name << std::endl;
                }, seconds(interval), maxExec);
                
                break;
            }
            
            case 3:
                scheduler.printTasks();
                break;
                
            case 4: {
                std::cout << "Task ID to cancel: ";
                std::string taskId;
                std::getline(std::cin, taskId);
                
                if (scheduler.cancelTask(taskId)) {
                    std::cout << "Task cancelled successfully" << std::endl;
                } else {
                    std::cout << "Task not found" << std::endl;
                }
                break;
            }
            
            case 5:
                scheduler.printStatistics();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    scheduler.stop();
}

int main() {
    std::cout << "=== Task Scheduler System ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    demonstrateOneTimeTasks();
    demonstrateRecurringTasks();
    demonstrateTaskCancellation();
    demonstrateComplexScheduling();
    
    std::cout << "\nWould you like to try interactive mode? (y/n): ";
    char choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 'y' || choice == 'Y') {
        interactiveMode();
    }
    
    std::cout << "\n=== All demonstrations completed! ===" << std::endl;
    
    return 0;
}