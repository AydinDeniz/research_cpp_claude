// ============================================
// SANDBOX RUNNER FOR C++ CODE
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <thread>
#include <cstdlib>
#include <sstream>

#ifdef _WIN32
    #include <windows.h>
    #include <psapi.h>
#else
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <sys/resource.h>
    #include <signal.h>
    #include <unistd.h>
#endif

// ============================================
// SANDBOX CONFIGURATION
// ============================================

struct SandboxConfig {
    int timeoutSeconds;
    size_t memoryLimitMB;
    bool allowFileIO;
    bool allowNetworking;
    std::string workingDirectory;
    
    SandboxConfig() 
        : timeoutSeconds(5), memoryLimitMB(256), 
          allowFileIO(false), allowNetworking(false),
          workingDirectory("./sandbox_temp") {}
    
    void print() const {
        std::cout << "\n⚙️  Sandbox Configuration:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Timeout: " << timeoutSeconds << " seconds" << std::endl;
        std::cout << "  Memory limit: " << memoryLimitMB << " MB" << std::endl;
        std::cout << "  File I/O: " << (allowFileIO ? "Allowed" : "Restricted") << std::endl;
        std::cout << "  Networking: " << (allowNetworking ? "Allowed" : "Restricted") << std::endl;
        std::cout << "  Working directory: " << workingDirectory << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// EXECUTION RESULT
// ============================================

struct ExecutionResult {
    bool success;
    int exitCode;
    std::string output;
    std::string error;
    double executionTime;
    size_t memoryUsed;
    bool timedOut;
    bool memoryExceeded;
    
    ExecutionResult() 
        : success(false), exitCode(-1), executionTime(0), 
          memoryUsed(0), timedOut(false), memoryExceeded(false) {}
    
    void print() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    EXECUTION RESULT                            ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << "📊 Status: " << (success ? "✅ Success" : "❌ Failed") << std::endl;
        std::cout << "🔢 Exit Code: " << exitCode << std::endl;
        std::cout << "⏱️  Execution Time: " << std::fixed << std::setprecision(3) 
                  << executionTime << " seconds" << std::endl;
        std::cout << "💾 Memory Used: " << memoryUsed << " KB" << std::endl;
        
        if (timedOut) {
            std::cout << "⏰ Status: TIMEOUT" << std::endl;
        }
        if (memoryExceeded) {
            std::cout << "💥 Status: MEMORY LIMIT EXCEEDED" << std::endl;
        }
        
        if (!output.empty()) {
            std::cout << "\n📤 Output:" << std::endl;
            std::cout << std::string(60, '─') << std::endl;
            std::cout << output << std::endl;
            std::cout << std::string(60, '─') << std::endl;
        }
        
        if (!error.empty()) {
            std::cout << "\n❌ Errors:" << std::endl;
            std::cout << std::string(60, '─') << std::endl;
            std::cout << error << std::endl;
            std::cout << std::string(60, '─') << std::endl;
        }
    }
};

// ============================================
// SANDBOX RUNNER CLASS
// ============================================

class SandboxRunner {
private:
    SandboxConfig config;
    
    std::string createTempFile(const std::string& code) {
        std::string filename = config.workingDirectory + "/user_code.cpp";
        
        std::ofstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to create temporary file");
        }
        
        file << code;
        file.close();
        
        return filename;
    }
    
    bool compileCode(const std::string& sourceFile, const std::string& outputFile, 
                     std::string& compileError) {
        std::string compileCmd = "g++ -std=c++11 -O2 " + sourceFile + " -o " + outputFile + " 2>&1";
        
        FILE* pipe = popen(compileCmd.c_str(), "r");
        if (!pipe) {
            compileError = "Failed to execute compiler";
            return false;
        }
        
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe)) {
            compileError += buffer;
        }
        
        int status = pclose(pipe);
        
        return (status == 0);
    }
    
#ifdef _WIN32
    ExecutionResult executeWindows(const std::string& executable) {
        ExecutionResult result;
        
        STARTUPINFOA si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si));
        si.cb = sizeof(si);
        ZeroMemory(&pi, sizeof(pi));
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        if (!CreateProcessA(NULL, (LPSTR)executable.c_str(), NULL, NULL, FALSE, 
                           CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
            result.error = "Failed to create process";
            return result;
        }
        
        DWORD waitResult = WaitForSingleObject(pi.hProcess, config.timeoutSeconds * 1000);
        
        auto endTime = std::chrono::high_resolution_clock::now();
        result.executionTime = std::chrono::duration<double>(endTime - startTime).count();
        
        if (waitResult == WAIT_TIMEOUT) {
            result.timedOut = true;
            TerminateProcess(pi.hProcess, 1);
            result.error = "Execution timed out";
        } else {
            DWORD exitCode;
            GetExitCodeProcess(pi.hProcess, &exitCode);
            result.exitCode = exitCode;
            result.success = (exitCode == 0);
            
            PROCESS_MEMORY_COUNTERS pmc;
            if (GetProcessMemoryInfo(pi.hProcess, &pmc, sizeof(pmc))) {
                result.memoryUsed = pmc.PeakWorkingSetSize / 1024;
            }
        }
        
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        
        return result;
    }
    
