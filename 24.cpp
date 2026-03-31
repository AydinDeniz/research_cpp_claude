// ============================================
// SHELL COMMAND EXECUTOR WITH OUTPUT CAPTURE
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <memory>
#include <cstring>
#include <chrono>
#include <iomanip>

#ifdef _WIN32
    #include <windows.h>
    #define popen _popen
    #define pclose _pclose
#else
    #include <unistd.h>
    #include <sys/wait.h>
    #include <signal.h>
#endif

// ============================================
// COMMAND RESULT STRUCTURE
// ============================================

struct CommandResult {
    std::string output;
    std::string error;
    int exitCode;
    double executionTime;
    bool success;
    
    CommandResult() : exitCode(-1), executionTime(0.0), success(false) {}
};

// ============================================
// SHELL EXECUTOR CLASS
// ============================================

class ShellExecutor {
private:
    int timeoutSeconds;
    
    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t\n\r");
        if (first == std::string::npos) return "";
        
        size_t last = str.find_last_not_of(" \t\n\r");
        return str.substr(first, (last - first + 1));
    }
    
public:
    ShellExecutor(int timeout = 30) : timeoutSeconds(timeout) {}
    
    // Execute command and capture output (simple method)
    CommandResult execute(const std::string& command) {
        CommandResult result;
        auto startTime = std::chrono::high_resolution_clock::now();
        
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) {
            result.error = "Failed to execute command";
            result.success = false;
            return result;
        }
        
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            result.output += buffer;
        }
        
        int status = pclose(pipe);
        
        auto endTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = endTime - startTime;
        result.executionTime = elapsed.count();
        
#ifdef _WIN32
        result.exitCode = status;
#else
        result.exitCode = WEXITSTATUS(status);
#endif
        
        result.success = (result.exitCode == 0);
        
        return result;
    }
    
    // Execute command with separate stdout and stderr
    CommandResult executeWithError(const std::string& command) {
        CommandResult result;
        auto startTime = std::chrono::high_resolution_clock::now();
        
#ifdef _WIN32
        // Windows implementation
        std::string fullCommand = command + " 2>&1";
        result = execute(fullCommand);
#else
        // Unix implementation with separate stderr
        std::string tempOut = "/tmp/cmd_out_" + std::to_string(getpid());
        std::string tempErr = "/tmp/cmd_err_" + std::to_string(getpid());
        
        std::string fullCommand = command + " > " + tempOut + " 2> " + tempErr;
        
        int status = system(fullCommand.c_str());
        result.exitCode = WEXITSTATUS(status);
        result.success = (result.exitCode == 0);
        
        // Read stdout
        FILE* outFile = fopen(tempOut.c_str(), "r");
        if (outFile) {
            char buffer[256];
            while (fgets(buffer, sizeof(buffer), outFile) != nullptr) {
                result.output += buffer;
            }
            fclose(outFile);
            unlink(tempOut.c_str());
        }
        
        // Read stderr
        FILE* errFile = fopen(tempErr.c_str(), "r");
        if (errFile) {
            char buffer[256];
            while (fgets(buffer, sizeof(buffer), errFile) != nullptr) {
                result.error += buffer;
            }
            fclose(errFile);
            unlink(tempErr.c_str());
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> elapsed = endTime - startTime;
        result.executionTime = elapsed.count();
#endif
        
        return result;
    }
    
    // Execute command and get output as vector of lines
    std::vector<std::string> executeAndGetLines(const std::string& command) {
        std::vector<std::string> lines;
        CommandResult result = execute(command);
        
        if (result.success) {
            std::istringstream stream(result.output);
            std::string line;
            
            while (std::getline(stream, line)) {
                line = trim(line);
                if (!line.empty()) {
                    lines.push_back(line);
                }
            }
        }
        
        return lines;
    }
    
    // Execute command with live output streaming
    void executeWithLiveOutput(const std::string& command) {
        std::cout << "Executing: " << command << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) {
            std::cerr << "Failed to execute command" << std::endl;
            return;
        }
        
        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            std::cout << buffer;
            std::cout.flush();
        }
        
        int status = pclose(pipe);
        
#ifdef _WIN32
        int exitCode = status;
#else
        int exitCode = WEXITSTATUS(status);
