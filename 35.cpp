// ============================================
// UDP SERVER WITH MULTIPLE CLIENTS
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <map>
#include <vector>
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
    std::string address;
    int port;
    int messageCount;
    std::chrono::system_clock::time_point lastSeen;
    std::vector<std::string> messages;
    
    ClientInfo() : port(0), messageCount(0) {}
    
    std::string getIdentifier() const {
        return address + ":" + std::to_string(port);
    }
    
    std::string getLastSeenTime() const {
        auto time = std::chrono::system_clock::to_time_t(lastSeen);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
};

// ============================================
// UDP SERVER CLASS
// ============================================

class UDPServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;
    
    std::map<std::string, ClientInfo> clients;
    size_t totalMessages;
    size_t totalBytes;
    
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
    
    std::string getErrorMessage() {
#ifdef _WIN32
        int error = WSAGetLastError();
        char buffer[256];
        FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                      NULL, error, 0, buffer, sizeof(buffer), NULL);
        return std::string(buffer);
#else
        return std::string(strerror(errno));
#endif
    }
    
    std::string getCurrentTime() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%H:%M:%S", localtime(&time));
        
        std::ostringstream oss;
        oss << buffer << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
public:
    UDPServer(int p) : serverSocket(INVALID_SOCKET), port(p), running(false),
                       totalMessages(0), totalBytes(0) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~UDPServer() {
        stop();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool start() {
        std::cout << "\n🚀 Starting UDP server on port " << port << "..." << std::endl;
        
        // Create socket
        serverSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket: " << getErrorMessage() << std::endl;
            return false;
        }
        
        // Enable address reuse
        int reuse = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));
        
        // Bind socket
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Bind failed: " << getErrorMessage() << std::endl;
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
            return false;
        }
        
        running = true;
        std::cout << "✅ UDP server started successfully!" << std::endl;
        std::cout << "👂 Listening for datagrams..." << std::endl;
        std::cout << "\n" << std::string(80, '═') << std::endl;
        
        return true;
    }
    
    void receiveMessages() {
        char buffer[4096];
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        
        while (running) {
            memset(buffer, 0, sizeof(buffer));
            
            int bytesReceived = recvfrom(serverSocket, buffer, sizeof(buffer) - 1, 0,
                                        (struct sockaddr*)&clientAddr, &clientLen);
            
            if (bytesReceived == SOCKET_ERROR) {
                if (running) {
                    std::cerr << "❌ Receive error: " << getErrorMessage() << std::endl;
                }
                continue;
            }
            
            if (bytesReceived > 0) {
                buffer[bytesReceived] = '\0';
                
                // Get client address
                char addrStr[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
                int clientPort = ntohs(clientAddr.sin_port);
                
                // Update client info
                std::string clientId = std::string(addrStr) + ":" + std::to_string(clientPort);
                
                ClientInfo& client = clients[clientId];
                if (client.messageCount == 0) {
                    // New client
                    client.address = addrStr;
                    client.port = clientPort;
                    std::cout << "\n🆕 New client: " << clientId << std::endl;
                }
                
                client.messageCount++;
                client.lastSeen = std::chrono::system_clock::now();
                client.messages.push_back(buffer);
                
                totalMessages++;
                totalBytes += bytesReceived;
                
                // Print message
                std::cout << "\n[" << getCurrentTime() << "] ";
                std::cout << "📨 From " << clientId << " (" << bytesReceived << " bytes)" << std::endl;
                std::cout << "   Message #" << client.messageCount << ": " << buffer << std::endl;
                std::cout << std::string(80, '─') << std::endl;
                
                // Send acknowledgment
                std::string ack = "ACK: Received " + std::to_string(bytesReceived) + " bytes";
                sendto(serverSocket, ack.c_str(), ack.length(), 0,
                      (struct sockaddr*)&clientAddr, clientLen);
            }
        }
    }
    
    void stop() {
        running = false;
        
        if (serverSocket != INVALID_SOCKET) {
            std::cout << "\n🛑 Stopping UDP server..." << std::endl;
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
            std::cout << "✅ Server stopped" << std::endl;
        }
    }
    
    void printStatistics() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    SERVER STATISTICS                           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📊 Total clients: " << clients.size() << std::endl;
        std::cout << "📨 Total messages: " << totalMessages << std::endl;
        std::cout << "💾 Total bytes received: " << totalBytes << " bytes" << std::endl;
        
        if (totalMessages > 0) {
            std::cout << "📏 Average message size: " << (totalBytes / totalMessages) << " bytes" << std::endl;
        }
        
        std::cout << std::endl;
    }
    
    void printClients() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    CONNECTED CLIENTS                           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (clients.empty()) {
            std::cout << "No clients connected yet." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(25) << "Client Address"
                  << std::setw(15) << "Messages"
                  << std::setw(15) << "Last Seen" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        for (const auto& pair : clients) {
            const ClientInfo& client = pair.second;
            std::cout << std::left << std::setw(25) << client.getIdentifier()
                      << std::setw(15) << client.messageCount
                      << std::setw(15) << client.getLastSeenTime() << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
    void printClientMessages(const std::string& clientId) {
        auto it = clients.find(clientId);
        
        if (it == clients.end()) {
            std::cout << "❌ Client not found: " << clientId << std::endl;
            return;
        }
        
        const ClientInfo& client = it->second;
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║  Messages from " << std::left << std::setw(48) << clientId << "║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        for (size_t i = 0; i < client.messages.size(); i++) {
            std::cout << "[" << (i + 1) << "] " << client.messages[i] << std::endl;
        }
        
        std::cout << "\nTotal: " << client.messages.size() << " message(s)" << std::endl;
    }
    
    bool isRunning() const {
        return running;
    }
};

// ============================================
// UDP CLIENT (FOR TESTING)
// ============================================

class UDPClient {
private:
    SOCKET clientSocket;
    std::string serverAddress;
    int serverPort;
    
public:
    UDPClient(const std::string& addr, int port) 
        : clientSocket(INVALID_SOCKET), serverAddress(addr), serverPort(port) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~UDPClient() {
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
        }
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool initialize() {
        clientSocket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        std::cout << "✅ UDP client initialized" << std::endl;
        return true;
    }
    
    bool sendMessage(const std::string& message) {
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        inet_pton(AF_INET, serverAddress.c_str(), &serverAddr.sin_addr);
        
        int bytesSent = sendto(clientSocket, message.c_str(), message.length(), 0,
                              (struct sockaddr*)&serverAddr, sizeof(serverAddr));
        
        if (bytesSent == SOCKET_ERROR) {
            std::cerr << "❌ Send failed" << std::endl;
            return false;
        }
        
        std::cout << "📤 Sent: " << message << " (" << bytesSent << " bytes)" << std::endl;
        
        // Wait for acknowledgment
        char buffer[1024];
        struct sockaddr_in fromAddr;
        socklen_t fromLen = sizeof(fromAddr);
        
        int bytesReceived = recvfrom(clientSocket, buffer, sizeof(buffer) - 1, 0,
                                    (struct sockaddr*)&fromAddr, &fromLen);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::cout << "📥 ACK: " << buffer << std::endl;
        }
        
        return true;
    }
};

