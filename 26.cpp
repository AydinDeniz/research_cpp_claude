// ============================================
// RAII SOCKET WRAPPER CLASS
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <stdexcept>
#include <memory>
#include <vector>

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
    #include <fcntl.h>
    #include <netdb.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    typedef int SOCKET;
#endif

// ============================================
// SOCKET EXCEPTION CLASS
// ============================================

class SocketException : public std::runtime_error {
public:
    explicit SocketException(const std::string& message) 
        : std::runtime_error(message) {}
};

// ============================================
// RAII SOCKET CLASS
// ============================================

class Socket {
private:
    SOCKET sockfd;
    bool isConnected;
    std::string peerAddress;
    int peerPort;
    
    // Prevent copying
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    
    void closeSocket() {
        if (sockfd != INVALID_SOCKET) {
#ifdef _WIN32
            closesocket(sockfd);
#else
            close(sockfd);
#endif
            sockfd = INVALID_SOCKET;
            isConnected = false;
        }
    }
    
    std::string getLastError() {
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
    // Constructor - creates socket
    Socket(int domain = AF_INET, int type = SOCK_STREAM, int protocol = 0) 
        : sockfd(INVALID_SOCKET), isConnected(false), peerPort(0) {
        
#ifdef _WIN32
        static bool wsaInitialized = false;
        if (!wsaInitialized) {
            WSADATA wsaData;
            if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
                throw SocketException("WSAStartup failed");
            }
            wsaInitialized = true;
        }
#endif
        
        sockfd = socket(domain, type, protocol);
        if (sockfd == INVALID_SOCKET) {
            throw SocketException("Failed to create socket: " + getLastError());
        }
        
        std::cout << "✅ Socket created (fd: " << sockfd << ")" << std::endl;
    }
    
    // Constructor from existing socket descriptor
    explicit Socket(SOCKET existingSocket) 
        : sockfd(existingSocket), isConnected(false), peerPort(0) {
        if (sockfd == INVALID_SOCKET) {
            throw SocketException("Invalid socket descriptor");
        }
        std::cout << "✅ Socket wrapped (fd: " << sockfd << ")" << std::endl;
    }
    
    // Move constructor
    Socket(Socket&& other) noexcept 
        : sockfd(other.sockfd), isConnected(other.isConnected),
          peerAddress(std::move(other.peerAddress)), peerPort(other.peerPort) {
        other.sockfd = INVALID_SOCKET;
        other.isConnected = false;
    }
    
    // Move assignment
    Socket& operator=(Socket&& other) noexcept {
        if (this != &other) {
            closeSocket();
            sockfd = other.sockfd;
            isConnected = other.isConnected;
            peerAddress = std::move(other.peerAddress);
            peerPort = other.peerPort;
            
            other.sockfd = INVALID_SOCKET;
            other.isConnected = false;
        }
        return *this;
    }
    
    // Destructor - ensures cleanup
    ~Socket() {
        if (sockfd != INVALID_SOCKET) {
            std::cout << "🧹 Cleaning up socket (fd: " << sockfd << ")" << std::endl;
            closeSocket();
        }
    }
    
    // Bind to address and port
    void bind(const std::string& address, int port) {
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);
        
        if (address.empty() || address == "0.0.0.0") {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else {
            if (inet_pton(AF_INET, address.c_str(), &addr.sin_addr) <= 0) {
                throw SocketException("Invalid address: " + address);
            }
        }
        
        if (::bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
            throw SocketException("Bind failed: " + getLastError());
        }
        
        std::cout << "📍 Socket bound to " << address << ":" << port << std::endl;
    }
    
    // Listen for connections
    void listen(int backlog = 5) {
        if (::listen(sockfd, backlog) == SOCKET_ERROR) {
            throw SocketException("Listen failed: " + getLastError());
        }
        std::cout << "👂 Socket listening (backlog: " << backlog << ")" << std::endl;
    }
    