#endif
        
        std::cout << std::string(60, '-') << std::endl;
        std::cout << "Exit code: " << exitCode << std::endl;
    }
    
    // Check if command exists
    bool commandExists(const std::string& command) {
#ifdef _WIN32
        std::string checkCmd = "where " + command + " >nul 2>&1";
#else
        std::string checkCmd = "which " + command + " >/dev/null 2>&1";
#endif
        
        int result = system(checkCmd.c_str());
        return (result == 0);
    }
};

// ============================================
// COMMAND UTILITIES
// ============================================

class CommandUtilities {
private:
    ShellExecutor executor;
    
public:
    // Ping a host
    CommandResult ping(const std::string& host, int count = 4) {
#ifdef _WIN32
        std::string command = "ping -n " + std::to_string(count) + " " + host;
#else
        std::string command = "ping -c " + std::to_string(count) + " " + host;
#endif
        return executor.execute(command);
    }
    
    // Traceroute to a host
    CommandResult traceroute(const std::string& host) {
#ifdef _WIN32
        std::string command = "tracert " + host;
#else
        std::string command = "traceroute " + host;
#endif
        return executor.execute(command);
    }
    
    // Get network interfaces
    CommandResult getNetworkInterfaces() {
#ifdef _WIN32
        return executor.execute("ipconfig");
#else
        return executor.execute("ifconfig");
#endif
    }
    
    // Get current directory listing
    CommandResult listDirectory(const std::string& path = ".") {
#ifdef _WIN32
        return executor.execute("dir \"" + path + "\"");
#else
        return executor.execute("ls -lah \"" + path + "\"");
#endif
    }
    
    // Get system information
    CommandResult getSystemInfo() {
#ifdef _WIN32
        return executor.execute("systeminfo");
#else
        return executor.execute("uname -a");
#endif
    }
    
    // Get disk usage
    CommandResult getDiskUsage() {
#ifdef _WIN32
        return executor.execute("wmic logicaldisk get size,freespace,caption");
#else
        return executor.execute("df -h");
#endif
    }
    
    // Get running processes
    CommandResult getProcessList() {
#ifdef _WIN32
        return executor.execute("tasklist");
#else
        return executor.execute("ps aux");
#endif
    }
    
    // Download file using curl
    CommandResult downloadFile(const std::string& url, const std::string& output) {
        std::string command = "curl -o \"" + output + "\" \"" + url + "\"";
        return executor.execute(command);
    }
    
    // Compress files
    CommandResult compressFiles(const std::string& archive, 
                                const std::vector<std::string>& files) {
#ifdef _WIN32
        // Use PowerShell for compression on Windows
        std::string fileList;
        for (const auto& file : files) {
            fileList += "'" + file + "',";
        }
        if (!fileList.empty()) fileList.pop_back();
        
        std::string command = "powershell Compress-Archive -Path " + 
                            fileList + " -DestinationPath '" + archive + "'";
        return executor.execute(command);
#else
        std::string fileList;
        for (const auto& file : files) {
            fileList += "\"" + file + "\" ";
        }
        
        std::string command = "tar -czf \"" + archive + "\" " + fileList;
        return executor.execute(command);
#endif
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void printResult(const std::string& title, const CommandResult& result) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║ " << std::left << std::setw(47) << title << "║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\n📊 Execution Details:" << std::endl;
    std::cout << "   Status: " << (result.success ? "✅ Success" : "❌ Failed") << std::endl;
    std::cout << "   Exit Code: " << result.exitCode << std::endl;
    std::cout << "   Execution Time: " << std::fixed << std::setprecision(3) 
              << result.executionTime << " seconds" << std::endl;
    
    if (!result.output.empty()) {
        std::cout << "\n📄 Output:" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        std::cout << result.output;
        if (result.output.back() != '\n') std::cout << std::endl;
        std::cout << std::string(60, '-') << std::endl;
    }
    
    if (!result.error.empty()) {
        std::cout << "\n⚠️  Error Output:" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        std::cout << result.error;
        std::cout << std::string(60, '-') << std::endl;
    }
    
    std::cout << std::endl;
}

void demo1_basicCommands() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Shell Commands                 ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    ShellExecutor executor;
    