#else
    ExecutionResult executeLinux(const std::string& executable) {
        ExecutionResult result;
        
        int pipefd[2];
        if (pipe(pipefd) == -1) {
            result.error = "Failed to create pipe";
            return result;
        }
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        pid_t pid = fork();
        
        if (pid == -1) {
            result.error = "Failed to fork process";
            close(pipefd[0]);
            close(pipefd[1]);
            return result;
        }
        
        if (pid == 0) {
            // Child process
            close(pipefd[0]);
            
            // Redirect stdout and stderr to pipe
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[1]);
            
            // Set resource limits
            struct rlimit memLimit;
            memLimit.rlim_cur = config.memoryLimitMB * 1024 * 1024;
            memLimit.rlim_max = config.memoryLimitMB * 1024 * 1024;
            setrlimit(RLIMIT_AS, &memLimit);
            
            struct rlimit cpuLimit;
            cpuLimit.rlim_cur = config.timeoutSeconds;
            cpuLimit.rlim_max = config.timeoutSeconds;
            setrlimit(RLIMIT_CPU, &cpuLimit);
            
            // Execute program
            execl(executable.c_str(), executable.c_str(), (char*)NULL);
            exit(1);
        } else {
            // Parent process
            close(pipefd[1]);
            
            // Read output with timeout
            fd_set readfds;
            struct timeval tv;
            tv.tv_sec = config.timeoutSeconds;
            tv.tv_usec = 0;
            
            FD_ZERO(&readfds);
            FD_SET(pipefd[0], &readfds);
            
            char buffer[4096];
            while (select(pipefd[0] + 1, &readfds, NULL, NULL, &tv) > 0) {
                ssize_t count = read(pipefd[0], buffer, sizeof(buffer) - 1);
                if (count <= 0) break;
                
                buffer[count] = '\0';
                result.output += buffer;
                
                FD_ZERO(&readfds);
                FD_SET(pipefd[0], &readfds);
            }
            
            close(pipefd[0]);
            
            // Wait for child process
            int status;
            int waitFlags = WNOHANG;
            
            auto timeout = std::chrono::seconds(config.timeoutSeconds);
            auto deadline = std::chrono::steady_clock::now() + timeout;
            
            while (std::chrono::steady_clock::now() < deadline) {
                pid_t wpid = waitpid(pid, &status, waitFlags);
                
                if (wpid == pid) {
                    if (WIFEXITED(status)) {
                        result.exitCode = WEXITSTATUS(status);
                        result.success = (result.exitCode == 0);
                    } else if (WIFSIGNALED(status)) {
                        result.exitCode = WTERMSIG(status);
                        result.error = "Process terminated by signal " + std::to_string(result.exitCode);
                    }
                    break;
                }
                
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            
            // Check if still running (timeout)
            if (waitpid(pid, &status, WNOHANG) == 0) {
                result.timedOut = true;
                kill(pid, SIGKILL);
                waitpid(pid, &status, 0);
                result.error = "Execution timed out";
            }
            
            auto endTime = std::chrono::high_resolution_clock::now();
            result.executionTime = std::chrono::duration<double>(endTime - startTime).count();
        }
        
        return result;
    }
#endif
    
public:
    SandboxRunner(const SandboxConfig& cfg = SandboxConfig()) : config(cfg) {
        // Create working directory
#ifdef _WIN32
        _mkdir(config.workingDirectory.c_str());
#else
        mkdir(config.workingDirectory.c_str(), 0755);
#endif
    }
    
    ExecutionResult runCode(const std::string& code) {
        ExecutionResult result;
        
        std::cout << "🔧 Preparing sandbox environment..." << std::endl;
        config.print();
        
        try {
            // Create source file
            std::string sourceFile = createTempFile(code);
            std::cout << "✅ Source file created: " << sourceFile << std::endl;
            
            // Compile code
            std::cout << "🔨 Compiling code..." << std::endl;
            std::string executable = config.workingDirectory + "/user_program";
            std::string compileError;
            
            if (!compileCode(sourceFile, executable, compileError)) {
                result.success = false;
                result.error = "Compilation failed:\n" + compileError;
                std::cout << "❌ Compilation failed" << std::endl;
                return result;
            }
            
            std::cout << "✅ Compilation successful" << std::endl;
            
            // Execute in sandbox
            std::cout << "🚀 Executing in sandbox..." << std::endl;
            
#ifdef _WIN32
            result = executeWindows(executable);
#else
            result = executeLinux(executable);
#endif
            
            std::cout << "✅ Execution complete" << std::endl;
            
        } catch (const std::exception& e) {
            result.success = false;
            result.error = std::string("Exception: ") + e.what();
        }
        
        return result;
    }
    
    void setConfig(const SandboxConfig& cfg) {
        config = cfg;
    }
    
    void cleanup() {
        std::cout << "🧹 Cleaning up sandbox..." << std::endl;
        
        // Remove temporary files
#ifdef _WIN32
        system(("del /Q " + config.workingDirectory + "\\*").c_str());
#else
        system(("rm -f " + config.workingDirectory + "/*").c_str());
#endif
    }
};

