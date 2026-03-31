// ============================================
// TCP CLIENT WITH USER INPUT
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <vector>
#include <sstream>
#include <chrono>
#include <iomanip>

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
    #include <netdb.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

// ============================================
// TCP CLIENT CLASS
// ============================================

class TCPClient {
private:
    SOCKET clientSocket;
    std::string serverAddress;
    int serverPort;
    bool connected;
    
    std::vector<std::string> messageHistory;
    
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
    
public:
    TCPClient() : clientSocket(INVALID_SOCKET), serverPort(0), connected(false) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~TCPClient() {
        disconnect();
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    // Connect to server
    bool connect(const std::string& address, int port) {
        serverAddress = address;
        serverPort = port;
        
        std::cout << "\n🔌 Connecting to " << address << ":" << port << "..." << std::endl;
        
        // Create socket
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket: " << getErrorMessage() << std::endl;
            return false;
        }
        
        // Resolve hostname
        struct hostent* host = gethostbyname(address.c_str());
        if (host == nullptr) {
            std::cerr << "❌ Failed to resolve hostname: " << address << std::endl;
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
            return false;
        }
        
        // Setup server address structure
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        memcpy(&serverAddr.sin_addr, host->h_addr_list[0], host->h_length);
        
        // Connect to server
        if (::connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed: " << getErrorMessage() << std::endl;
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
            return false;
        }
        
        connected = true;
        std::cout << "✅ Connected successfully!" << std::endl;
        
        return true;
    }
    
    // Disconnect from server
    void disconnect() {
        if (clientSocket != INVALID_SOCKET) {
            std::cout << "\n🔌 Disconnecting..." << std::endl;
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
            connected = false;
            std::cout << "✅ Disconnected" << std::endl;
        }
    }
    
    // Send message
    bool sendMessage(const std::string& message) {
        if (!connected) {
            std::cerr << "❌ Not connected to server" << std::endl;
            return false;
        }
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        int bytesSent = send(clientSocket, message.c_str(), message.length(), 0);
        
        if (bytesSent == SOCKET_ERROR) {
            std::cerr << "❌ Send failed: " << getErrorMessage() << std::endl;
            connected = false;
            return false;
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> elapsed = endTime - startTime;
        
        messageHistory.push_back(message);
        
        std::cout << "📤 Sent " << bytesSent << " bytes in " 
                  << std::fixed << std::setprecision(2) << elapsed.count() << " ms" << std::endl;
        
        return true;
    }
    
    // Receive message
    std::string receiveMessage(int bufferSize = 4096) {
        if (!connected) {
            std::cerr << "❌ Not connected to server" << std::endl;
            return "";
        }
        
        std::vector<char> buffer(bufferSize);
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        int bytesReceived = recv(clientSocket, buffer.data(), bufferSize - 1, 0);
        
        if (bytesReceived == SOCKET_ERROR) {
            std::cerr << "❌ Receive failed: " << getErrorMessage() << std::endl;
            connected = false;
            return "";
        }
        
        if (bytesReceived == 0) {
            std::cout << "🔌 Server closed connection" << std::endl;
            connected = false;
            return "";
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> elapsed = endTime - startTime;
        
        buffer[bytesReceived] = '\0';
        
        std::cout << "📥 Received " << bytesReceived << " bytes in " 
                  << std::fixed << std::setprecision(2) << elapsed.count() << " ms" << std::endl;
        
        return std::string(buffer.data());
    }
    
    // Send and receive
    std::string sendAndReceive(const std::string& message) {
        if (sendMessage(message)) {
            return receiveMessage();
        }
        return "";
    }
    
    // Check if connected
    bool isConnected() const {
        return connected;
    }
    
    // Get connection info
    void printConnectionInfo() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║         CONNECTION INFORMATION                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "🌐 Server: " << serverAddress << ":" << serverPort << std::endl;
        std::cout << "🔌 Status: " << (connected ? "✅ Connected" : "❌ Disconnected") << std::endl;
        std::cout << "📊 Messages sent: " << messageHistory.size() << std::endl;
        std::cout << std::endl;
    }
    
    // Print message history
    void printHistory() {
        std::cout << "\n📜 Message History:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        if (messageHistory.empty()) {
            std::cout << "  (empty)" << std::endl;
        } else {
            for (size_t i = 0; i < messageHistory.size(); i++) {
                std::cout << "  [" << (i + 1) << "] " << messageHistory[i] << std::endl;
            }
        }
        
        std::cout << std::string(70, '─') << std::endl;
    }
};

// ============================================
// INTERACTIVE TCP CLIENT
// ============================================

class InteractiveTCPClient {
private:
    TCPClient client;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║            TCP CLIENT MENU                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Connect to server" << std::endl;
        std::cout << "  2. Send message" << std::endl;
        std::cout << "  3. Send and receive" << std::endl;
        std::cout << "  4. Receive message" << std::endl;
        std::cout << "  5. View connection info" << std::endl;
        std::cout << "  6. View message history" << std::endl;
        std::cout << "  7. Disconnect" << std::endl;
        std::cout << "  8. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void handleConnect() {
        std::string address;
        int port;
        
        std::cout << "\n🌐 Enter server address (e.g., localhost, 127.0.0.1): ";
        std::getline(std::cin, address);
        
        std::cout << "🔌 Enter port number: ";
        std::cin >> port;
        std::cin.ignore();
        
        if (port < 1 || port > 65535) {
            std::cout << "❌ Invalid port number (1-65535)" << std::endl;
            return;
        }
        
