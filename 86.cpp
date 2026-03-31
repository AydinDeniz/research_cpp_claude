#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <chrono>
#include <algorithm>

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
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

// Message types for distributed counter protocol
enum class MessageType {
    INCREMENT,
    DECREMENT,
    GET_VALUE,
    SET_VALUE,
    SYNC_REQUEST,
    SYNC_RESPONSE,
    HEARTBEAT,
    NODE_JOIN,
    NODE_LEAVE,
    RESPONSE
};

// Message structure
struct Message {
    MessageType type;
    int value;
    std::string nodeId;
    long long timestamp;
    
    Message(MessageType t = MessageType::GET_VALUE, int v = 0, 
            const std::string& id = "")
        : type(t), value(v), nodeId(id) {
        timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
    
    std::string serialize() const {
        std::ostringstream oss;
        oss << static_cast<int>(type) << "|"
            << value << "|"
            << nodeId << "|"
            << timestamp;
        return oss.str();
    }
    
    static Message deserialize(const std::string& data) {
        std::istringstream iss(data);
        std::string part;
        std::vector<std::string> parts;
        
        while (std::getline(iss, part, '|')) {
            parts.push_back(part);
        }
        
        if (parts.size() >= 4) {
            Message msg;
            msg.type = static_cast<MessageType>(std::stoi(parts[0]));
            msg.value = std::stoi(parts[1]);
            msg.nodeId = parts[2];
            msg.timestamp = std::stoll(parts[3]);
            return msg;
        }
        
        return Message();
    }
};

// Node information
struct NodeInfo {
    std::string id;
    std::string address;
    int port;
    long long lastHeartbeat;
    bool active;
    
    NodeInfo(const std::string& nodeId = "", const std::string& addr = "", 
             int p = 0)
        : id(nodeId), address(addr), port(p), active(true) {
        lastHeartbeat = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    }
};

// Distributed Counter Server
class DistributedCounterServer {
private:
    std::atomic<int> counter;
    std::string nodeId;
    int port;
    SOCKET serverSocket;
    std::atomic<bool> running;
    
    std::map<std::string, NodeInfo> nodes;
    std::mutex nodesMutex;
    std::mutex counterMutex;
    
    std::vector<std::thread> threads;
    
    // Statistics
    std::atomic<int> totalIncrements;
    std::atomic<int> totalDecrements;
    std::atomic<int> totalReads;
    std::atomic<int> totalConnections;
    
