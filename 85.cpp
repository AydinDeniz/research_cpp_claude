#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <queue>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <map>
#include <functional>
#include <cstring>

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

namespace fs = std::filesystem;

// Message structure
struct Message {
    std::string id;
    std::string topic;
    std::string content;
    long long timestamp;
    int priority;
    std::string producerId;
    
    Message(const std::string& t = "", const std::string& c = "", 
            int p = 0, const std::string& prodId = "")
        : topic(t), content(c), priority(p), producerId(prodId) {
        timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        id = generateId();
    }
    
    std::string generateId() const {
        std::ostringstream oss;
        oss << timestamp << "-" << rand() % 10000;
        return oss.str();
    }
    
    std::string serialize() const {
        std::ostringstream oss;
        oss << id << "|"
            << topic << "|"
            << content << "|"
            << timestamp << "|"
            << priority << "|"
            << producerId;
        return oss.str();
    }
    
    static Message deserialize(const std::string& data) {
        std::istringstream iss(data);
        std::string part;
        std::vector<std::string> parts;
        
        while (std::getline(iss, part, '|')) {
            parts.push_back(part);
        }
        
        if (parts.size() >= 6) {
            Message msg;
            msg.id = parts[0];
            msg.topic = parts[1];
            msg.content = parts[2];
            msg.timestamp = std::stoll(parts[3]);
            msg.priority = std::stoi(parts[4]);
            msg.producerId = parts[5];
            return msg;
        }
        
        return Message();
    }
    
    bool operator<(const Message& other) const {
        return priority < other.priority; // Higher priority first in priority_queue
    }
};

// File-based Message Queue
class FileMessageQueue {
private:
    std::string queueDir;
    std::string topic;
    std::mutex fileMutex;
    std::atomic<int> messageCount;
    
    std::string getQueueFilePath() const {
        return queueDir + "/" + topic + "_queue.txt";
    }
    
    std::string getProcessedFilePath() const {
        return queueDir + "/" + topic + "_processed.txt";
    }
    
public:
    FileMessageQueue(const std::string& dir, const std::string& t)
        : queueDir(dir), topic(t), messageCount(0) {
        if (!fs::exists(queueDir)) {
            fs::create_directories(queueDir);
        }
    }
    
    void enqueue(const Message& msg) {
        std::lock_guard<std::mutex> lock(fileMutex);
        
        std::ofstream file(getQueueFilePath(), std::ios::app);
        if (file.is_open()) {
            file << msg.serialize() << std::endl;
            file.close();
            messageCount++;
        }
    }
    
    bool dequeue(Message& msg) {
        std::lock_guard<std::mutex> lock(fileMutex);
        
        std::ifstream inFile(getQueueFilePath());
        if (!inFile.is_open()) {
            return false;
        }
        
        std::vector<std::string> lines;
        std::string line;
        bool found = false;
        
        while (std::getline(inFile, line)) {
            if (!found && !line.empty()) {
                msg = Message::deserialize(line);
                found = true;
                messageCount--;
            } else {
                lines.push_back(line);
            }
        }
        inFile.close();
        
        if (found) {
            // Rewrite file without the dequeued message
            std::ofstream outFile(getQueueFilePath());
            for (const auto& l : lines) {
                outFile << l << std::endl;
            }
            outFile.close();
            
            // Log processed message
            std::ofstream processedFile(getProcessedFilePath(), std::ios::app);
            processedFile << msg.serialize() << std::endl;
            processedFile.close();
        }
        
        return found;
    }
    
    int size() const {
        return messageCount.load();
    }
    
    void clear() {
        std::lock_guard<std::mutex> lock(fileMutex);
        std::ofstream file(getQueueFilePath(), std::ios::trunc);
        file.close();
        messageCount = 0;
    }
};

// In-Memory Message Queue with Priority
class InMemoryMessageQueue {
private:
    std::priority_queue<Message> queue;
    std::mutex queueMutex;
    std::condition_variable cv;
    std::atomic<bool> running;
    std::atomic<int> totalEnqueued;
    std::atomic<int> totalDequeued;
    
public:
    InMemoryMessageQueue() 
        : running(true), totalEnqueued(0), totalDequeued(0) {}
    
    void enqueue(const Message& msg) {
        {
            std::lock_guard<std::mutex> lock(queueMutex);
            queue.push(msg);
            totalEnqueued++;
        }
        cv.notify_one();
    }
    
