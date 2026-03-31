// ============================================
// MULTI-CLIENT CHAT SERVER
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <thread>
#include <mutex>
#include <cstring>
#include <chrono>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

// ============================================
// CLIENT INFO STRUCTURE
// ============================================

struct ClientInfo {
    SOCKET socket;
    std::string username;
    std::string address;
    int port;
    std::chrono::system_clock::time_point joinTime;
    int messageCount;
    
    ClientInfo() : socket(INVALID_SOCKET), port(0), messageCount(0) {}
    
    std::string getJoinTime() const {
        auto time = std::chrono::system_clock::to_time_t(joinTime);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
};

// ============================================
// CHAT SERVER CLASS
// ============================================

class ChatServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;
    
    std::vector<ClientInfo> clients;
    std::mutex clientsMutex;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "❌ WSAStartup failed" << std::endl;
            return false;
        }
        return true;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
    std::string getCurrentTime() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
    
    void broadcastMessage(const std::string& message, SOCKET excludeSocket = INVALID_SOCKET) {
        std::lock_guard<std::mutex> lock(clientsMutex);
        
        for (const auto& client : clients) {
            if (client.socket != excludeSocket) {
                send(client.socket, message.c_str(), message.length(), 0);
            }
        }
    }
    
    void handleClient(ClientInfo clientInfo) {
        char buffer[4096];
        
        // Request username
        std::string welcomeMsg = "Enter your username: ";
        send(clientInfo.socket, welcomeMsg.c_str(), welcomeMsg.length(), 0);
        
        int bytesReceived = recv(clientInfo.socket, buffer, sizeof(buffer) - 1, 0);
        if (bytesReceived <= 0) {
            closesocket(clientInfo.socket);
            return;
        }
        
        buffer[bytesReceived] = '\0';
        clientInfo.username = std::string(buffer);
        
        // Remove newline
        clientInfo.username.erase(clientInfo.username.find_last_not_of("\r\n") + 1);
        
        clientInfo.joinTime = std::chrono::system_clock::now();
        
        // Add to clients list
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clients.push_back(clientInfo);
        }
        
        // Announce join
        std::string joinMsg = "\n[" + getCurrentTime() + "] *** " + clientInfo.username + " joined the chat ***\n";
        std::cout << joinMsg;
        broadcastMessage(joinMsg, clientInfo.socket);
        
        // Send welcome message to new client
        std::string personalWelcome = "\n╔════════════════════════════════════════════════╗\n";
        personalWelcome += "║        Welcome to the Chat Server!            ║\n";
        personalWelcome += "╚════════════════════════════════════════════════╝\n";
        personalWelcome += "Type /help for commands\n\n";
        send(clientInfo.socket, personalWelcome.c_str(), personalWelcome.length(), 0);
        
        // Main message loop
        while (running) {
            bytesReceived = recv(clientInfo.socket, buffer, sizeof(buffer) - 1, 0);
            
            if (bytesReceived <= 0) {
                break;
            }
            
            buffer[bytesReceived] = '\0';
            std::string message(buffer);
            
            // Remove trailing newline
            message.erase(message.find_last_not_of("\r\n") + 1);
            
            if (message.empty()) continue;
            
            // Handle commands
            if (message[0] == '/') {
                handleCommand(clientInfo, message);
            } else {
                // Broadcast message
                clientInfo.messageCount++;
                
                std::string formattedMsg = "[" + getCurrentTime() + "] " + 
                                          clientInfo.username + ": " + message + "\n";
                
                std::cout << formattedMsg;
                broadcastMessage(formattedMsg);
            }
        }
        
        // Client disconnected
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clients.erase(
                std::remove_if(clients.begin(), clients.end(),
                    [&](const ClientInfo& c) { return c.socket == clientInfo.socket; }),
                clients.end()
            );
        }
        
        std::string leaveMsg = "\n[" + getCurrentTime() + "] *** " + clientInfo.username + " left the chat ***\n";
        std::cout << leaveMsg;
        broadcastMessage(leaveMsg);
        
        closesocket(clientInfo.socket);
    }
    
    void handleCommand(ClientInfo& clientInfo, const std::string& command) {
        std::string response;
        
        if (command == "/help") {
            response = "\n╔════════════════════════════════════════════════╗\n";
            response += "║              AVAILABLE COMMANDS                ║\n";
            response += "╚════════════════════════════════════════════════╝\n";
            response += "/help      - Show this help message\n";
            response += "/users     - List all connected users\n";
            response += "/stats     - Show your statistics\n";
            response += "/quit      - Leave the chat\n\n";
        } else if (command == "/users") {
            std::lock_guard<std::mutex> lock(clientsMutex);
            
            response = "\n╔════════════════════════════════════════════════╗\n";
            response += "║            CONNECTED USERS (" + std::to_string(clients.size()) + ")               ║\n";
            response += "╚════════════════════════════════════════════════╝\n";
            
            for (const auto& client : clients) {
                response += "  👤 " + client.username + " (joined at " + 
                           client.getJoinTime() + ")\n";
            }
            response += "\n";
        } else if (command == "/stats") {
            response = "\n╔════════════════════════════════════════════════╗\n";
            response += "║              YOUR STATISTICS                   ║\n";
            response += "╚════════════════════════════════════════════════╝\n";
            response += "  Username: " + clientInfo.username + "\n";
            response += "  Messages sent: " + std::to_string(clientInfo.messageCount) + "\n";
            response += "  Joined at: " + clientInfo.getJoinTime() + "\n\n";
        } else if (command == "/quit") {
            response = "Goodbye!\n";
            send(clientInfo.socket, response.c_str(), response.length(), 0);
            closesocket(clientInfo.socket);
            return;
        } else {
            response = "Unknown command. Type /help for available commands.\n";
        }
        
        send(clientInfo.socket, response.c_str(), response.length(), 0);
    }
    
