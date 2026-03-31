#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <queue>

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
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

using namespace std::chrono;

// ============================================================================
// CLIENT CONNECTION
// ============================================================================

struct ClientInfo {
    SOCKET socket;
    std::string id;
    std::string username;
    std::string ipAddress;
    int port;
    system_clock::time_point connectedAt;
    system_clock::time_point lastActivity;
    
    std::atomic<bool> active;
    std::atomic<int> messagesSent;
    std::atomic<int> messagesReceived;
    
    std::queue<std::string> messageQueue;
    std::mutex queueMutex;
    
    ClientInfo(SOCKET sock, const std::string& ip, int p)
        : socket(sock), ipAddress(ip), port(p), active(true),
          messagesSent(0), messagesReceived(0) {
        connectedAt = system_clock::now();
        lastActivity = connectedAt;
        
        // Generate unique ID
        static int idCounter = 1;
        id = "Client" + std::to_string(idCounter++);
        username = id;
    }
    
    void enqueueMessage(const std::string& message) {
        std::lock_guard<std::mutex> lock(queueMutex);
        messageQueue.push(message);
    }
    
    bool dequeueMessage(std::string& message) {
        std::lock_guard<std::mutex> lock(queueMutex);
        if (!messageQueue.empty()) {
            message = messageQueue.front();
            messageQueue.pop();
            return true;
        }
        return false;
    }
    
    std::string getConnectionDuration() const {
        auto duration = duration_cast<seconds>(
            system_clock::now() - connectedAt).count();
        
        int hours = duration / 3600;
        int minutes = (duration % 3600) / 60;
        int secs = duration % 60;
        
        std::ostringstream oss;
        if (hours > 0) oss << hours << "h ";
        if (minutes > 0) oss << minutes << "m ";
        oss << secs << "s";
        
        return oss.str();
    }
};

// ============================================================================
// CHAT ROOM
// ============================================================================

class ChatRoom {
private:
    std::string name;
    std::set<std::string> members;
    mutable std::mutex membersMutex;
    
    std::vector<std::string> messageHistory;
    std::mutex historyMutex;
    
    size_t maxHistorySize;
    
public:
    ChatRoom(const std::string& roomName, size_t maxHistory = 100)
        : name(roomName), maxHistorySize(maxHistory) {}
    
    void addMember(const std::string& clientId) {
        std::lock_guard<std::mutex> lock(membersMutex);
        members.insert(clientId);
    }
    
    void removeMember(const std::string& clientId) {
        std::lock_guard<std::mutex> lock(membersMutex);
        members.erase(clientId);
    }
    
    bool isMember(const std::string& clientId) const {
        std::lock_guard<std::mutex> lock(membersMutex);
        return members.find(clientId) != members.end();
    }
    
    std::set<std::string> getMembers() const {
        std::lock_guard<std::mutex> lock(membersMutex);
        return members;
    }
    
    void addToHistory(const std::string& message) {
        std::lock_guard<std::mutex> lock(historyMutex);
        messageHistory.push_back(message);
        
        if (messageHistory.size() > maxHistorySize) {
            messageHistory.erase(messageHistory.begin());
        }
    }
    
    std::vector<std::string> getHistory(size_t count = 10) const {
        std::lock_guard<std::mutex> lock(historyMutex);
        
        size_t start = messageHistory.size() > count ? 
                      messageHistory.size() - count : 0;
        
        return std::vector<std::string>(
            messageHistory.begin() + start, messageHistory.end());
    }
    
    std::string getName() const { return name; }
    size_t getMemberCount() const {
        std::lock_guard<std::mutex> lock(membersMutex);
        return members.size();
    }
};

// ============================================================================
// BROADCAST SERVER
// ============================================================================

class BroadcastServer {
private:
    int port;
    SOCKET serverSocket;
    std::atomic<bool> running;
    
    std::map<std::string, std::shared_ptr<ClientInfo>> clients;
    std::mutex clientsMutex;
    
    std::map<std::string, std::shared_ptr<ChatRoom>> chatRooms;
    std::mutex roomsMutex;
    
    std::thread acceptThread;
    std::vector<std::thread> clientThreads;
    
    std::atomic<int> totalConnections;
    std::atomic<int> totalMessages;
    std::atomic<int> activeConnections;
    
    std::string getCurrentTime() const {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S");
        return oss.str();
    }
    