    void initializeSocket() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            throw std::runtime_error("WSAStartup failed");
        }
#endif
        
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket == INVALID_SOCKET) {
            throw std::runtime_error("Failed to create socket");
        }
        
        // Set socket options
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, 
                  (const char*)&opt, sizeof(opt));
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        if (bind(serverSocket, (struct sockaddr*)&serverAddr, 
                sizeof(serverAddr)) == SOCKET_ERROR) {
            closesocket(serverSocket);
            throw std::runtime_error("Failed to bind socket");
        }
        
        if (listen(serverSocket, 10) == SOCKET_ERROR) {
            closesocket(serverSocket);
            throw std::runtime_error("Failed to listen on socket");
        }
    }
    
    void handleClient(SOCKET clientSocket) {
        totalConnections++;
        
        char buffer[1024];
        int bytesReceived;
        
        while (running && (bytesReceived = recv(clientSocket, buffer, 
                                               sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            std::string data(buffer);
            
            Message msg = Message::deserialize(data);
            Message response = processMessage(msg);
            
            std::string responseData = response.serialize();
            send(clientSocket, responseData.c_str(), responseData.length(), 0);
        }
        
        closesocket(clientSocket);
    }
    
    Message processMessage(const Message& msg) {
        Message response(MessageType::RESPONSE, 0, nodeId);
        
        switch (msg.type) {
            case MessageType::INCREMENT: {
                std::lock_guard<std::mutex> lock(counterMutex);
                counter += msg.value;
                totalIncrements++;
                response.value = counter.load();
                
                std::cout << "[" << getCurrentTime() << "] INCREMENT by " 
                         << msg.value << " from " << msg.nodeId 
                         << " -> Counter: " << counter.load() << std::endl;
                
                // Broadcast to other nodes
                broadcastUpdate(msg);
                break;
            }
            
            case MessageType::DECREMENT: {
                std::lock_guard<std::mutex> lock(counterMutex);
                counter -= msg.value;
                totalDecrements++;
                response.value = counter.load();
                
                std::cout << "[" << getCurrentTime() << "] DECREMENT by " 
                         << msg.value << " from " << msg.nodeId 
                         << " -> Counter: " << counter.load() << std::endl;
                
                broadcastUpdate(msg);
                break;
            }
            
            case MessageType::GET_VALUE: {
                totalReads++;
                response.value = counter.load();
                
                std::cout << "[" << getCurrentTime() << "] GET from " 
                         << msg.nodeId << " -> Counter: " 
                         << counter.load() << std::endl;
                break;
            }
            
            case MessageType::SET_VALUE: {
                std::lock_guard<std::mutex> lock(counterMutex);
                counter = msg.value;
                response.value = counter.load();
                
                std::cout << "[" << getCurrentTime() << "] SET to " 
                         << msg.value << " from " << msg.nodeId 
                         << " -> Counter: " << counter.load() << std::endl;
                
                broadcastUpdate(msg);
                break;
            }
            
            case MessageType::SYNC_REQUEST: {
                response.type = MessageType::SYNC_RESPONSE;
                response.value = counter.load();
                break;
            }
            
            case MessageType::NODE_JOIN: {
                std::lock_guard<std::mutex> lock(nodesMutex);
                NodeInfo node(msg.nodeId, "", 0);
                nodes[msg.nodeId] = node;
                
                std::cout << "[" << getCurrentTime() << "] Node " 
                         << msg.nodeId << " joined the cluster" << std::endl;
                
                response.value = counter.load();
                break;
            }
            
            case MessageType::HEARTBEAT: {
                std::lock_guard<std::mutex> lock(nodesMutex);
                if (nodes.find(msg.nodeId) != nodes.end()) {
                    nodes[msg.nodeId].lastHeartbeat = msg.timestamp;
                    nodes[msg.nodeId].active = true;
                }
                response.value = counter.load();
                break;
            }
            
            default:
                response.value = counter.load();
                break;
        }
        
        return response;
    }
    
    void broadcastUpdate(const Message& msg) {
        // In a real implementation, this would send updates to peer nodes
        // For this demo, we'll just log it
        std::lock_guard<std::mutex> lock(nodesMutex);
        if (!nodes.empty()) {
            std::cout << "[BROADCAST] Update sent to " << nodes.size() 
                     << " peer nodes" << std::endl;
        }
    }
    
    void acceptConnections() {
        std::cout << "[" << getCurrentTime() << "] Server listening on port " 
                 << port << std::endl;
        
        while (running) {
            struct sockaddr_in clientAddr;
            socklen_t clientAddrLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket, 
                                        (struct sockaddr*)&clientAddr, 
                                        &clientAddrLen);
            
            if (clientSocket != INVALID_SOCKET) {
                std::string clientIP = inet_ntoa(clientAddr.sin_addr);
                std::cout << "[" << getCurrentTime() << "] New connection from " 
                         << clientIP << std::endl;
                
                threads.emplace_back(&DistributedCounterServer::handleClient, 
                                   this, clientSocket);
            }
        }
    }
    
    void monitorNodes() {
        const long long HEARTBEAT_TIMEOUT = 30000; // 30 seconds
        
        while (running) {
            std::this_thread::sleep_for(std::chrono::seconds(10));
            
            std::lock_guard<std::mutex> lock(nodesMutex);
            long long currentTime = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            
            for (auto& pair : nodes) {
                if (pair.second.active && 
                    (currentTime - pair.second.lastHeartbeat) > HEARTBEAT_TIMEOUT) {
                    pair.second.active = false;
                    std::cout << "[" << getCurrentTime() << "] Node " 
                             << pair.first << " marked as inactive" << std::endl;
                }
            }
        }
    }
    
    std::string getCurrentTime() const {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S");
        oss << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
public:
    DistributedCounterServer(const std::string& id, int p, int initialValue = 0)
        : nodeId(id), port(p), counter(initialValue), running(false),
          totalIncrements(0), totalDecrements(0), totalReads(0), 
          totalConnections(0) {
        initializeSocket();
    }
    
    ~DistributedCounterServer() {
        stop();
        
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
        }
        
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    void start() {
        if (running) return;
        
        running = true;
        
        threads.emplace_back(&DistributedCounterServer::acceptConnections, this);
        threads.emplace_back(&DistributedCounterServer::monitorNodes, this);
        
        std::cout << "[" << getCurrentTime() << "] Distributed Counter Server '" 
                 << nodeId << "' started" << std::endl;
        std::cout << "[" << getCurrentTime() << "] Initial counter value: " 
                 << counter.load() << std::endl;
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        
        for (auto& thread : threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        threads.clear();
        
        std::cout << "[" << getCurrentTime() << "] Server stopped" << std::endl;
    }
    
    void printStatus() {
        std::cout << "\n=== Server Status ===" << std::endl;
        std::cout << "Node ID: " << nodeId << std::endl;
        std::cout << "Port: " << port << std::endl;
        std::cout << "Counter Value: " << counter.load() << std::endl;
        std::cout << "Total Increments: " << totalIncrements.load() << std::endl;
        std::cout << "Total Decrements: " << totalDecrements.load() << std::endl;
        std::cout << "Total Reads: " << totalReads.load() << std::endl;
        std::cout << "Total Connections: " << totalConnections.load() << std::endl;
        
        std::lock_guard<std::mutex> lock(nodesMutex);
        std::cout << "Connected Nodes: " << nodes.size() << std::endl;
        
        if (!nodes.empty()) {
            std::cout << "\nNode List:" << std::endl;
            for (const auto& pair : nodes) {
                std::cout << "  - " << pair.first 
                         << (pair.second.active ? " [ACTIVE]" : " [INACTIVE]") 
                         << std::endl;
            }
        }
        std::cout << std::endl;
    }
    
    int getValue() const {
        return counter.load();
    }
    
    bool isRunning() const {
        return running.load();
    }
};

// Distributed Counter Client
class DistributedCounterClient {
private:
    std::string nodeId;
    std::string serverAddress;
    int serverPort;
    
#ifdef _WIN32
    bool wsaInitialized;
#endif
    
    SOCKET connectToServer() {
#ifdef _WIN32
        if (!wsaInitialized) {
            WSADATA wsaData;
            wsaInitialized = (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0);
        }
#endif
        
        SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            throw std::runtime_error("Failed to create socket");
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        serverAddr.sin_addr.s_addr = inet_addr(serverAddress.c_str());
        
        if (connect(sock, (struct sockaddr*)&serverAddr, 
                   sizeof(serverAddr)) == SOCKET_ERROR) {
            closesocket(sock);
            throw std::runtime_error("Failed to connect to server");
        }
        
        return sock;
    }
    
    Message sendMessage(const Message& msg) {
        SOCKET sock = connectToServer();
        
        std::string data = msg.serialize();
        send(sock, data.c_str(), data.length(), 0);
        
        char buffer[1024];
        int bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0);
        
        closesocket(sock);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            return Message::deserialize(std::string(buffer));
        }
        
        return Message();
    }
    
public:
    DistributedCounterClient(const std::string& id, const std::string& addr, 
                            int port)
        : nodeId(id), serverAddress(addr), serverPort(port) {
#ifdef _WIN32
        wsaInitialized = false;
#endif
    }
    
    ~DistributedCounterClient() {
#ifdef _WIN32
        if (wsaInitialized) {
            WSACleanup();
        }
#endif
    }
    
    int increment(int value = 1) {
        Message msg(MessageType::INCREMENT, value, nodeId);
        Message response = sendMessage(msg);
        return response.value;
    }
    
    int decrement(int value = 1) {
        Message msg(MessageType::DECREMENT, value, nodeId);
        Message response = sendMessage(msg);
        return response.value;
    }
    
    int getValue() {
        Message msg(MessageType::GET_VALUE, 0, nodeId);
        Message response = sendMessage(msg);
        return response.value;
    }
    
    int setValue(int value) {
        Message msg(MessageType::SET_VALUE, value, nodeId);
        Message response = sendMessage(msg);
        return response.value;
    }
    
    void join() {
        Message msg(MessageType::NODE_JOIN, 0, nodeId);
        sendMessage(msg);
    }
    
    void sendHeartbeat() {
        Message msg(MessageType::HEARTBEAT, 0, nodeId);
        sendMessage(msg);
    }
};