    bool dequeue(Message& msg, int timeoutMs = -1) {
        std::unique_lock<std::mutex> lock(queueMutex);
        
        if (timeoutMs < 0) {
            cv.wait(lock, [this] { return !queue.empty() || !running; });
        } else {
            cv.wait_for(lock, std::chrono::milliseconds(timeoutMs),
                       [this] { return !queue.empty() || !running; });
        }
        
        if (!queue.empty()) {
            msg = queue.top();
            queue.pop();
            totalDequeued++;
            return true;
        }
        
        return false;
    }
    
    size_t size() const {
        std::lock_guard<std::mutex> lock(queueMutex);
        return queue.size();
    }
    
    void stop() {
        running = false;
        cv.notify_all();
    }
    
    bool isEmpty() const {
        std::lock_guard<std::mutex> lock(queueMutex);
        return queue.empty();
    }
    
    int getTotalEnqueued() const { return totalEnqueued.load(); }
    int getTotalDequeued() const { return totalDequeued.load(); }
};

// Message Broker (supports multiple topics)
class MessageBroker {
private:
    std::map<std::string, InMemoryMessageQueue*> queues;
    std::mutex brokerMutex;
    std::atomic<bool> running;
    
    // Statistics
    std::atomic<int> totalMessages;
    std::atomic<int> totalProducers;
    std::atomic<int> totalConsumers;
    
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
    MessageBroker() 
        : running(true), totalMessages(0), totalProducers(0), totalConsumers(0) {}
    
    ~MessageBroker() {
        stop();
        for (auto& pair : queues) {
            delete pair.second;
        }
    }
    
    void createTopic(const std::string& topic) {
        std::lock_guard<std::mutex> lock(brokerMutex);
        if (queues.find(topic) == queues.end()) {
            queues[topic] = new InMemoryMessageQueue();
            std::cout << "[" << getCurrentTime() << "] Topic created: " 
                     << topic << std::endl;
        }
    }
    
    void publish(const std::string& topic, const Message& msg) {
        std::lock_guard<std::mutex> lock(brokerMutex);
        
        if (queues.find(topic) == queues.end()) {
            createTopic(topic);
        }
        
        queues[topic]->enqueue(msg);
        totalMessages++;
        
        std::cout << "[" << getCurrentTime() << "] Published to '" << topic 
                 << "' from " << msg.producerId 
                 << " (Priority: " << msg.priority << "): " 
                 << msg.content << std::endl;
    }
    
    bool consume(const std::string& topic, Message& msg, int timeoutMs = -1) {
        InMemoryMessageQueue* queue = nullptr;
        
        {
            std::lock_guard<std::mutex> lock(brokerMutex);
            if (queues.find(topic) != queues.end()) {
                queue = queues[topic];
            }
        }
        
        if (queue && queue->dequeue(msg, timeoutMs)) {
            std::cout << "[" << getCurrentTime() << "] Consumed from '" << topic 
                     << "': " << msg.content << std::endl;
            return true;
        }
        
        return false;
    }
    
    size_t getQueueSize(const std::string& topic) const {
        std::lock_guard<std::mutex> lock(brokerMutex);
        auto it = queues.find(topic);
        if (it != queues.end()) {
            return it->second->size();
        }
        return 0;
    }
    
    std::vector<std::string> getTopics() const {
        std::lock_guard<std::mutex> lock(brokerMutex);
        std::vector<std::string> topics;
        for (const auto& pair : queues) {
            topics.push_back(pair.first);
        }
        return topics;
    }
    
    void stop() {
        running = false;
        std::lock_guard<std::mutex> lock(brokerMutex);
        for (auto& pair : queues) {
            pair.second->stop();
        }
    }
    
    void printStatistics() const {
        std::cout << "\n=== Message Broker Statistics ===" << std::endl;
        std::cout << "Total Messages: " << totalMessages.load() << std::endl;
        std::cout << "Active Topics: " << queues.size() << std::endl;
        
        std::lock_guard<std::mutex> lock(brokerMutex);
        for (const auto& pair : queues) {
            std::cout << "  Topic '" << pair.first << "': "
                     << pair.second->size() << " messages pending, "
                     << pair.second->getTotalEnqueued() << " enqueued, "
                     << pair.second->getTotalDequeued() << " dequeued"
                     << std::endl;
        }
        std::cout << std::endl;
    }
    
