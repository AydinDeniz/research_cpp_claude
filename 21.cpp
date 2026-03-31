// ============================================
// MULTI-PROCESS COORDINATION WITH PIPES
// ============================================

#ifndef _WIN32

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/types.h>
#include <signal.h>
#include <chrono>
#include <sstream>
#include <iomanip>

// ============================================
// MESSAGE STRUCTURE
// ============================================

struct Message {
    int senderId;
    int receiverId;
    char type[20];
    char data[256];
    long timestamp;
    
    Message() : senderId(0), receiverId(0), timestamp(0) {
        memset(type, 0, sizeof(type));
        memset(data, 0, sizeof(data));
    }
};

// ============================================
// PIPE WRAPPER CLASS
// ============================================

class Pipe {
private:
    int pipefd[2];
    
public:
    Pipe() {
        if (pipe(pipefd) == -1) {
            perror("pipe");
            exit(1);
        }
    }
    
    ~Pipe() {
        closeRead();
        closeWrite();
    }
    
    int getReadFd() const { return pipefd[0]; }
    int getWriteFd() const { return pipefd[1]; }
    
    void closeRead() {
        if (pipefd[0] != -1) {
            close(pipefd[0]);
            pipefd[0] = -1;
        }
    }
    
    void closeWrite() {
        if (pipefd[1] != -1) {
            close(pipefd[1]);
            pipefd[1] = -1;
        }
    }
    
    bool write(const void* data, size_t size) {
        ssize_t written = ::write(pipefd[1], data, size);
        return written == (ssize_t)size;
    }
    
    bool read(void* data, size_t size) {
        ssize_t bytesRead = ::read(pipefd[0], data, size);
        return bytesRead == (ssize_t)size;
    }
    
    bool writeMessage(const Message& msg) {
        return write(&msg, sizeof(Message));
    }
    
    bool readMessage(Message& msg) {
        return read(&msg, sizeof(Message));
    }
};

// ============================================
// WORKER PROCESS
// ============================================

class WorkerProcess {
private:
    int workerId;
    Pipe* parentToChild;
    Pipe* childToParent;
    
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
    
    void log(const std::string& message) {
        std::cout << "[" << getTimestamp() << "] Worker-" << workerId 
                  << " (PID:" << getpid() << "): " << message << std::endl;
    }
    
    void processTask(const std::string& task) {
        log("Processing task: " + task);
        
        // Simulate work
        sleep(2);
        
        // Send result back
        Message response;
        response.senderId = workerId;
        response.receiverId = 0;  // Parent
        strcpy(response.type, "RESULT");
        snprintf(response.data, sizeof(response.data), 
                "Task '%s' completed successfully", task.c_str());
        
        childToParent->writeMessage(response);
        log("Task completed and result sent");
    }
    
public:
    WorkerProcess(int id, Pipe* p2c, Pipe* c2p) 
        : workerId(id), parentToChild(p2c), childToParent(c2p) {}
    
    void run() {
        log("Started");
        
        // Send ready message
        Message ready;
        ready.senderId = workerId;
        ready.receiverId = 0;
        strcpy(ready.type, "READY");
        strcpy(ready.data, "Worker ready for tasks");
        childToParent->writeMessage(ready);
        
        // Main loop
        while (true) {
            Message msg;
            
            if (!parentToChild->readMessage(msg)) {
                log("Pipe closed, exiting");
                break;
            }
            
            if (strcmp(msg.type, "TASK") == 0) {
                processTask(msg.data);
            } else if (strcmp(msg.type, "SHUTDOWN") == 0) {
                log("Received shutdown signal");
                break;
            } else if (strcmp(msg.type, "PING") == 0) {
                Message pong;
                pong.senderId = workerId;
                pong.receiverId = 0;
                strcpy(pong.type, "PONG");
                strcpy(pong.data, "Still alive");
                childToParent->writeMessage(pong);
            }
        }
        
        log("Shutting down");
        exit(0);
    }
};

// ============================================
// COORDINATOR PROCESS
// ============================================

class CoordinatorProcess {
private:
    int numWorkers;
    std::vector<pid_t> workerPids;
    std::vector<Pipe*> parentToChild;
    std::vector<Pipe*> childToParent;
    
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
    
    void log(const std::string& message) {
        std::cout << "[" << getTimestamp() << "] Coordinator (PID:" 
                  << getpid() << "): " << message << std::endl;
    }
    
    void createWorker(int workerId) {
        Pipe* p2c = new Pipe();
        Pipe* c2p = new Pipe();
        
        pid_t pid = fork();
        
        if (pid == -1) {
            perror("fork");
            exit(1);
        } else if (pid == 0) {
            // Child process
            p2c->closeWrite();
            c2p->closeRead();
            
            WorkerProcess worker(workerId, p2c, c2p);
            worker.run();
            
            exit(0);
        } else {
            // Parent process
            p2c->closeRead();
            c2p->closeWrite();
            
            workerPids.push_back(pid);
            parentToChild.push_back(p2c);
            childToParent.push_back(c2p);
            
            log("Created Worker-" + std::to_string(workerId) + 
                " with PID " + std::to_string(pid));
        }
    }
    
    void sendTask(int workerId, const std::string& task) {
        Message msg;
        msg.senderId = 0;  // Coordinator
        msg.receiverId = workerId;
        strcpy(msg.type, "TASK");
        strncpy(msg.data, task.c_str(), sizeof(msg.data) - 1);
        
        parentToChild[workerId - 1]->writeMessage(msg);
        log("Sent task to Worker-" + std::to_string(workerId) + ": " + task);
    }
    
