#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <direct.h>
    #pragma comment(lib, "ws2_32.lib")
    #define mkdir(path, mode) _mkdir(path)
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <sys/stat.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

using namespace std::chrono;

// ============================================================================
// FILE COPY UTILITY
// ============================================================================

class FileCopy {
private:
    struct CopyProgress {
        size_t totalBytes;
        size_t copiedBytes;
        system_clock::time_point startTime;
        bool completed;
        bool error;
        std::string errorMessage;
        
        CopyProgress() : totalBytes(0), copiedBytes(0), 
                        completed(false), error(false) {
            startTime = system_clock::now();
        }
        
        double getProgress() const {
            if (totalBytes == 0) return 0.0;
            return (static_cast<double>(copiedBytes) / totalBytes) * 100.0;
        }
        
        double getSpeed() const {
            auto duration = duration_cast<milliseconds>(
                system_clock::now() - startTime).count();
            
            if (duration == 0) return 0.0;
            return (static_cast<double>(copiedBytes) / 1024.0) / 
                   (duration / 1000.0); // KB/s
        }
        
        std::string getETA() const {
            double speed = getSpeed() * 1024.0; // bytes/s
            if (speed == 0) return "Unknown";
            
            size_t remaining = totalBytes - copiedBytes;
            int seconds = static_cast<int>(remaining / speed);
            
            int minutes = seconds / 60;
            int secs = seconds % 60;
            
            std::ostringstream oss;
            if (minutes > 0) oss << minutes << "m ";
            oss << secs << "s";
            
            return oss.str();
        }
    };
    
    static std::string formatSize(size_t bytes) {
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        int unit = 0;
        double size = static_cast<double>(bytes);
        
        while (size >= 1024 && unit < 4) {
            size /= 1024;
            unit++;
        }
        
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << size << " " << units[unit];
        return oss.str();
    }
    
    static bool fileExists(const std::string& path) {
        std::ifstream file(path);
        return file.good();
    }
    
    static size_t getFileSize(const std::string& path) {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) return 0;
        return file.tellg();
    }
    
    static std::string extractDirectory(const std::string& path) {
        size_t pos = path.find_last_of("/\\");
        if (pos != std::string::npos) {
            return path.substr(0, pos);
        }
        return "";
    }
    
    static bool createDirectories(const std::string& path) {
        if (path.empty()) return true;
        
        size_t pos = 0;
        while ((pos = path.find_first_of("/\\", pos)) != std::string::npos) {
            std::string dir = path.substr(0, pos++);
            if (!dir.empty()) {
                mkdir(dir.c_str(), 0755);
            }
        }
        
        return true;
    }
    
