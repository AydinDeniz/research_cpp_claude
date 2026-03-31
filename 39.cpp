// ============================================
// FTP-LIKE FILE TRANSFER SERVER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <thread>
#include <vector>
#include <sstream>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <direct.h>
    #pragma comment(lib, "ws2_32.lib")
    #define mkdir(path, mode) _mkdir(path)
#else
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <dirent.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

// ============================================
// FTP SERVER CLASS
// ============================================

class FTPServer {
private:
    SOCKET serverSocket;
    int port;
    std::string rootDirectory;
    bool running;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
    void handleClient(SOCKET clientSocket) {
        char buffer[4096];
        
        // Send welcome message
        std::string welcome = "220 FTP Server Ready\r\n";
        send(clientSocket, welcome.c_str(), welcome.length(), 0);
        
        while (running) {
            int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
            
            if (bytesReceived <= 0) {
                break;
            }
            
            buffer[bytesReceived] = '\0';
            std::string command(buffer);
            
            // Remove trailing newline
            command.erase(command.find_last_not_of("\r\n") + 1);
            
            std::cout << "📨 Command: " << command << std::endl;
            
            handleCommand(clientSocket, command);
        }
        
        closesocket(clientSocket);
    }
    
    void handleCommand(SOCKET clientSocket, const std::string& command) {
        std::istringstream iss(command);
        std::string cmd;
        iss >> cmd;
        
        if (cmd == "LIST") {
            handleList(clientSocket);
        } else if (cmd == "UPLOAD") {
            std::string filename;
            iss >> filename;
            handleUpload(clientSocket, filename);
        } else if (cmd == "DOWNLOAD") {
            std::string filename;
            iss >> filename;
            handleDownload(clientSocket, filename);
        } else if (cmd == "DELETE") {
            std::string filename;
            iss >> filename;
            handleDelete(clientSocket, filename);
        } else if (cmd == "QUIT") {
            std::string response = "221 Goodbye\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
            closesocket(clientSocket);
        } else {
            std::string response = "500 Unknown command\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
        }
    }
    
    void handleList(SOCKET clientSocket) {
        std::string fileList;
        
#ifdef _WIN32
        WIN32_FIND_DATAA findData;
        HANDLE hFind = FindFirstFileA((rootDirectory + "\\*").c_str(), &findData);
        
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (strcmp(findData.cFileName, ".") != 0 && strcmp(findData.cFileName, "..") != 0) {
                    fileList += findData.cFileName;
                    fileList += " (";
                    fileList += std::to_string(findData.nFileSizeLow);
                    fileList += " bytes)\r\n";
                }
            } while (FindNextFileA(hFind, &findData));
            FindClose(hFind);
        }
#else
        DIR* dir = opendir(rootDirectory.c_str());
        if (dir) {
            struct dirent* entry;
            while ((entry = readdir(dir)) != nullptr) {
                if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0) {
                    std::string fullPath = rootDirectory + "/" + entry->d_name;
                    struct stat st;
                    if (stat(fullPath.c_str(), &st) == 0) {
                        fileList += entry->d_name;
                        fileList += " (";
                        fileList += std::to_string(st.st_size);
                        fileList += " bytes)\r\n";
                    }
                }
            }
            closedir(dir);
        }
