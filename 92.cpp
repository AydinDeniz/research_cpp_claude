#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <memory>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
    #include <windows.h>
    #define popen _popen
    #define pclose _pclose
#else
    #include <unistd.h>
    #include <sys/wait.h>
#endif

class CommandExecutor {
private:
    std::string command;
    std::string output;
    std::string error;
    int exitCode;
    
    bool isSafeCommand(const std::string& cmd) {
        std::vector<std::string> dangerousPatterns = {
            "rm -rf /",
            "format",
            "del /f /s /q",
            "mkfs",
            ":(){:|:&};:",  // Fork bomb
            "dd if=/dev/zero",
            "chmod -R 777 /",
            "shutdown",
            "reboot"
        };
        
        std::string lowerCmd = cmd;
        std::transform(lowerCmd.begin(), lowerCmd.end(), lowerCmd.begin(), ::tolower);
        
        for (const auto& pattern : dangerousPatterns) {
            if (lowerCmd.find(pattern) != std::string::npos) {
                return false;
            }
        }
        
        return true;
    }
    
    std::string sanitizeCommand(const std::string& cmd) {
        std::string sanitized = cmd;
        
        // Remove potentially dangerous characters for shell injection
        std::vector<std::string> dangerousChars = {";", "|", "&", "`", "$", "(", ")", "<", ">", "\n", "\r"};
        
        // This is a basic sanitization - in production, use proper escaping
        for (const auto& ch : dangerousChars) {
            size_t pos = 0;
            while ((pos = sanitized.find(ch, pos)) != std::string::npos) {
                // For demonstration, we'll just warn about these
                std::cerr << "Warning: Potentially dangerous character found: " << ch << std::endl;
                pos++;
            }
        }
        
        return sanitized;
    }
    
public:
    CommandExecutor(const std::string& cmd) 
        : command(cmd), exitCode(-1) {}
    
    bool execute() {
        if (!isSafeCommand(command)) {
            error = "Command rejected: Potentially dangerous command detected";
            std::cerr << error << std::endl;
            return false;
        }
        
        return executeUsingPopen();
    }
    
    bool executeUsingPopen() {
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) {
            error = "Failed to execute command";
            return false;
        }
        
        char buffer[256];
        output.clear();
        
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            output += buffer;
        }
        
        exitCode = pclose(pipe);
        
#ifndef _WIN32
        if (WIFEXITED(exitCode)) {
            exitCode = WEXITSTATUS(exitCode);
        }
#endif
        
        return exitCode == 0;
    }
    
#ifndef _WIN32
    bool executeUsingFork() {
        int pipefd[2];
        if (pipe(pipefd) == -1) {
            error = "Failed to create pipe";
            return false;
        }
        
        pid_t pid = fork();
        
        if (pid == -1) {
            error = "Failed to fork process";
            close(pipefd[0]);
            close(pipefd[1]);
            return false;
        }
        
        if (pid == 0) {
            // Child process
            close(pipefd[0]);
            dup2(pipefd[1], STDOUT_FILENO);
            dup2(pipefd[1], STDERR_FILENO);
            close(pipefd[1]);
            
            execl("/bin/sh", "sh", "-c", command.c_str(), nullptr);
            exit(127);
        } else {
            // Parent process
            close(pipefd[1]);
            
            char buffer[256];
            ssize_t bytesRead;
            output.clear();
            
            while ((bytesRead = read(pipefd[0], buffer, sizeof(buffer) - 1)) > 0) {
                buffer[bytesRead] = '\0';
                output += buffer;
            }
            
            close(pipefd[0]);
            
            int status;
            waitpid(pid, &status, 0);
            
            if (WIFEXITED(status)) {
                exitCode = WEXITSTATUS(status);
            } else {
                exitCode = -1;
            }
            
            return exitCode == 0;
        }
    }
#endif
    
#ifdef _WIN32
    bool executeUsingCreateProcess() {
        SECURITY_ATTRIBUTES saAttr;
        saAttr.nLength = sizeof(SECURITY_ATTRIBUTES);
        saAttr.bInheritHandle = TRUE;
        saAttr.lpSecurityDescriptor = NULL;
        
        HANDLE hChildStdoutRd, hChildStdoutWr;
        
        if (!CreatePipe(&hChildStdoutRd, &hChildStdoutWr, &saAttr, 0)) {
            error = "Failed to create pipe";
            return false;
        }
        
        SetHandleInformation(hChildStdoutRd, HANDLE_FLAG_INHERIT, 0);
        
        PROCESS_INFORMATION piProcInfo;
        STARTUPINFOA siStartInfo;
        
        ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));
        ZeroMemory(&siStartInfo, sizeof(STARTUPINFO));
        
        siStartInfo.cb = sizeof(STARTUPINFO);
        siStartInfo.hStdError = hChildStdoutWr;
        siStartInfo.hStdOutput = hChildStdoutWr;
        siStartInfo.dwFlags |= STARTF_USESTDHANDLES;
        
        std::string cmdLine = "cmd.exe /c " + command;
        
        BOOL success = CreateProcessA(NULL, (LPSTR)cmdLine.c_str(), NULL, NULL, TRUE,
                                     0, NULL, NULL, &siStartInfo, &piProcInfo);
        
        if (!success) {
            error = "Failed to create process";
            CloseHandle(hChildStdoutRd);
            CloseHandle(hChildStdoutWr);
            return false;
        }
        
        CloseHandle(hChildStdoutWr);
        
        DWORD bytesRead;
        char buffer[256];
        output.clear();
        
        while (ReadFile(hChildStdoutRd, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0) {
            buffer[bytesRead] = '\0';
            output += buffer;
        }
        
        WaitForSingleObject(piProcInfo.hProcess, INFINITE);
        
        DWORD dwExitCode;
        GetExitCodeProcess(piProcInfo.hProcess, &dwExitCode);
        exitCode = dwExitCode;
        
        CloseHandle(piProcInfo.hProcess);
        CloseHandle(piProcInfo.hThread);
        CloseHandle(hChildStdoutRd);
        
        return exitCode == 0;
    }