public:
    static bool copyFile(const std::string& source, 
                        const std::string& destination,
                        bool showProgress = true,
                        bool overwrite = false) {
        
        // Check if source exists
        if (!fileExists(source)) {
            std::cerr << "Error: Source file does not exist: " << source 
                     << std::endl;
            return false;
        }
        
        // Check if destination exists
        if (!overwrite && fileExists(destination)) {
            std::cerr << "Error: Destination file already exists: " 
                     << destination << std::endl;
            std::cout << "Use overwrite option to replace it." << std::endl;
            return false;
        }
        
        // Create destination directory if needed
        std::string destDir = extractDirectory(destination);
        if (!destDir.empty()) {
            createDirectories(destDir);
        }
        
        // Open files
        std::ifstream input(source, std::ios::binary);
        if (!input.is_open()) {
            std::cerr << "Error: Cannot open source file: " << source 
                     << std::endl;
            return false;
        }
        
        std::ofstream output(destination, std::ios::binary);
        if (!output.is_open()) {
            std::cerr << "Error: Cannot create destination file: " 
                     << destination << std::endl;
            return false;
        }
        
        // Get file size
        CopyProgress progress;
        progress.totalBytes = getFileSize(source);
        
        if (showProgress) {
            std::cout << "Copying: " << source << " -> " << destination 
                     << std::endl;
            std::cout << "Size: " << formatSize(progress.totalBytes) 
                     << std::endl;
        }
        
        // Copy in chunks
        const size_t BUFFER_SIZE = 8192; // 8 KB
        std::vector<char> buffer(BUFFER_SIZE);
        
        while (input.read(buffer.data(), BUFFER_SIZE) || input.gcount() > 0) {
            std::streamsize bytesRead = input.gcount();
            output.write(buffer.data(), bytesRead);
            
            progress.copiedBytes += bytesRead;
            
            if (showProgress && progress.totalBytes > 1024 * 1024) { // Show for files > 1MB
                std::cout << "\rProgress: " << std::fixed 
                         << std::setprecision(1) << progress.getProgress() 
                         << "% (" << formatSize(progress.copiedBytes) << " / " 
                         << formatSize(progress.totalBytes) << ") "
                         << "Speed: " << std::fixed << std::setprecision(2) 
                         << progress.getSpeed() << " KB/s "
                         << "ETA: " << progress.getETA() << "    ";
                std::cout.flush();
            }
        }
        
        if (showProgress && progress.totalBytes > 1024 * 1024) {
            std::cout << std::endl;
        }
        
        input.close();
        output.close();
        
        progress.completed = true;
        
        if (showProgress) {
            std::cout << "Copy completed successfully!" << std::endl;
            std::cout << "Total time: " << std::fixed << std::setprecision(2)
                     << duration_cast<milliseconds>(
                         system_clock::now() - progress.startTime).count() / 1000.0
                     << " seconds" << std::endl;
        }
        
        return true;
    }
    
    static bool copyFileWithVerification(const std::string& source,
                                         const std::string& destination,
                                         bool showProgress = true) {
        
        if (!copyFile(source, destination, showProgress, true)) {
            return false;
        }
        
        // Verify copy
        if (showProgress) {
            std::cout << "Verifying copy..." << std::endl;
        }
        
        size_t sourceSize = getFileSize(source);
        size_t destSize = getFileSize(destination);
        
        if (sourceSize != destSize) {
            std::cerr << "Error: File sizes do not match!" << std::endl;
            std::cerr << "Source: " << sourceSize << " bytes" << std::endl;
            std::cerr << "Destination: " << destSize << " bytes" << std::endl;
            return false;
        }
        
        if (showProgress) {
            std::cout << "Verification successful!" << std::endl;
        }
        
        return true;
    }
    
    static bool moveFile(const std::string& source,
                        const std::string& destination,
                        bool showProgress = true) {
        
        if (!copyFile(source, destination, showProgress, true)) {
            return false;
        }
        
        if (std::remove(source.c_str()) != 0) {
            std::cerr << "Warning: Failed to delete source file" << std::endl;
            return false;
        }
        
        if (showProgress) {
            std::cout << "File moved successfully!" << std::endl;
        }
        
        return true;
    }
};

// ============================================================================
// PEER-TO-PEER CHAT SYSTEM
// ============================================================================

class P2PChat {
private:
    SOCKET socket_;
    std::atomic<bool> running_;
    std::thread receiveThread_;
    std::string username_;
    std::string peerName_;
    
    bool isServer_;
    int port_;
    std::string peerAddress_;
    
    std::mutex outputMutex_;
    
    void initializeWinsock() {
#ifdef _WIN32
        static bool initialized = false;
        if (!initialized) {
            WSADATA wsaData;
            WSAStartup(MAKEWORD(2, 2), &wsaData);
            initialized = true;
        }
#endif
    }
    
    void receiveMessages() {
        char buffer[4096];
        
        while (running_) {
            int bytesReceived = recv(socket_, buffer, sizeof(buffer) - 1, 0);
            
            if (bytesReceived > 0) {
                buffer[bytesReceived] = '\0';
                std::string message(buffer);
                
                // Handle special commands
                if (message.substr(0, 6) == "/name:") {
                    peerName_ = message.substr(6);
                    
                    std::lock_guard<std::mutex> lock(outputMutex_);
                    std::cout << "\n[System] Peer identified as: " << peerName_ 
                             << std::endl;
                    std::cout << "You: ";
                    std::cout.flush();
                } else if (message == "/quit") {
                    std::lock_guard<std::mutex> lock(outputMutex_);
                    std::cout << "\n[System] " << peerName_ 
                             << " has left the chat" << std::endl;
                    running_ = false;
                    break;
                } else {
                    std::lock_guard<std::mutex> lock(outputMutex_);
                    std::cout << "\n" << peerName_ << ": " << message << std::endl;
                    std::cout << "You: ";
                    std::cout.flush();
                }
                
            } else if (bytesReceived == 0) {
                std::lock_guard<std::mutex> lock(outputMutex_);
                std::cout << "\n[System] Connection closed by peer" << std::endl;
                running_ = false;
                break;
            } else {
                running_ = false;
                break;
            }
        }
    }
    
    bool sendMessage(const std::string& message) {
        int bytesSent = send(socket_, message.c_str(), message.length(), 0);
        return bytesSent > 0;
    }
    
public:
    P2PChat(const std::string& name) 
        : socket_(INVALID_SOCKET), running_(false), 
          username_(name), peerName_("Peer"), 
          isServer_(false), port_(0) {
        initializeWinsock();
    }
    
    ~P2PChat() {
        disconnect();
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool startAsServer(int port) {
        port_ = port;
        isServer_ = true;
        
        socket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ == INVALID_SOCKET) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }
        