public:
    ChatServer(int p) : serverSocket(INVALID_SOCKET), port(p), running(false) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~ChatServer() {
        stop();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool start() {
        std::cout << "\n🚀 Starting chat server on port " << port << "..." << std::endl;
        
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
            closesocket(serverSocket);
            return false;
        }
        
        if (listen(serverSocket, 10) == SOCKET_ERROR) {
            std::cerr << "❌ Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }
        
        running = true;
        std::cout << "✅ Chat server started successfully!" << std::endl;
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
            
            ClientInfo clientInfo;
            clientInfo.socket = clientSocket;
            
            char addrStr[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
            clientInfo.address = addrStr;
            clientInfo.port = ntohs(clientAddr.sin_port);
            
            std::cout << "\n🤝 New connection from " << clientInfo.address 
                      << ":" << clientInfo.port << std::endl;
            
            std::thread clientThread(&ChatServer::handleClient, this, clientInfo);
            clientThread.detach();
        }
    }
    
    void stop() {
        running = false;
        
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
        }
        
        std::lock_guard<std::mutex> lock(clientsMutex);
        for (auto& client : clients) {
            closesocket(client.socket);
        }
        clients.clear();
    }
    
    void printStatistics() {
        std::lock_guard<std::mutex> lock(clientsMutex);
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    SERVER STATISTICS                           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "👥 Connected clients: " << clients.size() << std::endl;
        
        int totalMessages = 0;
        for (const auto& client : clients) {
            totalMessages += client.messageCount;
        }
        
        std::cout << "💬 Total messages: " << totalMessages << std::endl;
        std::cout << std::endl;
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          MULTI-CLIENT CHAT SERVER              ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    int port = (argc > 1) ? std::atoi(argv[1]) : 8888;
    
    ChatServer server(port);
    
    if (!server.start()) {
        return 1;
    }
    
    // Start accepting connections in a separate thread
    std::thread acceptThread(&ChatServer::acceptConnections, &server);
    
    // Server command loop
    std::string command;
    while (true) {
        std::cout << "\nServer> ";
        std::getline(std::cin, command);
        
        if (command == "stats") {
            server.printStatistics();
        } else if (command == "quit" || command == "exit") {
            std::cout << "\n🛑 Shutting down server..." << std::endl;
            server.stop();
            break;
        } else if (command == "help") {
            std::cout << "\nServer commands:" << std::endl;
            std::cout << "  stats - Show server statistics" << std::endl;
            std::cout << "  quit  - Shutdown server" << std::endl;
        }
    }
    
    acceptThread.join();
    
    std::cout << "👋 Server stopped" << std::endl;
    return 0;
}
// ============================================
// CHAT CLIENT
// ============================================

#include <iostream>
#include <string>
#include <thread>
#include <cstring>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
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
// CHAT CLIENT CLASS
// ============================================

class ChatClient {
private:
    SOCKET clientSocket;
    std::string serverAddress;
    int serverPort;
    bool connected;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "❌ WSAStartup failed" << std::endl;
            return false;
        }
        return true;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
    void receiveMessages() {
        char buffer[4096];
        
        while (connected) {
            int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
            
            if (bytesReceived <= 0) {
                if (connected) {
                    std::cout << "\n❌ Disconnected from server" << std::endl;
                    connected = false;
                }
                break;
            }
            
            buffer[bytesReceived] = '\0';
            std::cout << buffer << std::flush;
        }
    }
    
public:
    ChatClient() : clientSocket(INVALID_SOCKET), serverPort(0), connected(false) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~ChatClient() {
        disconnect();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool connect(const std::string& address, int port) {
        serverAddress = address;
        serverPort = port;
        
        std::cout << "\n🔌 Connecting to " << address << ":" << port << "..." << std::endl;
        
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        struct hostent* host = gethostbyname(address.c_str());
        if (host == nullptr) {
            std::cerr << "❌ Failed to resolve hostname" << std::endl;
            closesocket(clientSocket);
            return false;
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        memcpy(&serverAddr.sin_addr, host->h_addr_list[0], host->h_length);
        
        if (::connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed" << std::endl;
            closesocket(clientSocket);
            return false;
        }
        
        connected = true;
        std::cout << "✅ Connected successfully!" << std::endl;
        
        return true;
    }
    
    void run() {
        // Start receive thread
        std::thread receiveThread(&ChatClient::receiveMessages, this);
        
        // Send messages
        std::string message;
        while (connected) {
            std::getline(std::cin, message);
            
            if (!connected) break;
            
            if (!message.empty()) {
                message += "\n";
                int bytesSent = send(clientSocket, message.c_str(), message.length(), 0);
                
                if (bytesSent == SOCKET_ERROR) {
                    std::cout << "❌ Failed to send message" << std::endl;
                    connected = false;
                    break;
                }
            }
        }
        
        receiveThread.join();
    }
    
    void disconnect() {
        connected = false;
        
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              CHAT CLIENT                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::string serverAddr = (argc > 1) ? argv[1] : "127.0.0.1";
    int serverPort = (argc > 2) ? std::atoi(argv[2]) : 8888;
    
    ChatClient client;
    
    if (client.connect(serverAddr, serverPort)) {
        client.run();
    }
    
    std::cout << "\n👋 Goodbye!" << std::endl;
    return 0;
}