    void incrementProducers() { totalProducers++; }
    void incrementConsumers() { totalConsumers++; }
};

// Producer
class Producer {
private:
    std::string id;
    MessageBroker& broker;
    std::atomic<bool> running;
    std::atomic<int> messagesSent;
    
public:
    Producer(const std::string& producerId, MessageBroker& b)
        : id(producerId), broker(b), running(false), messagesSent(0) {
        broker.incrementProducers();
    }
    
    void start(const std::string& topic, int messageCount, int delayMs = 100) {
        running = true;
        
        for (int i = 0; i < messageCount && running; i++) {
            std::ostringstream content;
            content << "Message #" << (i + 1) << " from " << id;
            
            int priority = rand() % 10; // Random priority 0-9
            Message msg(topic, content.str(), priority, id);
            
            broker.publish(topic, msg);
            messagesSent++;
            
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
        }
        
        running = false;
    }
    
    void stop() {
        running = false;
    }
    
    int getMessagesSent() const {
        return messagesSent.load();
    }
};

// Consumer
class Consumer {
private:
    std::string id;
    MessageBroker& broker;
    std::atomic<bool> running;
    std::atomic<int> messagesReceived;
    std::function<void(const Message&)> callback;
    
public:
    Consumer(const std::string& consumerId, MessageBroker& b,
             std::function<void(const Message&)> cb = nullptr)
        : id(consumerId), broker(b), running(false), messagesReceived(0),
          callback(cb) {
        broker.incrementConsumers();
    }
    