        int opt = 1;
        setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, 
                  (const char*)&opt, sizeof(opt));
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(socket_, (struct sockaddr*)&serverAddr, 
                sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Failed to bind socket" << std::endl;
            closesocket(socket_);
            return false;
        }
        
        if (listen(socket_, 1) == SOCKET_ERROR) {
            std::cerr << "Failed to listen on socket" << std::endl;
            closesocket(socket_);
            return false;
        }
        
        std::cout << "Waiting for connection on port " << port << "..." 
                 << std::endl;
        
        struct sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);
        
        SOCKET clientSocket = accept(socket_, (struct sockaddr*)&clientAddr,
                                     &clientAddrLen);
        
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Failed to accept connection" << std::endl;
            closesocket(socket_);
            return false;
        }
        
        closesocket(socket_);
        socket_ = clientSocket;
        
        peerAddress_ = inet_ntoa(clientAddr.sin_addr);
        
        std::cout << "Connected to peer: " << peerAddress_ << std::endl;
        
        // Send username
        sendMessage("/name:" + username_);
        
        running_ = true;
        receiveThread_ = std::thread(&P2PChat::receiveMessages, this);
        
        return true;
    }
    
    bool connectToPeer(const std::string& address, int port) {
        peerAddress_ = address;
        port_ = port;
        isServer_ = false;
        
        socket_ = socket(AF_INET, SOCK_STREAM, 0);
        if (socket_ == INVALID_SOCKET) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = inet_addr(address.c_str());
        serverAddr.sin_port = htons(port);
        
        std::cout << "Connecting to " << address << ":" << port << "..." 
                 << std::endl;
        
        if (connect(socket_, (struct sockaddr*)&serverAddr, 
                   sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Failed to connect to peer" << std::endl;
            closesocket(socket_);
            return false;
        }
        
        std::cout << "Connected successfully!" << std::endl;
        
        // Send username
        sendMessage("/name:" + username_);
        
        running_ = true;
        receiveThread_ = std::thread(&P2PChat::receiveMessages, this);
        
        return true;
    }
    
    void chat() {
        std::cout << "\n=== Chat Started ===" << std::endl;
        std::cout << "Commands:" << std::endl;
        std::cout << "  /quit - Exit chat" << std::endl;
        std::cout << "  /clear - Clear screen" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        std::string input;
        
        while (running_) {
            std::cout << "You: ";
            std::getline(std::cin, input);
            
            if (input.empty()) continue;
            
            if (input == "/quit") {
                sendMessage("/quit");
                running_ = false;
                break;
            } else if (input == "/clear") {
#ifdef _WIN32
                system("cls");
#else
                system("clear");
#endif
                continue;
            }
            
            if (!sendMessage(input)) {
                std::cerr << "Failed to send message" << std::endl;
                running_ = false;
                break;
            }
        }
        
        disconnect();
    }
    
    void disconnect() {
        running_ = false;
        
        if (receiveThread_.joinable()) {
            receiveThread_.join();
        }
        
        if (socket_ != INVALID_SOCKET) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET;
        }
        
        std::cout << "\n[System] Chat ended" << std::endl;
    }
    
    bool isRunning() const {
        return running_;
    }
};

// ============================================================================
// DEMONSTRATIONS
// ============================================================================

void demonstrateFileCopy() {
    std::cout << "=== File Copy Utility Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create a test file
    std::cout << "Creating test file..." << std::endl;
    std::ofstream testFile("test_source.txt");
    for (int i = 0; i < 10000; i++) {
        testFile << "Line " << i << ": This is test data for file copy demonstration.\n";
    }
    testFile.close();
    
    std::cout << "Test file created: test_source.txt" << std::endl << std::endl;
    
    // Simple copy
    std::cout << "--- Simple Copy ---" << std::endl;
    FileCopy::copyFile("test_source.txt", "test_destination.txt", true, true);
    
    std::cout << std::endl;
    
    // Copy with verification
    std::cout << "--- Copy with Verification ---" << std::endl;
    FileCopy::copyFileWithVerification("test_source.txt", "test_verified.txt", true);
    
    std::cout << std::endl;
    
    // Copy to subdirectory
    std::cout << "--- Copy to Subdirectory ---" << std::endl;
    FileCopy::copyFile("test_source.txt", "backup/files/test_backup.txt", true, true);
    
    std::cout << std::endl;
    
    // Move file
    std::cout << "--- Move File ---" << std::endl;
    FileCopy::moveFile("test_verified.txt", "moved_file.txt", true);
}