    // Accept incoming connection
    Socket accept() {
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        
        SOCKET clientSock = ::accept(sockfd, (struct sockaddr*)&clientAddr, &clientLen);
        
        if (clientSock == INVALID_SOCKET) {
            throw SocketException("Accept failed: " + getLastError());
        }
        
        Socket clientSocket(clientSock);
        
        char addrStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
        clientSocket.peerAddress = addrStr;
        clientSocket.peerPort = ntohs(clientAddr.sin_port);
        clientSocket.isConnected = true;
        
        std::cout << "🤝 Accepted connection from " << clientSocket.peerAddress 
                  << ":" << clientSocket.peerPort << std::endl;
        
        return clientSocket;
    }
    
    // Connect to remote host
    void connect(const std::string& address, int port) {
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        
        if (inet_pton(AF_INET, address.c_str(), &serverAddr.sin_addr) <= 0) {
            throw SocketException("Invalid address: " + address);
        }
        
        if (::connect(sockfd, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            throw SocketException("Connect failed: " + getLastError());
        }
        
        peerAddress = address;
        peerPort = port;
        isConnected = true;
        
        std::cout << "🔗 Connected to " << address << ":" << port << std::endl;
    }
    
    // Send data
    ssize_t send(const void* data, size_t length, int flags = 0) {
        ssize_t sent = ::send(sockfd, (const char*)data, length, flags);
        
        if (sent == SOCKET_ERROR) {
            throw SocketException("Send failed: " + getLastError());
        }
        
        std::cout << "📤 Sent " << sent << " bytes" << std::endl;
        return sent;
    }
    
    // Send string
    ssize_t send(const std::string& message, int flags = 0) {
        return send(message.c_str(), message.length(), flags);
    }
    
    // Receive data
    ssize_t receive(void* buffer, size_t length, int flags = 0) {
        ssize_t received = ::recv(sockfd, (char*)buffer, length, flags);
        
        if (received == SOCKET_ERROR) {
            throw SocketException("Receive failed: " + getLastError());
        }
        
        if (received == 0) {
            std::cout << "🔌 Connection closed by peer" << std::endl;
            isConnected = false;
        } else {
            std::cout << "📥 Received " << received << " bytes" << std::endl;
        }
        
        return received;
    }
    
    // Receive into string
    std::string receiveString(size_t maxLength = 4096) {
        std::vector<char> buffer(maxLength);
        ssize_t received = receive(buffer.data(), maxLength - 1);
        
        if (received > 0) {
            buffer[received] = '\0';
            return std::string(buffer.data());
        }
        
        return "";
    }
    
    // Set socket option
    void setOption(int level, int optname, const void* optval, socklen_t optlen) {
        if (setsockopt(sockfd, level, optname, (const char*)optval, optlen) == SOCKET_ERROR) {
            throw SocketException("Set socket option failed: " + getLastError());
        }
    }
    
    // Enable/disable blocking mode
    void setBlocking(bool blocking) {
#ifdef _WIN32
        u_long mode = blocking ? 0 : 1;
        if (ioctlsocket(sockfd, FIONBIO, &mode) != 0) {
            throw SocketException("Failed to set blocking mode");
        }
#else
        int flags = fcntl(sockfd, F_GETFL, 0);
        if (flags == -1) {
            throw SocketException("Failed to get socket flags");
        }
        
        flags = blocking ? (flags & ~O_NONBLOCK) : (flags | O_NONBLOCK);
        
        if (fcntl(sockfd, F_SETFL, flags) == -1) {
            throw SocketException("Failed to set blocking mode");
        }
#endif
        std::cout << "⚙️  Blocking mode: " << (blocking ? "enabled" : "disabled") << std::endl;
    }
    
    // Enable address reuse
    void setReuseAddress(bool reuse = true) {
        int optval = reuse ? 1 : 0;
        setOption(SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval));
        std::cout << "⚙️  Address reuse: " << (reuse ? "enabled" : "disabled") << std::endl;
    }
    
    // Shutdown socket
    void shutdown(int how = 2) {  // 2 = SHUT_RDWR
#ifdef _WIN32
        ::shutdown(sockfd, how);
#else
        ::shutdown(sockfd, how);
#endif
        std::cout << "🛑 Socket shutdown" << std::endl;
    }
    
    // Close socket explicitly
    void close() {
        closeSocket();
        std::cout << "❌ Socket closed" << std::endl;
    }
    