    // Echo command
    auto result1 = executor.execute("echo Hello from shell!");
    printResult("Echo Command", result1);
    
    // Date command
#ifdef _WIN32
    auto result2 = executor.execute("date /t");
#else
    auto result2 = executor.execute("date");
#endif
    printResult("Date Command", result2);
    
    // Current directory
#ifdef _WIN32
    auto result3 = executor.execute("cd");
#else
    auto result3 = executor.execute("pwd");
#endif
    printResult("Current Directory", result3);
}

void demo2_networkCommands() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Network Commands                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    CommandUtilities utils;
    
    // Ping localhost
    std::cout << "\n🌐 Pinging localhost..." << std::endl;
    auto pingResult = utils.ping("127.0.0.1", 3);
    printResult("Ping Localhost", pingResult);
    
    // Network interfaces
    std::cout << "\n🔌 Getting network interfaces..." << std::endl;
    auto ifResult = utils.getNetworkInterfaces();
    
    // Show only first 20 lines
    std::istringstream stream(ifResult.output);
    std::string line;
    int count = 0;
    std::string limitedOutput;
    
    while (std::getline(stream, line) && count < 20) {
        limitedOutput += line + "\n";
        count++;
    }
    
    ifResult.output = limitedOutput;
    if (count == 20) {
        ifResult.output += "... (output truncated)\n";
    }
    
    printResult("Network Interfaces", ifResult);
}

void demo3_fileOperations() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: File Operations                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    ShellExecutor executor;
    
    // Create a test file
    std::cout << "\n📝 Creating test file..." << std::endl;
#ifdef _WIN32
    executor.execute("echo Test content > test_file.txt");
#else
    executor.execute("echo 'Test content' > test_file.txt");
#endif
    
    // List current directory
    CommandUtilities utils;
    auto listResult = utils.listDirectory(".");
    
    // Limit output
    std::istringstream stream(listResult.output);
    std::string line;
    int count = 0;
    std::string limitedOutput;
    
    while (std::getline(stream, line) && count < 15) {
        limitedOutput += line + "\n";
        count++;
    }
    
    listResult.output = limitedOutput;
    if (count == 15) {
        listResult.output += "... (output truncated)\n";
    }
    
    printResult("Directory Listing", listResult);
    
    // Clean up
#ifdef _WIN32
    executor.execute("del test_file.txt");
#else
    executor.execute("rm -f test_file.txt");
#endif
}

void demo4_commandParsing() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Command Output Parsing               ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    ShellExecutor executor;
    
    // Get output as lines
#ifdef _WIN32
    auto lines = executor.executeAndGetLines("dir /b");
#else
    auto lines = executor.executeAndGetLines("ls");
#endif
    
    std::cout << "\n📋 Files in current directory (parsed as lines):" << std::endl;
    std::cout << std::string(60, '-') << std::endl;
    
    int count = 0;
    for (const auto& line : lines) {
        std::cout << "  " << (++count) << ". " << line << std::endl;
        if (count >= 10) {
            std::cout << "  ... (" << (lines.size() - count) << " more)" << std::endl;
            break;
        }
    }
    
    std::cout << std::string(60, '-') << std::endl;
    std::cout << "Total items: " << lines.size() << std::endl;
}

void demo5_liveOutput() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: Live Output Streaming                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    ShellExecutor executor;
    
    std::cout << "\n🔴 Live streaming command output..." << std::endl;
    std::cout << std::endl;
    
#ifdef _WIN32
    executor.executeWithLiveOutput("ping -n 3 127.0.0.1");
#else
    executor.executeWithLiveOutput("ping -c 3 127.0.0.1");
#endif
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   SHELL COMMAND EXECUTOR WITH OUTPUT CAPTURE   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1) {
        // Execute custom command
        std::string command;
        for (int i = 1; i < argc; i++) {
            command += argv[i];
            if (i < argc - 1) command += " ";
        }
        
        ShellExecutor executor;
        auto result = executor.execute(command);
        printResult("Custom Command: " + command, result);
    } else {
        // Run demos
        demo1_basicCommands();
        demo2_networkCommands();
        demo3_fileOperations();
        demo4_commandParsing();
        demo5_liveOutput();
        
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
    }
    
    return 0;
}