#endif
        
        if (fileList.empty()) {
            fileList = "(empty directory)\r\n";
        }
        
        std::string response = "150 File list:\r\n" + fileList + "226 Transfer complete\r\n";
        send(clientSocket, response.c_str(), response.length(), 0);
        
        std::cout << "📋 Sent file list" << std::endl;
    }
    
    void handleUpload(SOCKET clientSocket, const std::string& filename) {
        std::string filepath = rootDirectory + "/" + filename;
        
        std::cout << "📥 Receiving file: " << filename << std::endl;
        
        // Send ready signal
        std::string response = "150 Ready to receive\r\n";
        send(clientSocket, response.c_str(), response.length(), 0);
        
        // Receive file size first
        char sizeBuffer[32];
        recv(clientSocket, sizeBuffer, sizeof(sizeBuffer) - 1, 0);
        long fileSize = std::stol(sizeBuffer);
        
        std::cout << "📊 File size: " << fileSize << " bytes" << std::endl;
        
        // Receive file data
        std::ofstream file(filepath, std::ios::binary);
        if (!file.is_open()) {
            response = "550 Failed to create file\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
            return;
        }
        
        char buffer[4096];
        long totalReceived = 0;
        
        while (totalReceived < fileSize) {
            int bytesToReceive = std::min((long)sizeof(buffer), fileSize - totalReceived);
            int bytesReceived = recv(clientSocket, buffer, bytesToReceive, 0);
            
            if (bytesReceived <= 0) break;
            
            file.write(buffer, bytesReceived);
            totalReceived += bytesReceived;
            
            // Progress
            int progress = (totalReceived * 100) / fileSize;
            std::cout << "\r📥 Progress: " << progress << "%" << std::flush;
        }
        
        file.close();
        std::cout << std::endl;
        
        response = "226 Transfer complete\r\n";
        send(clientSocket, response.c_str(), response.length(), 0);
        
        std::cout << "✅ Upload complete: " << filename << std::endl;
    }
    
    void handleDownload(SOCKET clientSocket, const std::string& filename) {
        std::string filepath = rootDirectory + "/" + filename;
        
        std::cout << "📤 Sending file: " << filename << std::endl;
        
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::string response = "550 File not found\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
            return;
        }
        
        long fileSize = file.tellg();
        file.seekg(0, std::ios::beg);
        
        std::cout << "📊 File size: " << fileSize << " bytes" << std::endl;
        
        // Send file size
        std::string sizeStr = std::to_string(fileSize) + "\n";
        send(clientSocket, sizeStr.c_str(), sizeStr.length(), 0);
        
        // Send file data
        char buffer[4096];
        long totalSent = 0;
        
        while (!file.eof() && totalSent < fileSize) {
            file.read(buffer, sizeof(buffer));
            int bytesRead = file.gcount();
            
            int bytesSent = send(clientSocket, buffer, bytesRead, 0);
            if (bytesSent <= 0) break;
            
            totalSent += bytesSent;
            
            // Progress
            int progress = (totalSent * 100) / fileSize;
            std::cout << "\r📤 Progress: " << progress << "%" << std::flush;
        }
        
        file.close();
        std::cout << std::endl;
        
        std::string response = "226 Transfer complete\r\n";
        send(clientSocket, response.c_str(), response.length(), 0);
        
        std::cout << "✅ Download complete: " << filename << std::endl;
    }
    
    void handleDelete(SOCKET clientSocket, const std::string& filename) {
        std::string filepath = rootDirectory + "/" + filename;
        
        if (remove(filepath.c_str()) == 0) {
            std::string response = "250 File deleted\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
            std::cout << "🗑️  Deleted: " << filename << std::endl;
        } else {
            std::string response = "550 Delete failed\r\n";
            send(clientSocket, response.c_str(), response.length(), 0);
        }
    }
    