    void acceptConnections() {
        while (running) {
            struct sockaddr_in clientAddr;
            socklen_t clientAddrLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket,
                                        (struct sockaddr*)&clientAddr,
                                        &clientAddrLen);
            
            if (clientSocket != INVALID_SOCKET) {
                std::string ipAddress = inet_ntoa(clientAddr.sin_addr);
                int clientPort = ntohs(clientAddr.sin_port);
                
                auto client = std::make_shared<ClientInfo>(
                    clientSocket, ipAddress, clientPort);
                
                {
                    std::lock_guard<std::mutex> lock(clientsMutex);
                    clients[client->id] = client;
                }
                
                totalConnections++;
                activeConnections++;
                
                std::cout << "[" << getCurrentTime() << "] Client connected: "
                         << client->id << " from " << ipAddress << ":" 
                         << clientPort << std::endl;
                
                // Send welcome message
                std::string welcome = "Welcome to the server! Your ID is: " 
                                    + client->id + "\n";
                send(clientSocket, welcome.c_str(), welcome.length(), 0);
                
                // Add to default room
                addClientToRoom(client->id, "general");
                
                // Broadcast join notification
                broadcastToRoom("general", 
                    "[SERVER] " + client->id + " has joined the chat\n",
                    client->id);
                
                // Start client handler thread
                clientThreads.emplace_back(&BroadcastServer::handleClient,
                                          this, client);
            }
        }
    }
    
    void handleClient(std::shared_ptr<ClientInfo> client) {
        char buffer[4096];
        
        while (running && client->active) {
            int bytesReceived = recv(client->socket, buffer, 
                                    sizeof(buffer) - 1, 0);
            
            if (bytesReceived > 0) {
                buffer[bytesReceived] = '\0';
                std::string message(buffer);
                
                client->lastActivity = system_clock::now();
                client->messagesReceived++;
                
                // Remove trailing newline
                if (!message.empty() && message.back() == '\n') {
                    message.pop_back();
                }
                
                if (!message.empty()) {
                    processMessage(client, message);
                }
                
            } else if (bytesReceived == 0) {
                // Client disconnected
                break;
            } else {
                // Error
                break;
            }
        }
        
        disconnectClient(client);
    }
    
    void processMessage(std::shared_ptr<ClientInfo> client,
                       const std::string& message) {
        // Check for commands
        if (message[0] == '/') {
            handleCommand(client, message);
        } else {
            // Regular message - broadcast to all rooms the client is in
            std::string formattedMsg = "[" + client->username + "] " 
                                      + message + "\n";
            
            auto rooms = getClientRooms(client->id);
            for (const auto& roomName : rooms) {
                broadcastToRoom(roomName, formattedMsg, "");
                
                auto room = getRoom(roomName);
                if (room) {
                    room->addToHistory(formattedMsg);
                }
            }
            
            totalMessages++;
        }
    }
    
    void handleCommand(std::shared_ptr<ClientInfo> client,
                      const std::string& command) {
        std::istringstream iss(command);
        std::string cmd;
        iss >> cmd;
        
        if (cmd == "/nick") {
            std::string newName;
            iss >> newName;
            
            if (!newName.empty()) {
                std::string oldName = client->username;
                client->username = newName;
                
                std::string notification = "[SERVER] " + oldName 
                    + " is now known as " + newName + "\n";
                
                auto rooms = getClientRooms(client->id);
                for (const auto& roomName : rooms) {
                    broadcastToRoom(roomName, notification, "");
                }
            }
            
        } else if (cmd == "/join") {
            std::string roomName;
            iss >> roomName;
            
            if (!roomName.empty()) {
                addClientToRoom(client->id, roomName);
                
                std::string msg = "You joined room: " + roomName + "\n";
                sendToClient(client->id, msg);
                
                broadcastToRoom(roomName,
                    "[SERVER] " + client->username + " joined the room\n",
                    client->id);
            }
            
        } else if (cmd == "/leave") {
            std::string roomName;
            iss >> roomName;
            
            if (!roomName.empty()) {
                removeClientFromRoom(client->id, roomName);
                
                std::string msg = "You left room: " + roomName + "\n";
                sendToClient(client->id, msg);
                
                broadcastToRoom(roomName,
                    "[SERVER] " + client->username + " left the room\n",
                    client->id);
            }
            
        } else if (cmd == "/rooms") {
            std::ostringstream oss;
            oss << "Available rooms:\n";
            
            std::lock_guard<std::mutex> lock(roomsMutex);
            for (const auto& pair : chatRooms) {
                oss << "  - " << pair.first << " (" 
                    << pair.second->getMemberCount() << " members)\n";
            }
            
            sendToClient(client->id, oss.str());
            
        } else if (cmd == "/users") {
            std::ostringstream oss;
            oss << "Connected users:\n";
            
            std::lock_guard<std::mutex> lock(clientsMutex);
            for (const auto& pair : clients) {
                if (pair.second->active) {
                    oss << "  - " << pair.second->username 
                        << " (" << pair.second->id << ")\n";
                }
            }
            
            sendToClient(client->id, oss.str());
            
        } else if (cmd == "/msg") {
            std::string targetId;
            iss >> targetId;
            
            std::string privateMsg;
            std::getline(iss, privateMsg);
            
            if (!targetId.empty() && !privateMsg.empty()) {
                std::string formattedMsg = "[PRIVATE from " 
                    + client->username + "]" + privateMsg + "\n";
                
                sendToClient(targetId, formattedMsg);
                sendToClient(client->id, 
                    "[PRIVATE to " + targetId + "]" + privateMsg + "\n");
            }
            
        } else if (cmd == "/help") {
            std::string help = 
                "Available commands:\n"
                "  /nick <name>     - Change your nickname\n"
                "  /join <room>     - Join a chat room\n"
                "  /leave <room>    - Leave a chat room\n"
                "  /rooms           - List all rooms\n"
                "  /users           - List all users\n"
                "  /msg <id> <msg>  - Send private message\n"
                "  /help            - Show this help\n"
                "  /quit            - Disconnect\n";
            
            sendToClient(client->id, help);
            
        } else if (cmd == "/quit") {
            client->active = false;
            
        } else {
            sendToClient(client->id, "Unknown command. Type /help for help.\n");
        }
    }
    
    void disconnectClient(std::shared_ptr<ClientInfo> client) {
        client->active = false;
        
        std::cout << "[" << getCurrentTime() << "] Client disconnected: "
                 << client->id << " (" << client->username << ")" << std::endl;
        
        // Remove from all rooms
        auto rooms = getClientRooms(client->id);
        for (const auto& roomName : rooms) {
            broadcastToRoom(roomName,
                "[SERVER] " + client->username + " has left the chat\n",
                client->id);
            
            removeClientFromRoom(client->id, roomName);
        }
        
        closesocket(client->socket);
        
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            clients.erase(client->id);
        }
        
        activeConnections--;
    }
    
    void addClientToRoom(const std::string& clientId,
                        const std::string& roomName) {
        std::lock_guard<std::mutex> lock(roomsMutex);
        
        if (chatRooms.find(roomName) == chatRooms.end()) {
            chatRooms[roomName] = std::make_shared<ChatRoom>(roomName);
        }
        
        chatRooms[roomName]->addMember(clientId);
        
        // Send recent history
        auto history = chatRooms[roomName]->getHistory(10);
        for (const auto& msg : history) {
            sendToClient(clientId, msg);
        }
    }
    
    void removeClientFromRoom(const std::string& clientId,
                             const std::string& roomName) {
        std::lock_guard<std::mutex> lock(roomsMutex);
        
        auto it = chatRooms.find(roomName);
        if (it != chatRooms.end()) {
            it->second->removeMember(clientId);
            
            // Remove empty rooms (except general)
            if (it->second->getMemberCount() == 0 && roomName != "general") {
                chatRooms.erase(it);
            }
        }
    }
    
    std::vector<std::string> getClientRooms(const std::string& clientId) const {
        std::vector<std::string> rooms;
        std::lock_guard<std::mutex> lock(roomsMutex);
        
        for (const auto& pair : chatRooms) {
            if (pair.second->isMember(clientId)) {
                rooms.push_back(pair.first);
            }
        }
        
        return rooms;
    }
    
    std::shared_ptr<ChatRoom> getRoom(const std::string& roomName) {
        std::lock_guard<std::mutex> lock(roomsMutex);
        
        auto it = chatRooms.find(roomName);
        return (it != chatRooms.end()) ? it->second : nullptr;
    }
    