    // Getters
    SOCKET getDescriptor() const { return sockfd; }
    bool connected() const { return isConnected; }
    std::string getPeerAddress() const { return peerAddress; }
    int getPeerPort() const { return peerPort; }
    bool isValid() const { return sockfd != INVALID_SOCKET; }
};

// ============================================
// TCP SERVER CLASS
// ============================================

class TCPServer {
private:
    Socket serverSocket;
    std::string bindAddress;
    int bindPort;
    
public:
    TCPServer(const std::string& address = "0.0.0.0", int port = 8080) 
        : bindAddress(address), bindPort(port) {
        
        serverSocket.setReuseAddress(true);
        serverSocket.bind(bindAddress, bindPort);
        serverSocket.listen();
    }
    
    Socket acceptClient() {
        return serverSocket.accept();
    }
    
    void handleClient(Socket& client) {
        try {
            std::string message = "Hello from server!\n";
            client.send(message);
            
            std::string received = client.receiveString();
            std::cout << "Client said: " << received << std::endl;
            
        } catch (const SocketException& e) {
            std::cerr << "Error handling client: " << e.what() << std::endl;
        }
    }
};

// ============================================
// TCP CLIENT CLASS
// ============================================

class TCPClient {
private:
    Socket clientSocket;
    
public:
    TCPClient() {}
    
    void connect(const std::string& address, int port) {
        clientSocket.connect(address, port);
    }
    
    void sendMessage(const std::string& message) {
        clientSocket.send(message);
    }
    
    std::string receiveMessage() {
        return clientSocket.receiveString();
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicSocketLifecycle() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Socket Lifecycle (RAII)        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    std::cout << "Creating socket in a scope..." << std::endl;
    {
        Socket sock;
        std::cout << "Socket is valid: " << sock.isValid() << std::endl;
        std::cout << "Socket descriptor: " << sock.getDescriptor() << std::endl;
    }
    std::cout << "Socket should be cleaned up now (automatic RAII cleanup)" << std::endl;
}

void demo2_moveSemantics() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Move Semantics                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    Socket sock1;
    std::cout << "Socket1 descriptor: " << sock1.getDescriptor() << std::endl;
    
    std::cout << "\nMoving socket1 to socket2..." << std::endl;
    Socket sock2 = std::move(sock1);
    
    std::cout << "Socket1 valid: " << sock1.isValid() << std::endl;
    std::cout << "Socket2 descriptor: " << sock2.getDescriptor() << std::endl;
}

void demo3_socketOptions() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Socket Options                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    try {
        Socket sock;
        sock.setReuseAddress(true);
        sock.setBlocking(false);
        sock.setBlocking(true);
        
        std::cout << "✅ Socket options set successfully" << std::endl;
        
    } catch (const SocketException& e) {
        std::cerr << "❌ Error: " << e.what() << std::endl;
    }
}

void demo4_exceptionSafety() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Exception Safety                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    try {
        Socket sock;
        std::cout << "Attempting to bind to invalid address..." << std::endl;
        sock.bind("999.999.999.999", 8080);
        
    } catch (const SocketException& e) {
        std::cerr << "❌ Caught exception: " << e.what() << std::endl;
        std::cout << "✅ Socket cleaned up automatically despite exception" << std::endl;
    }
}

void demo5_clientServerSimulation() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: Client-Server Simulation             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    std::cout << "Note: This is a conceptual demo." << std::endl;
    std::cout << "In a real scenario, you would run server and client separately." << std::endl;
    std::cout << "\nServer code example:" << std::endl;
    std::cout << "  TCPServer server(\"127.0.0.1\", 8080);" << std::endl;
    std::cout << "  Socket client = server.acceptClient();" << std::endl;
    std::cout << "  server.handleClient(client);" << std::endl;
    std::cout << "\nClient code example:" << std::endl;
    std::cout << "  TCPClient client;" << std::endl;
    std::cout << "  client.connect(\"127.0.0.1\", 8080);" << std::endl;
    std::cout << "  client.sendMessage(\"Hello Server!\");" << std::endl;
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║        RAII SOCKET WRAPPER DEMONSTRATION       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicSocketLifecycle();
    demo2_moveSemantics();
    demo3_socketOptions();
    demo4_exceptionSafety();
    demo5_clientServerSimulation();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}