void interactiveFileCopy() {
    std::cout << "\n=== Interactive File Copy ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    while (true) {
        std::cout << "\n1. Copy file" << std::endl;
        std::cout << "2. Copy file with verification" << std::endl;
        std::cout << "3. Move file" << std::endl;
        std::cout << "4. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 4) break;
        
        std::string source, destination;
        
        std::cout << "Source file: ";
        std::getline(std::cin, source);
        
        std::cout << "Destination file: ";
        std::getline(std::cin, destination);
        
        switch (choice) {
            case 1:
                FileCopy::copyFile(source, destination, true, true);
                break;
                
            case 2:
                FileCopy::copyFileWithVerification(source, destination, true);
                break;
                
            case 3:
                FileCopy::moveFile(source, destination, true);
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
}

void runP2PChat() {
    std::cout << "\n=== Peer-to-Peer Chat ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Enter your username: ";
    std::string username;
    std::getline(std::cin, username);
    
    P2PChat chat(username);
    
    std::cout << "\n1. Start as server (wait for connection)" << std::endl;
    std::cout << "2. Connect to peer" << std::endl;
    std::cout << "Choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        std::cout << "Enter port to listen on (default 8888): ";
        std::string portStr;
        std::getline(std::cin, portStr);
        
        int port = portStr.empty() ? 8888 : std::stoi(portStr);
        
        if (chat.startAsServer(port)) {
            chat.chat();
        }
        
    } else if (choice == 2) {
        std::cout << "Enter peer IP address: ";
        std::string address;
        std::getline(std::cin, address);
        
        std::cout << "Enter peer port (default 8888): ";
        std::string portStr;
        std::getline(std::cin, portStr);
        
        int port = portStr.empty() ? 8888 : std::stoi(portStr);
        
        if (chat.connectToPeer(address, port)) {
            chat.chat();
        }
    }
}

void demonstrateP2PChat() {
    std::cout << "\n=== P2P Chat System Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "P2P Chat Features:" << std::endl;
    std::cout << "  ✓ Direct peer-to-peer communication" << std::endl;
    std::cout << "  ✓ Real-time message exchange" << std::endl;
    std::cout << "  ✓ Username identification" << std::endl;
    std::cout << "  ✓ Connection status notifications" << std::endl;
    std::cout << "  ✓ Graceful disconnect handling" << std::endl;
    std::cout << "  ✓ Multi-threaded message receiving" << std::endl;
    std::cout << std::endl;
    
    std::cout << "Usage Instructions:" << std::endl;
    std::cout << "  1. One user starts as server (listens on a port)" << std::endl;
    std::cout << "  2. Other user connects to server's IP and port" << std::endl;
    std::cout << "  3. Both users can exchange messages in real-time" << std::endl;
    std::cout << std::endl;
    
    std::cout << "Example:" << std::endl;
    std::cout << "  User A: ./program (choose 'Start as server', port 8888)" << std::endl;
    std::cout << "  User B: ./program (choose 'Connect to peer', IP: 192.168.1.100, port 8888)" << std::endl;
    std::cout << std::endl;
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main(int argc, char* argv[]) {
    std::cout << "=== P2P Chat & File Copy Utility ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Command-line mode
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "copy" && argc >= 4) {
            bool verify = (argc >= 5 && std::string(argv[4]) == "--verify");
            
            if (verify) {
                FileCopy::copyFileWithVerification(argv[2], argv[3], true);
            } else {
                FileCopy::copyFile(argv[2], argv[3], true, true);
            }
            return 0;
            
        } else if (mode == "move" && argc >= 4) {
            FileCopy::moveFile(argv[2], argv[3], true);
            return 0;
            
        } else if (mode == "chat-server" && argc >= 3) {
            std::string username = argv[2];
            int port = (argc >= 4) ? std::stoi(argv[3]) : 8888;
            
            P2PChat chat(username);
            if (chat.startAsServer(port)) {
                chat.chat();
            }
            return 0;
            
        } else if (mode == "chat-client" && argc >= 4) {
            std::string username = argv[2];
            std::string address = argv[3];
            int port = (argc >= 5) ? std::stoi(argv[4]) : 8888;
            
            P2PChat chat(username);
            if (chat.connectToPeer(address, port)) {
                chat.chat();
            }
            return 0;
        }
    }
    
    // Interactive mode
    while (true) {
        std::cout << "\n=== Main Menu ===" << std::endl;
        std::cout << "1. File Copy Demo" << std::endl;
        std::cout << "2. Interactive File Copy" << std::endl;
        std::cout << "3. P2P Chat Demo" << std::endl;
        std::cout << "4. Start P2P Chat" << std::endl;
        std::cout << "5. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 5) break;
        
        switch (choice) {
            case 1:
                demonstrateFileCopy();
                break;
                
            case 2:
                interactiveFileCopy();
                break;
                
            case 3:
                demonstrateP2PChat();
                break;
                
            case 4:
                runP2PChat();
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}