public:
    FTPServer(int p, const std::string& dir) 
        : serverSocket(INVALID_SOCKET), port(p), rootDirectory(dir), running(false) {
#ifdef _WIN32
        initializeWinsock();
#endif
        // Create directory if it doesn't exist
        mkdir(rootDirectory.c_str(), 0755);
    }
    
    ~FTPServer() {
        stop();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool start() {
        std::cout << "🚀 Starting FTP server on port " << port << std::endl;
        std::cout << "📁 Root directory: " << rootDirectory << std::endl;
        
        serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        int reuse = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Bind failed" << std::endl;
            return false;
        }
        
        if (listen(serverSocket, 5) == SOCKET_ERROR) {
            std::cerr << "❌ Listen failed" << std::endl;
            return false;
        }
        
        running = true;
        std::cout << "✅ FTP server started!" << std::endl;
        std::cout << "👂 Waiting for connections..." << std::endl;
        std::cout << "\n" << std::string(80, '═') << std::endl;
        
        return true;
    }
    
    void acceptConnections() {
        while (running) {
            struct sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientLen);
            
            if (clientSocket == INVALID_SOCKET) {
                if (running) {
                    std::cerr << "❌ Accept failed" << std::endl;
                }
                continue;
            }
            
            char addrStr[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
            
            std::cout << "\n🤝 Client connected: " << addrStr << std::endl;
            
            std::thread clientThread(&FTPServer::handleClient, this, clientSocket);
            clientThread.detach();
        }
    }
    
    void stop() {
        running = false;
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          FTP-LIKE FILE TRANSFER SERVER         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    int port = (argc > 1) ? std::atoi(argv[1]) : 2121;
    std::string rootDir = (argc > 2) ? argv[2] : "./ftp_root";
    
    FTPServer server(port, rootDir);
    
    if (!server.start()) {
        return 1;
    }
    
    std::thread acceptThread(&FTPServer::acceptConnections, &server);
    
    std::cout << "\nType 'quit' to stop server" << std::endl;
    
    std::string command;
    while (std::getline(std::cin, command)) {
        if (command == "quit" || command == "exit") {
            break;
        }
    }
    
    std::cout << "\n🛑 Stopping server..." << std::endl;
    server.stop();
    acceptThread.join();
    
    std::cout << "✅ Server stopped" << std::endl;
    return 0;
}
// ============================================
// FTP-LIKE FILE TRANSFER CLIENT
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <sstream>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

// ============================================
// FTP CLIENT CLASS
// ============================================

class FTPClient {
private:
    SOCKET clientSocket;
    std::string serverAddress;
    int serverPort;
    bool connected;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
    std::string receiveResponse() {
        char buffer[4096];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            return std::string(buffer);
        }
        
        return "";
    }
    