        client.connect(address, port);
    }
    
    void handleSendMessage() {
        if (!client.isConnected()) {
            std::cout << "❌ Not connected. Please connect first." << std::endl;
            return;
        }
        
        std::cout << "\n📝 Enter message to send: ";
        std::string message;
        std::getline(std::cin, message);
        
        if (message.empty()) {
            std::cout << "❌ Empty message" << std::endl;
            return;
        }
        
        client.sendMessage(message);
    }
    
    void handleSendAndReceive() {
        if (!client.isConnected()) {
            std::cout << "❌ Not connected. Please connect first." << std::endl;
            return;
        }
        
        std::cout << "\n📝 Enter message to send: ";
        std::string message;
        std::getline(std::cin, message);
        
        if (message.empty()) {
            std::cout << "❌ Empty message" << std::endl;
            return;
        }
        
        std::string response = client.sendAndReceive(message);
        
        if (!response.empty()) {
            std::cout << "\n📨 Server response:" << std::endl;
            std::cout << std::string(70, '─') << std::endl;
            std::cout << response << std::endl;
            std::cout << std::string(70, '─') << std::endl;
        }
    }
    
    void handleReceive() {
        if (!client.isConnected()) {
            std::cout << "❌ Not connected. Please connect first." << std::endl;
            return;
        }
        
        std::string response = client.receiveMessage();
        
        if (!response.empty()) {
            std::cout << "\n📨 Received message:" << std::endl;
            std::cout << std::string(70, '─') << std::endl;
            std::cout << response << std::endl;
            std::cout << std::string(70, '─') << std::endl;
        }
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║        INTERACTIVE TCP CLIENT                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    handleConnect();
                    break;
                
                case 2:
                    handleSendMessage();
                    break;
                
                case 3:
                    handleSendAndReceive();
                    break;
                
                case 4:
                    handleReceive();
                    break;
                
                case 5:
                    client.printConnectionInfo();
                    break;
                
                case 6:
                    client.printHistory();
                    break;
                
                case 7:
                    client.disconnect();
                    break;
                
                case 8:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice" << std::endl;
            }
        }
    }
};

// ============================================
// SIMPLE ECHO SERVER (FOR TESTING)
// ============================================

class SimpleEchoServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;
    
public:
    SimpleEchoServer(int p) : serverSocket(INVALID_SOCKET), port(p), running(false) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~SimpleEchoServer() {
        stop();
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool start() {
        serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create server socket" << std::endl;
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
        
        if (listen(serverSocket, 5) == SOCKET_ERROR) {
            std::cerr << "❌ Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }
        
        running = true;
        std::cout << "✅ Echo server started on port " << port << std::endl;
        std::cout << "👂 Waiting for connections..." << std::endl;
        
        return true;
    }
    
    void handleClient() {
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        
        SOCKET clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientLen);
        
        if (clientSocket == INVALID_SOCKET) {
            return;
        }
        
        char addrStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
        
        std::cout << "\n🤝 Client connected from " << addrStr << std::endl;
        
        char buffer[4096];
        while (true) {
            int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
            
            if (bytesReceived <= 0) {
                break;
            }
            
            buffer[bytesReceived] = '\0';
            std::cout << "📥 Received: " << buffer << std::endl;
            
            // Echo back
            std::string response = "ECHO: " + std::string(buffer);
            send(clientSocket, response.c_str(), response.length(), 0);
            std::cout << "📤 Sent: " << response << std::endl;
        }
        
        std::cout << "👋 Client disconnected" << std::endl;
        closesocket(clientSocket);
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
// DEMO SCENARIOS
// ============================================

void demo_quickTest() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO: Quick Connection Test                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\n💡 This demo will try to connect to google.com:80" << std::endl;
    
    TCPClient client;
    
    if (client.connect("google.com", 80)) {
        std::string httpRequest = "GET / HTTP/1.1\r\nHost: google.com\r\n\r\n";
        
        if (client.sendMessage(httpRequest)) {
            std::string response = client.receiveMessage();
            
            if (!response.empty()) {
                std::cout << "\n📨 HTTP Response (first 200 chars):" << std::endl;
                std::cout << std::string(70, '─') << std::endl;
                std::cout << response.substr(0, 200) << "..." << std::endl;
                std::cout << std::string(70, '─') << std::endl;
            }
        }
    }
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           TCP CLIENT PROGRAM                   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "--server") {
        // Run echo server for testing
        int port = (argc > 2) ? std::atoi(argv[2]) : 8080;
        
        SimpleEchoServer server(port);
        if (server.start()) {
            std::cout << "\n💡 Press Ctrl+C to stop server" << std::endl;
            while (true) {
                server.handleClient();
            }
        }
    } else if (argc > 2) {
        // Command-line mode
        std::string address = argv[1];
        int port = std::atoi(argv[2]);
        
        TCPClient client;
        if (client.connect(address, port)) {
            std::cout << "\n📝 Enter message (or 'quit' to exit): ";
            
            std::string message;
            while (std::getline(std::cin, message)) {
                if (message == "quit") break;
                
                std::string response = client.sendAndReceive(message);
                if (!response.empty()) {
                    std::cout << "📨 Response: " << response << std::endl;
                }
                
                std::cout << "\n📝 Enter message (or 'quit' to exit): ";
            }
        }
    } else {
        std::cout << "\nChoose mode:" << std::endl;
        std::cout << "  1. Interactive client" << std::endl;
        std::cout << "  2. Quick demo" << std::endl;
        std::cout << "\nEnter choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 1) {
            InteractiveTCPClient client;
            client.run();
        } else {
            demo_quickTest();
        }
    }
    
    std::cout << "\n";
    return 0;
}