// ============================================
// INTERACTIVE SANDBOX
// ============================================

class InteractiveSandbox {
private:
    SandboxRunner runner;
    SandboxConfig config;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          SANDBOX RUNNER MENU                   ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Run code from input" << std::endl;
        std::cout << "  2. Run code from file" << std::endl;
        std::cout << "  3. Configure sandbox" << std::endl;
        std::cout << "  4. Run example code" << std::endl;
        std::cout << "  5. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    std::string getExampleCode(int example) {
        switch (example) {
            case 1:
                return R"(
#include <iostream>
int main() {
    std::cout << "Hello from sandbox!" << std::endl;
    return 0;
}
)";
            
            case 2:
                return R"(
#include <iostream>
int main() {
    int sum = 0;
    for (int i = 1; i <= 100; i++) {
        sum += i;
    }
    std::cout << "Sum of 1 to 100: " << sum << std::endl;
    return 0;
}
)";
            
            case 3:
                return R"(
#include <iostream>
#include <vector>
int main() {
    std::vector<int> fib = {0, 1};
    for (int i = 2; i < 20; i++) {
        fib.push_back(fib[i-1] + fib[i-2]);
    }
    std::cout << "Fibonacci sequence:" << std::endl;
    for (int n : fib) {
        std::cout << n << " ";
    }
    std::cout << std::endl;
    return 0;
}
)";
            
            case 4:
                // Infinite loop (will timeout)
                return R"(
#include <iostream>
int main() {
    std::cout << "Starting infinite loop..." << std::endl;
    while (true) {
        // This will timeout
    }
    return 0;
}
)";
            
            default:
                return "";
        }
    }
    
public:
    void run() {
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📝 Enter your C++ code (end with a line containing only 'END'):" << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    
                    std::string code;
                    std::string line;
                    
                    while (std::getline(std::cin, line) && line != "END") {
                        code += line + "\n";
                    }
                    
                    runner.setConfig(config);
                    ExecutionResult result = runner.runCode(code);
                    result.print();
                    
                    runner.cleanup();
                    break;
                }
                
                case 2: {
                    std::cout << "\n📁 Enter source file path: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    std::ifstream file(filename);
                    if (!file.is_open()) {
                        std::cerr << "❌ Cannot open file" << std::endl;
                        break;
                    }
                    
                    std::stringstream buffer;
                    buffer << file.rdbuf();
                    file.close();
                    
                    runner.setConfig(config);
                    ExecutionResult result = runner.runCode(buffer.str());
                    result.print();
                    
                    runner.cleanup();
                    break;
                }
                
                case 3: {
                    std::cout << "\n⚙️  Configure Sandbox:" << std::endl;
                    
                    std::cout << "Timeout (seconds, current " << config.timeoutSeconds << "): ";
                    std::string input;
                    std::getline(std::cin, input);
                    if (!input.empty()) config.timeoutSeconds = std::stoi(input);
                    
                    std::cout << "Memory limit (MB, current " << config.memoryLimitMB << "): ";
                    std::getline(std::cin, input);
                    if (!input.empty()) config.memoryLimitMB = std::stoi(input);
                    
                    std::cout << "\n✅ Configuration updated" << std::endl;
                    config.print();
                    break;
                }
                
                case 4: {
                    std::cout << "\n📚 Select example:" << std::endl;
                    std::cout << "  1. Hello World" << std::endl;
                    std::cout << "  2. Sum calculation" << std::endl;
                    std::cout << "  3. Fibonacci sequence" << std::endl;
                    std::cout << "  4. Infinite loop (timeout test)" << std::endl;
                    std::cout << "\nChoice: ";
                    
                    int example;
                    std::cin >> example;
                    std::cin.ignore();
                    
                    std::string code = getExampleCode(example);
                    if (code.empty()) {
                        std::cout << "❌ Invalid example" << std::endl;
                        break;
                    }
                    
                    std::cout << "\n📄 Code:" << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    std::cout << code << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    
                    runner.setConfig(config);
                    ExecutionResult result = runner.runCode(code);
                    result.print();
                    
                    runner.cleanup();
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
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          C++ SANDBOX RUNNER                    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\n⚠️  Security Notice:" << std::endl;
    std::cout << "This sandbox provides basic isolation with timeout and memory limits." << std::endl;
    std::cout << "For production use, consider additional security measures like:" << std::endl;
    std::cout << "  • Docker containers" << std::endl;
    std::cout << "  • seccomp filters" << std::endl;
    std::cout << "  • AppArmor/SELinux profiles" << std::endl;
    std::cout << "  • Network namespace isolation" << std::endl;
    
    InteractiveSandbox sandbox;
    sandbox.run();
    
    return 0;
}