// ============================================
// INTERACTIVE SERVER INTERFACE
// ============================================

class InteractiveUDPServer {
private:
    UDPServer server;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          UDP SERVER MENU                       ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. View statistics" << std::endl;
        std::cout << "  2. List clients" << std::endl;
        std::cout << "  3. View client messages" << std::endl;
        std::cout << "  4. Stop server" << std::endl;
        std::cout << "\nServer is running in background. Enter choice (or wait for messages): ";
    }
    
public:
    InteractiveUDPServer(int port) : server(port) {}
    
    void run() {
        if (!server.start()) {
            return;
        }
        
        // Note: In a real application, you'd run receiveMessages() in a separate thread
        std::cout << "\n💡 In this demo, the server will block waiting for messages." << std::endl;
        std::cout << "💡 Use the UDP client program to send messages." << std::endl;
        std::cout << "💡 Press Ctrl+C to stop the server." << std::endl;
        
        server.receiveMessages();
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║        UDP SERVER WITH MULTIPLE CLIENTS        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "--client") {
        // Client mode
        std::string serverAddr = (argc > 2) ? argv[2] : "127.0.0.1";
        int serverPort = (argc > 3) ? std::atoi(argv[3]) : 8888;
        
        UDPClient client(serverAddr, serverPort);
        
        if (!client.initialize()) {
            return 1;
        }
        
        std::cout << "\n📝 Enter messages to send (or 'quit' to exit):" << std::endl;
        
        std::string message;
        while (true) {
            std::cout << "\n>> ";
            std::getline(std::cin, message);
            
            if (message == "quit") {
                break;
            }
            
            if (!message.empty()) {
                client.sendMessage(message);
            }
        }
        
        std::cout << "\n👋 Goodbye!" << std::endl;
        
    } else {
        // Server mode
        int port = (argc > 1) ? std::atoi(argv[1]) : 8888;
        
        InteractiveUDPServer server(port);
        server.run();
    }
    
    std::cout << "\n";
    return 0;
}