// ============================================
// SERVER CODE (tcp_server.cpp)
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <thread>
#include <atomic>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <netinet/in.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

class TCPServer {
private:
    SOCKET serverSocket;
    SOCKET clientSocket;
    int port;
    std::atomic<bool> running;
    
    void initializeWinsock() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            std::cerr << "WSAStartup failed" << std::endl;
            exit(1);
        }
#endif
    }
    
    void cleanupWinsock() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
public:
    TCPServer(int port = 8080) : port(port), running(false), 
                                  serverSocket(INVALID_SOCKET), 
                                  clientSocket(INVALID_SOCKET) {
        initializeWinsock();
    }
    
    ~TCPServer() {
        stop();
        cleanupWinsock();
    }
    
    bool start() {
        // Create socket
        serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "Socket creation failed" << std::endl;
            return false;
        }
        
        // Set socket options to reuse address
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, 
                   reinterpret_cast<const char*>(&opt), sizeof(opt));
        
        // Bind socket
        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(serverSocket, reinterpret_cast<sockaddr*>(&serverAddr), 
                 sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Bind failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }
        
        // Listen for connections
        if (listen(serverSocket, 1) == SOCKET_ERROR) {
            std::cerr << "Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }
        
        std::cout << "Server started on port " << port << std::endl;
        std::cout << "Waiting for client connection..." << std::endl;
        
        // Accept client connection
        sockaddr_in clientAddr;
        socklen_t clientAddrLen = sizeof(clientAddr);
        clientSocket = accept(serverSocket, 
                             reinterpret_cast<sockaddr*>(&clientAddr), 
                             &clientAddrLen);
        
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Accept failed" << std::endl;
            return false;
        }
        
        char clientIP[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, clientIP, INET_ADDRSTRLEN);
        std::cout << "Client connected from " << clientIP << ":" 
                  << ntohs(clientAddr.sin_port) << std::endl;
        
        running = true;
        return true;
    }
    
    void stop() {
        running = false;
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
        }
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
        }
    }
    
    bool sendMessage(const std::string& message) {
        if (clientSocket == INVALID_SOCKET) {
            return false;
        }
        
        int result = send(clientSocket, message.c_str(), 
                         static_cast<int>(message.length()), 0);
        return result != SOCKET_ERROR;
    }
    
    std::string receiveMessage() {
        if (clientSocket == INVALID_SOCKET) {
            return "";
        }
        
        char buffer[4096];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            return std::string(buffer);
        } else if (bytesReceived == 0) {
            std::cout << "\nClient disconnected" << std::endl;
            running = false;
        }
        
        return "";
    }
    
    void receiveLoop() {
        while (running) {
            std::string message = receiveMessage();
            if (!message.empty()) {
                std::cout << "Client: " << message << std::endl;
            }
        }
    }
    
    void sendLoop() {
        std::string message;
        while (running) {
            std::cout << "Server: ";
            std::getline(std::cin, message);
            
            if (message == "/quit") {
                running = false;
                break;
            }
            
            if (!sendMessage(message)) {
                std::cerr << "Failed to send message" << std::endl;
                running = false;
                break;
            }
        }
    }
    
    void run() {
        if (!start()) {
            return;
        }
        
        std::cout << "\n=== Chat Started ===" << std::endl;
        std::cout << "Type your messages (type /quit to exit)\n" << std::endl;
        
        // Start receive thread
        std::thread receiveThread(&TCPServer::receiveLoop, this);
        
        // Send messages in main thread
        sendLoop();
        
        // Wait for receive thread to finish
        if (receiveThread.joinable()) {
            receiveThread.join();
        }
        
        std::cout << "\n=== Server Stopped ===" << std::endl;
    }
};

int main(int argc, char* argv[]) {
    int port = 8080;
    
    if (argc > 1) {
        port = std::atoi(argv[1]);
    }
    
    std::cout << "=== TCP Server ===" << std::endl;
    
    TCPServer server(port);
    server.run();
    
    return 0;
}