#endif
    
    std::string getOutput() const {
        return output;
    }
    
    std::string getError() const {
        return error;
    }
    
    int getExitCode() const {
        return exitCode;
    }
    
    void printOutput() const {
        if (!output.empty()) {
            std::cout << "=== Command Output ===" << std::endl;
            std::cout << output;
            if (output.back() != '\n') {
                std::cout << std::endl;
            }
        }
    }
    
    void printStatus() const {
        std::cout << "=== Execution Status ===" << std::endl;
        std::cout << "Command: " << command << std::endl;
        std::cout << "Exit Code: " << exitCode << std::endl;
        
        if (!error.empty()) {
            std::cout << "Error: " << error << std::endl;
        }
    }
};

class CommandLineParser {
public:
    static std::string parseCommand(int argc, char* argv[]) {
        if (argc < 2) {
            return "";
        }
        
        std::string command;
        for (int i = 1; i < argc; i++) {
            if (i > 1) command += " ";
            command += argv[i];
        }
        
        return command;
    }
    
    static void printUsage(const char* programName) {
        std::cout << "Usage: " << programName << " <command> [arguments...]" << std::endl;
        std::cout << "\nExamples:" << std::endl;
#ifdef _WIN32
        std::cout << "  " << programName << " dir" << std::endl;
        std::cout << "  " << programName << " echo Hello World" << std::endl;
        std::cout << "  " << programName << " ipconfig" << std::endl;
        std::cout << "  " << programName << " systeminfo" << std::endl;
#else
        std::cout << "  " << programName << " ls -la" << std::endl;
        std::cout << "  " << programName << " echo Hello World" << std::endl;
        std::cout << "  " << programName << " pwd" << std::endl;
        std::cout << "  " << programName << " date" << std::endl;
        std::cout << "  " << programName << " uname -a" << std::endl;
#endif
    }
};

void demonstrateCommands() {
    std::cout << "=== Command Executor Demonstration ===" << std::endl;
    
    std::vector<std::string> commands;
    
#ifdef _WIN32
    commands = {
        "echo Hello from Windows!",
        "dir /b",
        "date /t",
        "time /t"
    };
#else
    commands = {
        "echo Hello from Unix!",
        "ls -l",
        "pwd",
        "date",
        "whoami"
    };
#endif
    
    for (const auto& cmd : commands) {
        std::cout << "\n--- Executing: " << cmd << " ---" << std::endl;
        
        CommandExecutor executor(cmd);
        bool success = executor.execute();
        
        executor.printOutput();
        
        if (!success) {
            std::cout << "Command failed with exit code: " << executor.getExitCode() << std::endl;
        }
        
        std::cout << std::endl;
    }
}

void testDangerousCommands() {
    std::cout << "\n=== Testing Safety Features ===" << std::endl;
    
    std::vector<std::string> dangerousCommands = {
        "rm -rf /",
        "format C:",
        "shutdown -h now"
    };
    
    for (const auto& cmd : dangerousCommands) {
        std::cout << "\nAttempting dangerous command: " << cmd << std::endl;
        CommandExecutor executor(cmd);
        bool success = executor.execute();
        
        if (!success) {
            std::cout << "✓ Command blocked successfully" << std::endl;
        } else {
            std::cout << "✗ WARNING: Dangerous command was not blocked!" << std::endl;
        }
    }
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        CommandLineParser::printUsage(argv[0]);
        std::cout << "\n--- Running demonstration mode ---\n" << std::endl;
        
        demonstrateCommands();
        testDangerousCommands();
        
        return 0;
    }
    
    std::string command = CommandLineParser::parseCommand(argc, argv);
    
    std::cout << "Executing command: " << command << std::endl;
    std::cout << std::string(50, '=') << std::endl;
    
    CommandExecutor executor(command);
    bool success = executor.execute();
    
    executor.printOutput();
    std::cout << std::string(50, '=') << std::endl;
    executor.printStatus();
    
    return executor.getExitCode();
}