public:
    FTPClient() : clientSocket(INVALID_SOCKET), serverPort(0), connected(false) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~FTPClient() {
        disconnect();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool connect(const std::string& address, int port) {
        serverAddress = address;
        serverPort = port;
        
        std::cout << "🔌 Connecting to " << address << ":" << port << "..." << std::endl;
        
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        struct hostent* host = gethostbyname(address.c_str());
        if (!host) {
            std::cerr << "❌ Failed to resolve host" << std::endl;
            return false;
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        memcpy(&serverAddr.sin_addr, host->h_addr, host->h_length);
        
        if (::connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed" << std::endl;
            return false;
        }
        
        connected = true;
        
        // Receive welcome message
        std::string welcome = receiveResponse();
        std::cout << welcome;
        
        std::cout << "✅ Connected!" << std::endl;
        return true;
    }
    
    void listFiles() {
        std::string command = "LIST\r\n";
        send(clientSocket, command.c_str(), command.length(), 0);
        
        std::string response = receiveResponse();
        std::cout << "\n📋 Files on server:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        std::cout << response;
        std::cout << std::string(70, '─') << std::endl;
    }
    
    void uploadFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "❌ Cannot open file: " << filename << std::endl;
            return;
        }
        
        long fileSize = file.tellg();
        file.seekg(0, std::ios::beg);
        
        std::cout << "\n📤 Uploading: " << filename << " (" << fileSize << " bytes)" << std::endl;
        
        // Send upload command
        std::string command = "UPLOAD " + filename + "\r\n";
        send(clientSocket, command.c_str(), command.length(), 0);
        
        // Wait for ready signal
        std::string response = receiveResponse();
        std::cout << response;
        
        // Send file size
        std::string sizeStr = std::to_string(fileSize) + "\n";
        send(clientSocket, sizeStr.c_str(), sizeStr.length(), 0);
        
        // Send file data
        char buffer[4096];
        long totalSent = 0;
        
        while (!file.eof() && totalSent < fileSize) {
            file.read(buffer, sizeof(buffer));
            int bytesRead = file.gcount();
            
            int bytesSent = send(clientSocket, buffer, bytesRead, 0);
            if (bytesSent <= 0) break;
            
            totalSent += bytesSent;
            
            int progress = (totalSent * 100) / fileSize;
            std::cout << "\r📤 Progress: " << progress << "%" << std::flush;
        }
        
        file.close();
        std::cout << std::endl;
        
        // Receive completion message
        response = receiveResponse();
        std::cout << response;
        
        std::cout << "✅ Upload complete!" << std::endl;
    }
    
    void downloadFile(const std::string& filename) {
        std::cout << "\n📥 Downloading: " << filename << std::endl;
        
        // Send download command
        std::string command = "DOWNLOAD " + filename + "\r\n";
        send(clientSocket, command.c_str(), command.length(), 0);
        
        // Receive file size
        char sizeBuffer[32];
        int bytesReceived = recv(clientSocket, sizeBuffer, sizeof(sizeBuffer) - 1, 0);
        
        if (bytesReceived <= 0) {
            std::cerr << "❌ Download failed" << std::endl;
            return;
        }
        
        sizeBuffer[bytesReceived] = '\0';
        long fileSize = std::stol(sizeBuffer);
        
        std::cout << "📊 File size: " << fileSize << " bytes" << std::endl;
        
        // Receive file data
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "❌ Cannot create file" << std::endl;
            return;
        }
        
        char buffer[4096];
        long totalReceived = 0;
        
        while (totalReceived < fileSize) {
            int bytesToReceive = std::min((long)sizeof(buffer), fileSize - totalReceived);
            bytesReceived = recv(clientSocket, buffer, bytesToReceive, 0);
            
            if (bytesReceived <= 0) break;
            
            file.write(buffer, bytesReceived);
            totalReceived += bytesReceived;
            
            int progress = (totalReceived * 100) / fileSize;
            std::cout << "\r📥 Progress: " << progress << "%" << std::flush;
        }
        
        file.close();
        std::cout << std::endl;
        
        // Receive completion message
        std::string response = receiveResponse();
        std::cout << response;
        
        std::cout << "✅ Download complete!" << std::endl;
    }
    
    void deleteFile(const std::string& filename) {
        std::string command = "DELETE " + filename + "\r\n";
        send(clientSocket, command.c_str(), command.length(), 0);
        
        std::string response = receiveResponse();
        std::cout << response;
    }
    
    void disconnect() {
        if (connected) {
            std::string command = "QUIT\r\n";
            send(clientSocket, command.c_str(), command.length(), 0);
            
            connected = false;
        }
        
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
        }
    }
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              FTP CLIENT MENU                   ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\nCommands:" << std::endl;
        std::cout << "  list              - List files on server" << std::endl;
        std::cout << "  upload <file>     - Upload file to server" << std::endl;
        std::cout << "  download <file>   - Download file from server" << std::endl;
        std::cout << "  delete <file>     - Delete file on server" << std::endl;
        std::cout << "  quit              - Disconnect and exit" << std::endl;
        
        std::string command;
        while (connected) {
            std::cout << "\nftp> ";
            std::getline(std::cin, command);
            
            if (command.empty()) continue;
            
            std::istringstream iss(command);
            std::string cmd;
            iss >> cmd;
            
            if (cmd == "list") {
                listFiles();
            } else if (cmd == "upload") {
                std::string filename;
                iss >> filename;
                if (!filename.empty()) {
                    uploadFile(filename);
                } else {
                    std::cout << "Usage: upload <filename>" << std::endl;
                }
            } else if (cmd == "download") {
                std::string filename;
                iss >> filename;
                if (!filename.empty()) {
                    downloadFile(filename);
                } else {
                    std::cout << "Usage: download <filename>" << std::endl;
                }
            } else if (cmd == "delete") {
                std::string filename;
                iss >> filename;
                if (!filename.empty()) {
                    deleteFile(filename);
                } else {
                    std::cout << "Usage: delete <filename>" << std::endl;
                }
            } else if (cmd == "quit" || cmd == "exit") {
                disconnect();
                break;
            } else {
                std::cout << "Unknown command. Type 'help' for available commands." << std::endl;
            }
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          FTP-LIKE FILE TRANSFER CLIENT         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::string serverAddr = (argc > 1) ? argv[1] : "127.0.0.1";
    int serverPort = (argc > 2) ? std::atoi(argv[2]) : 2121;
    
    FTPClient client;
    
    if (client.connect(serverAddr, serverPort)) {
        client.run();
    }
    
    std::cout << "\n👋 Goodbye!" << std::endl;
    return 0;
}