    void start(const std::string& topic, int maxMessages = -1) {
        running = true;
        int count = 0;
        
        while (running && (maxMessages < 0 || count < maxMessages)) {
            Message msg;
            if (broker.consume(topic, msg, 1000)) {
                messagesReceived++;
                count++;
                
                if (callback) {
                    callback(msg);
                }
                
                // Simulate processing time
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
        
        running = false;
    }
    
    void stop() {
        running = false;
    }
    
    int getMessagesReceived() const {
        return messagesReceived.load();
    }
};

// Socket-based Message Queue Server
class SocketMessageQueueServer {
private:
    MessageBroker& broker;
    int port;
    SOCKET serverSocket;
    std::atomic<bool> running;
    std::vector<std::thread> threads;
    
    void handleClient(SOCKET clientSocket) {
        char buffer[4096];
        int bytesReceived;
        
        while (running && (bytesReceived = recv(clientSocket, buffer, 
                                               sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            std::string command(buffer);
            
            std::istringstream iss(command);
            std::string action;
            iss >> action;
            
            std::string response;
            
            if (action == "PUBLISH") {
                std::string topic;
                int priority;
                std::string content;
                
                iss >> topic >> priority;
                std::getline(iss, content);
                content = content.substr(1); // Remove leading space
                
                Message msg(topic, content, priority, "SOCKET-CLIENT");
                broker.publish(topic, msg);
                
                response = "OK|Message published\n";
                
            } else if (action == "CONSUME") {
                std::string topic;
                iss >> topic;
                
                Message msg;
                if (broker.consume(topic, msg, 5000)) {
                    response = "MESSAGE|" + msg.serialize() + "\n";
                } else {
                    response = "EMPTY|No messages available\n";
                }
                
            } else if (action == "SIZE") {
                std::string topic;
                iss >> topic;
                
                size_t size = broker.getQueueSize(topic);
                response = "SIZE|" + std::to_string(size) + "\n";
                
            } else if (action == "TOPICS") {
                auto topics = broker.getTopics();
                response = "TOPICS|";
                for (size_t i = 0; i < topics.size(); i++) {
                    response += topics[i];
                    if (i < topics.size() - 1) response += ",";
                }
                response += "\n";
                
            } else {
                response = "ERROR|Unknown command\n";
            }
            
            send(clientSocket, response.c_str(), response.length(), 0);
        }
        
        closesocket(clientSocket);
    }
    
    void acceptConnections() {
        while (running) {
            struct sockaddr_in clientAddr;
            socklen_t clientAddrLen = sizeof(clientAddr);
            
            SOCKET clientSocket = accept(serverSocket, 
                                        (struct sockaddr*)&clientAddr,
                                        &clientAddrLen);
            
            if (clientSocket != INVALID_SOCKET) {
                std::cout << "New socket client connected" << std::endl;
                threads.emplace_back(&SocketMessageQueueServer::handleClient,
                                   this, clientSocket);
            }
        }
    }
    
public:
    SocketMessageQueueServer(MessageBroker& b, int p)
        : broker(b), port(p), running(false) {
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
    }
    
    ~SocketMessageQueueServer() {
        stop();
        closesocket(serverSocket);
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    void start() {
        running = true;
        std::cout << "Socket server listening on port " << port << std::endl;
        threads.emplace_back(&SocketMessageQueueServer::acceptConnections, this);
    }
    
    void stop() {
        running = false;
        for (auto& thread : threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
    }
};

// Demo functions
void demonstrateBasicQueue() {
    std::cout << "=== Basic Message Queue Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    MessageBroker broker;
    broker.createTopic("orders");
    
    // Create producers
    std::vector<std::thread> producerThreads;
    for (int i = 0; i < 3; i++) {
        producerThreads.emplace_back([&broker, i]() {
            Producer producer("PRODUCER-" + std::to_string(i), broker);
            producer.start("orders", 5, 200);
        });
    }
    
    // Create consumers
    std::vector<std::thread> consumerThreads;
    for (int i = 0; i < 2; i++) {
        consumerThreads.emplace_back([&broker, i]() {
            Consumer consumer("CONSUMER-" + std::to_string(i), broker);
            consumer.start("orders", 8);
        });
    }
    
    // Wait for completion
    for (auto& thread : producerThreads) {
        thread.join();
    }
    
    std::this_thread::sleep_for(std::chrono::seconds(2));
    
    for (auto& thread : consumerThreads) {
        thread.join();
    }
    
    broker.printStatistics();
}

void demonstrateMultiTopic() {
    std::cout << "\n=== Multi-Topic Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    MessageBroker broker;
    
    std::vector<std::string> topics = {"notifications", "analytics", "logs"};
    
    // Create producers for different topics
    std::vector<std::thread> threads;
    
    for (const auto& topic : topics) {
        threads.emplace_back([&broker, topic]() {
            Producer producer("PROD-" + topic, broker);
            producer.start(topic, 3, 150);
        });
    }
    
    // Create consumers for each topic
    for (const auto& topic : topics) {
        threads.emplace_back([&broker, topic]() {
            Consumer consumer("CONS-" + topic, broker,
                [topic](const Message& msg) {
                    std::cout << "  [" << topic << "] Processed: " 
                             << msg.content << std::endl;
                });
            consumer.start(topic, 3);
        });
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    broker.printStatistics();
}

void demonstrateFileQueue() {
    std::cout << "\n=== File-Based Queue Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    FileMessageQueue fileQueue("./queue_data", "persistent");
    
    // Enqueue messages
    for (int i = 0; i < 5; i++) {
        Message msg("persistent", "Persistent message " + std::to_string(i), i);
        fileQueue.enqueue(msg);
        std::cout << "Enqueued: " << msg.content << std::endl;
    }
    
    std::cout << "\nQueue size: " << fileQueue.size() << std::endl;
    
    // Dequeue messages
    std::cout << "\nDequeuing messages:" << std::endl;
    Message msg;
    while (fileQueue.dequeue(msg)) {
        std::cout << "Dequeued: " << msg.content 
                 << " (Priority: " << msg.priority << ")" << std::endl;
    }
    
    std::cout << "\nQueue size after dequeue: " << fileQueue.size() << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "=== Message Queue System ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    srand(time(nullptr));
    
    if (argc > 1 && std::string(argv[1]) == "server") {
        int port = (argc > 2) ? std::stoi(argv[2]) : 9090;
        
        MessageBroker broker;
        SocketMessageQueueServer server(broker, port);
        server.start();
        
        std::cout << "\nPress Enter to show statistics, 'q' to quit..." << std::endl;
        std::string input;
        while (std::getline(std::cin, input)) {
            if (input == "q") break;
            broker.printStatistics();
        }
        
        server.stop();
        
    } else {
        // Run demonstrations
        demonstrateBasicQueue();
        demonstrateMultiTopic();
        demonstrateFileQueue();
        
        std::cout << "\n=== All demonstrations completed! ===" << std::endl;
        std::cout << "\nTo run socket server mode:" << std::endl;
        std::cout << "  " << argv[0] << " server [port]" << std::endl;
    }
    
    return 0;
}