// Demo functions
void runServer(int port) {
    DistributedCounterServer server("SERVER-1", port, 0);
    server.start();
    
    std::cout << "\nServer running. Commands:" << std::endl;
    std::cout << "  status - Show server status" << std::endl;
    std::cout << "  quit   - Stop server" << std::endl;
    
    std::string command;
    while (server.isRunning()) {
        std::cout << "\n> ";
        std::getline(std::cin, command);
        
        if (command == "status") {
            server.printStatus();
        } else if (command == "quit") {
            server.stop();
            break;
        }
    }
}

void runClient(const std::string& address, int port) {
    std::string clientId = "CLIENT-" + std::to_string(rand() % 1000);
    DistributedCounterClient client(clientId, address, port);
    
    try {
        client.join();
        std::cout << "Connected to server as " << clientId << std::endl;
        
        std::cout << "\nClient Commands:" << std::endl;
        std::cout << "  inc [value]  - Increment counter" << std::endl;
        std::cout << "  dec [value]  - Decrement counter" << std::endl;
        std::cout << "  get          - Get counter value" << std::endl;
        std::cout << "  set <value>  - Set counter value" << std::endl;
        std::cout << "  quit         - Disconnect" << std::endl;
        
        std::string command;
        while (true) {
            std::cout << "\n" << clientId << "> ";
            std::getline(std::cin, command);
            
            std::istringstream iss(command);
            std::string cmd;
            iss >> cmd;
            
            try {
                if (cmd == "inc") {
                    int value = 1;
                    iss >> value;
                    int result = client.increment(value);
                    std::cout << "Counter incremented. New value: " << result << std::endl;
                    
                } else if (cmd == "dec") {
                    int value = 1;
                    iss >> value;
                    int result = client.decrement(value);
                    std::cout << "Counter decremented. New value: " << result << std::endl;
                    
                } else if (cmd == "get") {
                    int value = client.getValue();
                    std::cout << "Current counter value: " << value << std::endl;
                    
                } else if (cmd == "set") {
                    int value;
                    iss >> value;
                    int result = client.setValue(value);
                    std::cout << "Counter set. New value: " << result << std::endl;
                    
                } else if (cmd == "quit") {
                    break;
                    
                } else {
                    std::cout << "Unknown command: " << cmd << std::endl;
                }
                
            } catch (const std::exception& e) {
                std::cerr << "Error: " << e.what() << std::endl;
            }
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void runMultiClientDemo(const std::string& address, int port) {
    std::cout << "=== Multi-Client Demo ===" << std::endl;
    std::cout << "Simulating 5 clients performing concurrent operations..." << std::endl;
    
    std::vector<std::thread> clientThreads;
    
    for (int i = 0; i < 5; i++) {
        clientThreads.emplace_back([i, address, port]() {
            std::string clientId = "DEMO-CLIENT-" + std::to_string(i);
            DistributedCounterClient client(clientId, address, port);
            
            try {
                client.join();
                std::this_thread::sleep_for(std::chrono::milliseconds(100 * i));
                
                // Each client performs random operations
                for (int j = 0; j < 10; j++) {
                    int operation = rand() % 3;
                    
                    if (operation == 0) {
                        int value = client.increment(1);
                        std::cout << clientId << " incremented -> " << value << std::endl;
                    } else if (operation == 1) {
                        int value = client.decrement(1);
                        std::cout << clientId << " decremented -> " << value << std::endl;
                    } else {
                        int value = client.getValue();
                        std::cout << clientId << " read -> " << value << std::endl;
                    }
                    
                    std::this_thread::sleep_for(std::chrono::milliseconds(100));
                }
                
            } catch (const std::exception& e) {
                std::cerr << clientId << " error: " << e.what() << std::endl;
            }
        });
    }
    
    for (auto& thread : clientThreads) {
        thread.join();
    }
    
    std::cout << "\nDemo completed!" << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "=== Distributed Counter System ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc < 2) {
        std::cout << "Usage:" << std::endl;
        std::cout << "  Server mode: " << argv[0] << " server <port>" << std::endl;
        std::cout << "  Client mode: " << argv[0] << " client <address> <port>" << std::endl;
        std::cout << "  Demo mode:   " << argv[0] << " demo <address> <port>" << std::endl;
        std::cout << "\nExample:" << std::endl;
        std::cout << "  Terminal 1: " << argv[0] << " server 8080" << std::endl;
        std::cout << "  Terminal 2: " << argv[0] << " client 127.0.0.1 8080" << std::endl;
        std::cout << "  Terminal 3: " << argv[0] << " demo 127.0.0.1 8080" << std::endl;
        return 0;
    }
    
    std::string mode = argv[1];
    
    try {
        if (mode == "server") {
            int port = (argc >= 3) ? std::stoi(argv[2]) : 8080;
            runServer(port);
            
        } else if (mode == "client") {
            std::string address = (argc >= 3) ? argv[2] : "127.0.0.1";
            int port = (argc >= 4) ? std::stoi(argv[3]) : 8080;
            runClient(address, port);
            
        } else if (mode == "demo") {
            std::string address = (argc >= 3) ? argv[2] : "127.0.0.1";
            int port = (argc >= 4) ? std::stoi(argv[3]) : 8080;
            runMultiClientDemo(address, port);
            
        } else {
            std::cerr << "Unknown mode: " << mode << std::endl;
            return 1;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}