    void readMessages() {
        fd_set readfds;
        struct timeval tv;
        
        FD_ZERO(&readfds);
        int maxfd = 0;
        
        for (auto pipe : childToParent) {
            int fd = pipe->getReadFd();
            FD_SET(fd, &readfds);
            if (fd > maxfd) maxfd = fd;
        }
        
        tv.tv_sec = 1;
        tv.tv_usec = 0;
        
        int ret = select(maxfd + 1, &readfds, NULL, NULL, &tv);
        
        if (ret > 0) {
            for (size_t i = 0; i < childToParent.size(); i++) {
                int fd = childToParent[i]->getReadFd();
                if (FD_ISSET(fd, &readfds)) {
                    Message msg;
                    if (childToParent[i]->readMessage(msg)) {
                        log("Received from Worker-" + std::to_string(msg.senderId) + 
                            " [" + std::string(msg.type) + "]: " + std::string(msg.data));
                    }
                }
            }
        }
    }
    
    void shutdownWorkers() {
        log("Shutting down all workers...");
        
        for (size_t i = 0; i < numWorkers; i++) {
            Message msg;
            msg.senderId = 0;
            msg.receiverId = i + 1;
            strcpy(msg.type, "SHUTDOWN");
            strcpy(msg.data, "Time to shutdown");
            
            parentToChild[i]->writeMessage(msg);
        }
        
        // Wait for all workers to finish
        for (auto pid : workerPids) {
            int status;
            waitpid(pid, &status, 0);
            log("Worker with PID " + std::to_string(pid) + " terminated");
        }
    }
    
public:
    CoordinatorProcess(int workers) : numWorkers(workers) {}
    
    ~CoordinatorProcess() {
        for (auto pipe : parentToChild) delete pipe;
        for (auto pipe : childToParent) delete pipe;
    }
    
    void run() {
        log("Starting coordinator with " + std::to_string(numWorkers) + " workers");
        
        // Create worker processes
        for (int i = 1; i <= numWorkers; i++) {
            createWorker(i);
        }
        
        sleep(1);  // Give workers time to start
        
        // Wait for READY messages
        log("Waiting for workers to be ready...");
        for (int i = 0; i < numWorkers; i++) {
            readMessages();
        }
        
        // Send tasks to workers
        std::vector<std::string> tasks = {
            "Process data batch 1",
            "Analyze logs",
            "Generate report",
            "Backup database",
            "Clean temporary files"
        };
        
        log("\n--- Distributing tasks ---");
        for (size_t i = 0; i < tasks.size(); i++) {
            int workerId = (i % numWorkers) + 1;
            sendTask(workerId, tasks[i]);
        }
        
        // Collect results
        log("\n--- Collecting results ---");
        for (size_t i = 0; i < tasks.size(); i++) {
            readMessages();
            sleep(1);
        }
        
        sleep(2);
        
        // Shutdown
        shutdownWorkers();
        
        log("Coordinator finished");
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicPipeCommunication() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Pipe Communication             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    Pipe pipe;
    
    pid_t pid = fork();
    
    if (pid == 0) {
        // Child process
        pipe.closeWrite();
        
        Message msg;
        pipe.readMessage(msg);
        
        std::cout << "Child received: " << msg.data << std::endl;
        
        exit(0);
    } else {
        // Parent process
        pipe.closeRead();
        
        Message msg;
        msg.senderId = 0;
        strcpy(msg.type, "GREETING");
        strcpy(msg.data, "Hello from parent!");
        
        pipe.writeMessage(msg);
        
        wait(NULL);
        std::cout << "Parent: Communication complete" << std::endl;
    }
}

void demo2_multipleWorkers() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Multiple Workers with Coordinator    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    CoordinatorProcess coordinator(3);
    coordinator.run();
}

void demo3_pipelineProcessing() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Pipeline Processing                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    Pipe pipe1, pipe2;
    
    pid_t pid1 = fork();
    
    if (pid1 == 0) {
        // First child - Stage 1
        pipe1.closeRead();
        pipe2.closeRead();
        pipe2.closeWrite();
        
        int data = 10;
        std::cout << "Stage 1: Processing " << data << " -> " << (data * 2) << std::endl;
        data *= 2;
        
        pipe1.write(&data, sizeof(data));
        exit(0);
    }
    
    pid_t pid2 = fork();
    
    if (pid2 == 0) {
        // Second child - Stage 2
        pipe1.closeWrite();
        pipe2.closeRead();
        
        int data;
        pipe1.read(&data, sizeof(data));
        
        std::cout << "Stage 2: Processing " << data << " -> " << (data + 5) << std::endl;
        data += 5;
        
        pipe2.write(&data, sizeof(data));
        exit(0);
    }
    
    // Parent - Final stage
    pipe1.closeRead();
    pipe1.closeWrite();
    pipe2.closeWrite();
    
    int result;
    pipe2.read(&result, sizeof(result));
    
    std::cout << "Final result: " << result << std::endl;
    
    wait(NULL);
    wait(NULL);
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   MULTI-PROCESS COORDINATION WITH PIPES        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicPipeCommunication();
    sleep(2);
    
    demo2_multipleWorkers();
    sleep(2);
    
    demo3_pipelineProcessing();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}

#else

// Windows version - simplified
int main() {
    std::cout << "This program requires Unix/Linux for fork() and pipe() support." << std::endl;
    std::cout << "Please compile and run on a Unix-based system." << std::endl;
    return 1;
}

#endif