public:
    BroadcastServer(int p) : port(p), running(false),
                            totalConnections(0), totalMessages(0),
                            activeConnections(0) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
        
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR,
                  (const char*)&opt, sizeof(opt));
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);
        
        bind(serverSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr));
        listen(serverSocket, 10);
        
        // Create default room
        chatRooms["general"] = std::make_shared<ChatRoom>("general");
    }
    
    ~BroadcastServer() {
        stop();
        closesocket(serverSocket);
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    void start() {
        running = true;
        acceptThread = std::thread(&BroadcastServer::acceptConnections, this);
        
        std::cout << "Broadcast Server started on port " << port << std::endl;
        std::cout << "Waiting for connections..." << std::endl;
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        
        // Disconnect all clients
        std::vector<std::string> clientIds;
        {
            std::lock_guard<std::mutex> lock(clientsMutex);
            for (const auto& pair : clients) {
                clientIds.push_back(pair.first);
            }
        }
        
        for (const auto& id : clientIds) {
            auto client = getClient(id);
            if (client) {
                disconnectClient(client);
            }
        }
        
        if (acceptThread.joinable()) {
            acceptThread.join();
        }
        
        for (auto& thread : clientThreads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        std::cout << "Server stopped" << std::endl;
    }
    
    void broadcastToAll(const std::string& message,
                       const std::string& excludeId = "") {
        std::lock_guard<std::mutex> lock(clientsMutex);
        
        for (const auto& pair : clients) {
            if (pair.second->active && pair.first != excludeId) {
                send(pair.second->socket, message.c_str(), 
                     message.length(), 0);
                pair.second->messagesSent++;
            }
        }
    }
    
    void broadcastToRoom(const std::string& roomName,
                        const std::string& message,
                        const std::string& excludeId = "") {
        auto room = getRoom(roomName);
        if (!room) return;
        
        auto members = room->getMembers();
        
        for (const auto& clientId : members) {
            if (clientId != excludeId) {
                sendToClient(clientId, message);
            }
        }
    }
    
    void sendToClient(const std::string& clientId,
                     const std::string& message) {
        auto client = getClient(clientId);
        if (client && client->active) {
            send(client->socket, message.c_str(), message.length(), 0);
            client->messagesSent++;
        }
    }
    
    std::shared_ptr<ClientInfo> getClient(const std::string& id) {
        std::lock_guard<std::mutex> lock(clientsMutex);
        
        auto it = clients.find(id);
        return (it != clients.end()) ? it->second : nullptr;
    }
    
    void printStatistics() {
        std::cout << "\n=== Server Statistics ===" << std::endl;
        std::cout << "Active Connections: " << activeConnections.load() << std::endl;
        std::cout << "Total Connections: " << totalConnections.load() << std::endl;
        std::cout << "Total Messages: " << totalMessages.load() << std::endl;
        std::cout << "Chat Rooms: " << chatRooms.size() << std::endl;
        std::cout << std::endl;
    }
    
    void printClients() {
        std::lock_guard<std::mutex> lock(clientsMutex);
        
        std::cout << "\n=== Connected Clients ===" << std::endl;
        std::cout << std::string(100, '-') << std::endl;
        std::cout << std::left
                 << std::setw(15) << "ID"
                 << std::setw(20) << "Username"
                 << std::setw(20) << "IP Address"
                 << std::setw(15) << "Connected"
                 << std::setw(10) << "Messages"
                 << std::endl;
        std::cout << std::string(100, '-') << std::endl;
        
        for (const auto& pair : clients) {
            if (pair.second->active) {
                std::cout << std::left
                         << std::setw(15) << pair.second->id
                         << std::setw(20) << pair.second->username
                         << std::setw(20) << pair.second->ipAddress
                         << std::setw(15) << pair.second->getConnectionDuration()
                         << std::setw(10) << pair.second->messagesReceived.load()
                         << std::endl;
            }
        }
        
        std::cout << std::string(100, '-') << std::endl;
        std::cout << std::endl;
    }
    
    void printRooms() {
        std::lock_guard<std::mutex> lock(roomsMutex);
        
        std::cout << "\n=== Chat Rooms ===" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        for (const auto& pair : chatRooms) {
            std::cout << pair.first << " (" << pair.second->getMemberCount() 
                     << " members)" << std::endl;
            
            auto members = pair.second->getMembers();
            for (const auto& memberId : members) {
                auto client = getClient(memberId);
                if (client) {
                    std::cout << "  - " << client->username << std::endl;
                }
            }
        }
        
        std::cout << std::string(60, '-') << std::endl;
        std::cout << std::endl;
    }
};

// ============================================================================
// SIMPLE TCP CLIENT FOR TESTING
// ============================================================================

class SimpleChatClient {
private:
    std::string serverAddress;
    int serverPort;
    SOCKET clientSocket;
    std::atomic<bool> running;
    std::thread receiveThread;
    
    void receiveMessages() {
        char buffer[4096];
        
        while (running) {
            int bytesReceived = recv(clientSocket, buffer, 
                                    sizeof(buffer) - 1, 0);
            
            if (bytesReceived > 0) {
                buffer[bytesReceived] = '\0';
                std::cout << buffer;
                std::cout.flush();
            } else {
                break;
            }
        }
    }
    
public:
    SimpleChatClient(const std::string& addr, int port)
        : serverAddress(addr), serverPort(port), running(false) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~SimpleChatClient() {
        disconnect();
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool connect() {
        clientSocket = socket(AF_INET, SOCK_STREAM, 0);
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        serverAddr.sin_addr.s_addr = inet_addr(serverAddress.c_str());
        
        if (::connect(clientSocket, (struct sockaddr*)&serverAddr,
                     sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Connection failed" << std::endl;
            return false;
        }
        
        running = true;
        receiveThread = std::thread(&SimpleChatClient::receiveMessages, this);
        
        std::cout << "Connected to server" << std::endl;
        return true;
    }
    
    void disconnect() {
        running = false;
        
        if (receiveThread.joinable()) {
            receiveThread.join();
        }
        
        closesocket(clientSocket);
    }
    
    void sendMessage(const std::string& message) {
        std::string msg = message + "\n";
        send(clientSocket, msg.c_str(), msg.length(), 0);
    }
    
    void run() {
        std::string input;
        
        while (running) {
            std::getline(std::cin, input);
            
            if (input == "/quit") {
                sendMessage(input);
                break;
            }
            
            if (!input.empty()) {
                sendMessage(input);
            }
        }
    }
};

// ============================================================================
// MAIN PROGRAM
// ============================================================================

void runServer() {
    std::cout << "=== Broadcast Chat Server ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Enter port number (default 8080): ";
    std::string portStr;
    std::getline(std::cin, portStr);
    
    int port = portStr.empty() ? 8080 : std::stoi(portStr);
    
    BroadcastServer server(port);
    server.start();
    
    std::cout << "\nServer commands:" << std::endl;
    std::cout << "  stats  - Show statistics" << std::endl;
    std::cout << "  clients - Show connected clients" << std::endl;
    std::cout << "  rooms  - Show chat rooms" << std::endl;
    std::cout << "  quit   - Stop server" << std::endl;
    
    std::string command;
    while (std::getline(std::cin, command)) {
        if (command == "quit") {
            break;
        } else if (command == "stats") {
            server.printStatistics();
        } else if (command == "clients") {
            server.printClients();
        } else if (command == "rooms") {
            server.printRooms();
        }
    }
    
    server.stop();
}

void runClient() {
    std::cout << "=== Chat Client ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Server address (default 127.0.0.1): ";
    std::string address;
    std::getline(std::cin, address);
    if (address.empty()) address = "127.0.0.1";
    
    std::cout << "Server port (default 8080): ";
    std::string portStr;
    std::getline(std::cin, portStr);
    int port = portStr.empty() ? 8080 : std::stoi(portStr);
    
    SimpleChatClient client(address, port);
    
    if (client.connect()) {
        std::cout << "\nType /help for available commands" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        client.run();
    }
}

int main(int argc, char* argv[]) {
    std::cout << "=== TCP Broadcast Server & Client ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "server") {
            int port = (argc > 2) ? std::stoi(argv[2]) : 8080;
            BroadcastServer server(port);
            server.start();
            
            std::cout << "Press Enter to stop server..." << std::endl;
            std::cin.get();
            
            server.stop();
            return 0;
        } else if (mode == "client") {
            std::string addr = (argc > 2) ? argv[2] : "127.0.0.1";
            int port = (argc > 3) ? std::stoi(argv[3]) : 8080;
            
            SimpleChatClient client(addr, port);
            if (client.connect()) {
                client.run();
            }
            return 0;
        }
    }
    
    std::cout << "1. Run as server" << std::endl;
    std::cout << "2. Run as client" << std::endl;
    std::cout << "Choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        runServer();
    } else if (choice == 2) {
        runClient();
    }
    
    return 0;
}