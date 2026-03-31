// ============================================
// SECURE TCP MESSENGER WITH AES ENCRYPTION
// ============================================

#include <iostream>
#include <string>
#include <cstring>
#include <thread>
#include <vector>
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
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

// ============================================
// SIMPLE AES-LIKE ENCRYPTION (XOR-based for demo)
// For production, use OpenSSL AES
// ============================================

class SimpleAES {
private:
    std::vector<unsigned char> key;
    
    void expandKey(const std::string& password) {
        key.resize(32);
        
        unsigned long hash = 5381;
        for (char c : password) {
            hash = ((hash << 5) + hash) + c;
        }
        
        for (size_t i = 0; i < 32; i++) {
            key[i] = (hash >> (i % 32)) ^ (i * 37);
            hash = ((hash << 5) + hash) + key[i];
        }
    }
    
public:
    SimpleAES(const std::string& password) {
        expandKey(password);
    }
    
    std::vector<unsigned char> encrypt(const std::string& plaintext) {
        std::vector<unsigned char> ciphertext;
        
        // Add random IV
        srand(time(nullptr) + rand());
        for (int i = 0; i < 16; i++) {
            ciphertext.push_back(rand() % 256);
        }
        
        // Encrypt data
        for (size_t i = 0; i < plaintext.length(); i++) {
            unsigned char encrypted = plaintext[i] ^ key[i % key.size()] ^ ciphertext[i % 16];
            ciphertext.push_back(encrypted);
        }
        
        return ciphertext;
    }
    
    std::string decrypt(const std::vector<unsigned char>& ciphertext) {
        if (ciphertext.size() < 16) {
            return "";
        }
        
        std::string plaintext;
        
        // Extract IV
        std::vector<unsigned char> iv(ciphertext.begin(), ciphertext.begin() + 16);
        
        // Decrypt data
        for (size_t i = 16; i < ciphertext.size(); i++) {
            char decrypted = ciphertext[i] ^ key[(i - 16) % key.size()] ^ iv[(i - 16) % 16];
            plaintext += decrypted;
        }
        
        return plaintext;
    }
};

// ============================================
// SECURE MESSAGE
// ============================================

struct SecureMessage {
    uint32_t length;
    std::vector<unsigned char> encryptedData;
    
    std::vector<unsigned char> serialize() const {
        std::vector<unsigned char> buffer;
        
        // Add length (4 bytes)
        buffer.push_back((length >> 24) & 0xFF);
        buffer.push_back((length >> 16) & 0xFF);
        buffer.push_back((length >> 8) & 0xFF);
        buffer.push_back(length & 0xFF);
        
        // Add encrypted data
        buffer.insert(buffer.end(), encryptedData.begin(), encryptedData.end());
        
        return buffer;
    }
    
    static SecureMessage deserialize(const std::vector<unsigned char>& buffer) {
        SecureMessage msg;
        
        if (buffer.size() < 4) {
            return msg;
        }
        
        // Extract length
        msg.length = (buffer[0] << 24) | (buffer[1] << 16) | (buffer[2] << 8) | buffer[3];
        
        // Extract encrypted data
        msg.encryptedData.assign(buffer.begin() + 4, buffer.end());
        
        return msg;
    }
};

// ============================================
// SECURE TCP SERVER
// ============================================

class SecureTCPServer {
private:
    SOCKET serverSocket;
    int port;
    SimpleAES* crypto;
    bool running;
    
    void handleClient(SOCKET clientSocket) {
        std::cout << "✅ Client connected" << std::endl;
        
        char buffer[4096];
        
        while (running) {
            // Receive length first
            int received = recv(clientSocket, buffer, 4, 0);
            if (received <= 0) {
                break;
            }
            
            uint32_t msgLength = (buffer[0] << 24) | (buffer[1] << 16) | 
                                 (buffer[2] << 8) | buffer[3];
            
            if (msgLength > sizeof(buffer) - 4) {
                std::cerr << "❌ Message too large" << std::endl;
                break;
            }
            
            // Receive encrypted data
            received = recv(clientSocket, buffer, msgLength, 0);
            if (received <= 0) {
                break;
            }
            
            // Decrypt message
            std::vector<unsigned char> encrypted(buffer, buffer + received);
            std::string decrypted = crypto->decrypt(encrypted);
            
            std::cout << "\n📨 Received: " << decrypted << std::endl;
            
            // Send response
            std::string response = "Server received: " + decrypted;
            std::vector<unsigned char> encryptedResponse = crypto->encrypt(response);
            
            SecureMessage msg;
            msg.length = encryptedResponse.size();
            msg.encryptedData = encryptedResponse;
            
            std::vector<unsigned char> serialized = msg.serialize();
            send(clientSocket, (char*)serialized.data(), serialized.size(), 0);
        }
        
        closesocket(clientSocket);
        std::cout << "❌ Client disconnected" << std::endl;
    }
    
public:
    SecureTCPServer(int serverPort, const std::string& sharedKey) 
        : port(serverPort), running(false) {
        crypto = new SimpleAES(sharedKey);
        
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~SecureTCPServer() {
        stop();
        delete crypto;
        
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool start() {
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, (char*)&opt, sizeof(opt));
        
        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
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
        std::cout << "✅ Server listening on port " << port << std::endl;
        
        while (running) {
            sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &clientLen);
            
            if (clientSocket == INVALID_SOCKET) {
                if (running) {
                    std::cerr << "❌ Accept failed" << std::endl;
                }
                continue;
            }
            
            std::thread clientThread(&SecureTCPServer::handleClient, this, clientSocket);
            clientThread.detach();
        }
        
        return true;
    }
    
    void stop() {
        running = false;
        closesocket(serverSocket);
    }
};

// ============================================
// SECURE TCP CLIENT
// ============================================

class SecureTCPClient {
private:
    SOCKET clientSocket;
    std::string serverIP;
    int serverPort;
    SimpleAES* crypto;
    bool connected;
    
public:
    SecureTCPClient(const std::string& ip, int port, const std::string& sharedKey)
        : serverIP(ip), serverPort(port), connected(false) {
        crypto = new SimpleAES(sharedKey);
        
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~SecureTCPClient() {
        disconnect();
        delete crypto;
        
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool connect() {
        clientSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        
#ifdef _WIN32
        serverAddr.sin_addr.s_addr = inet_addr(serverIP.c_str());
#else
        inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);
#endif
        
        if (::connect(clientSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed" << std::endl;
            closesocket(clientSocket);
            return false;
        }
        
        connected = true;
        std::cout << "✅ Connected to server" << std::endl;
        return true;
    }
    
    bool sendMessage(const std::string& message) {
        if (!connected) {
            std::cerr << "❌ Not connected" << std::endl;
            return false;
        }
        
        // Encrypt message
        std::vector<unsigned char> encrypted = crypto->encrypt(message);
        
        SecureMessage msg;
        msg.length = encrypted.size();
        msg.encryptedData = encrypted;
        
        std::vector<unsigned char> serialized = msg.serialize();
        
        int sent = send(clientSocket, (char*)serialized.data(), serialized.size(), 0);
        
        if (sent == SOCKET_ERROR) {
            std::cerr << "❌ Send failed" << std::endl;
            return false;
        }
        
        std::cout << "📤 Sent: " << message << std::endl;
        return true;
    }
    
    std::string receiveMessage() {
        if (!connected) {
            return "";
        }
        
        char buffer[4096];
        
        // Receive length
        int received = recv(clientSocket, buffer, 4, 0);
        if (received <= 0) {
            return "";
        }
        
        uint32_t msgLength = (buffer[0] << 24) | (buffer[1] << 16) | 
                             (buffer[2] << 8) | buffer[3];
        
        // Receive encrypted data
        received = recv(clientSocket, buffer, msgLength, 0);
        if (received <= 0) {
            return "";
        }
        
        // Decrypt
        std::vector<unsigned char> encrypted(buffer, buffer + received);
        std::string decrypted = crypto->decrypt(encrypted);
        
        std::cout << "📨 Received: " << decrypted << std::endl;
        
        return decrypted;
    }
    
    void disconnect() {
        if (connected) {
            closesocket(clientSocket);
            connected = false;
            std::cout << "❌ Disconnected" << std::endl;
        }
    }
};

// ============================================
// INTERACTIVE MESSENGER
// ============================================

void runServer(int port, const std::string& key) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          SECURE TCP SERVER                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    SecureTCPServer server(port, key);
    server.start();
}

void runClient(const std::string& ip, int port, const std::string& key) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          SECURE TCP CLIENT                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    SecureTCPClient client(ip, port, key);
    
    if (!client.connect()) {
        return;
    }
    
    std::cout << "\n📝 Enter messages to send (type 'quit' to exit):" << std::endl;
    
    std::string message;
    while (true) {
        std::cout << "\nMessage> ";
        std::getline(std::cin, message);
        
        if (message == "quit") {
            break;
        }
        
        if (client.sendMessage(message)) {
            client.receiveMessage();
        }
    }
    
    client.disconnect();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      SECURE TCP MESSENGER                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\n⚠️  Using simple XOR encryption for demo" << std::endl;
    std::cout << "📝 For production, use OpenSSL AES encryption" << std::endl;
    
    if (argc >= 4) {
        std::string mode = argv[1];
        std::string key = argv[2];
        
        if (mode == "server") {
            int port = std::stoi(argv[3]);
            runServer(port, key);
        } else if (mode == "client" && argc >= 5) {
            std::string ip = argv[3];
            int port = std::stoi(argv[4]);
            runClient(ip, port, key);
        }
    } else {
        std::cout << "\nSelect mode:" << std::endl;
        std::cout << "  1. Server" << std::endl;
        std::cout << "  2. Client" << std::endl;
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        std::cout << "🔑 Enter shared encryption key: ";
        std::string key;
        std::getline(std::cin, key);
        
        if (choice == 1) {
            std::cout << "📡 Enter port (default 8080): ";
            std::string portStr;
            std::getline(std::cin, portStr);
            int port = portStr.empty() ? 8080 : std::stoi(portStr);
            
            runServer(port, key);
        } else if (choice == 2) {
            std::cout << "🌐 Enter server IP (default 127.0.0.1): ";
            std::string ip;
            std::getline(std::cin, ip);
            if (ip.empty()) ip = "127.0.0.1";
            
            std::cout << "📡 Enter port (default 8080): ";
            std::string portStr;
            std::getline(std::cin, portStr);
            int port = portStr.empty() ? 8080 : std::stoi(portStr);
            
            runClient(ip, port, key);
        }
    }
    
    return 0;
}