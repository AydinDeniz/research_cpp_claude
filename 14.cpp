// ============================================
// JSON PARSER FOR NETWORK SOCKET DATA
// ============================================

#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <memory>
#include <cstring>
#include <thread>
#include <chrono>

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

// ============================================
// JSON VALUE TYPES
// ============================================

enum class JSONType {
    NULL_TYPE,
    BOOLEAN,
    NUMBER,
    STRING,
    ARRAY,
    OBJECT
};

class JSONValue {
public:
    virtual ~JSONValue() = default;
    virtual JSONType getType() const = 0;
    virtual std::string toString() const = 0;
    virtual void print(int indent = 0) const = 0;
};

class JSONNull : public JSONValue {
public:
    JSONType getType() const override { return JSONType::NULL_TYPE; }
    std::string toString() const override { return "null"; }
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << "null";
    }
};

class JSONBoolean : public JSONValue {
private:
    bool value;
public:
    JSONBoolean(bool val) : value(val) {}
    bool getValue() const { return value; }
    JSONType getType() const override { return JSONType::BOOLEAN; }
    std::string toString() const override { return value ? "true" : "false"; }
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << (value ? "true" : "false");
    }
};

class JSONNumber : public JSONValue {
private:
    double value;
public:
    JSONNumber(double val) : value(val) {}
    double getValue() const { return value; }
    JSONType getType() const override { return JSONType::NUMBER; }
    std::string toString() const override {
        std::ostringstream oss;
        oss << value;
        return oss.str();
    }
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << value;
    }
};

class JSONString : public JSONValue {
private:
    std::string value;
public:
    JSONString(const std::string& val) : value(val) {}
    const std::string& getValue() const { return value; }
    JSONType getType() const override { return JSONType::STRING; }
    std::string toString() const override { return "\"" + value + "\""; }
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << "\"" << value << "\"";
    }
};

class JSONArray : public JSONValue {
private:
    std::vector<std::shared_ptr<JSONValue>> values;
public:
    void add(std::shared_ptr<JSONValue> value) {
        values.push_back(value);
    }
    
    size_t size() const { return values.size(); }
    
    std::shared_ptr<JSONValue> get(size_t index) const {
        if (index < values.size()) {
            return values[index];
        }
        return nullptr;
    }
    
    JSONType getType() const override { return JSONType::ARRAY; }
    
    std::string toString() const override {
        std::ostringstream oss;
        oss << "[";
        for (size_t i = 0; i < values.size(); i++) {
            if (i > 0) oss << ", ";
            oss << values[i]->toString();
        }
        oss << "]";
        return oss.str();
    }
    
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << "[\n";
        for (size_t i = 0; i < values.size(); i++) {
            values[i]->print(indent + 2);
            if (i < values.size() - 1) std::cout << ",";
            std::cout << "\n";
        }
        std::cout << std::string(indent, ' ') << "]";
    }
};

class JSONObject : public JSONValue {
private:
    std::map<std::string, std::shared_ptr<JSONValue>> values;
public:
    void set(const std::string& key, std::shared_ptr<JSONValue> value) {
        values[key] = value;
    }
    
    std::shared_ptr<JSONValue> get(const std::string& key) const {
        auto it = values.find(key);
        if (it != values.end()) {
            return it->second;
        }
        return nullptr;
    }
    
    bool has(const std::string& key) const {
        return values.find(key) != values.end();
    }
    
    const std::map<std::string, std::shared_ptr<JSONValue>>& getAll() const {
        return values;
    }
    
    JSONType getType() const override { return JSONType::OBJECT; }
    
    std::string toString() const override {
        std::ostringstream oss;
        oss << "{";
        bool first = true;
        for (const auto& pair : values) {
            if (!first) oss << ", ";
            oss << "\"" << pair.first << "\": " << pair.second->toString();
            first = false;
        }
        oss << "}";
        return oss.str();
    }
    
    void print(int indent = 0) const override {
        std::cout << std::string(indent, ' ') << "{\n";
        bool first = true;
        for (const auto& pair : values) {
            if (!first) std::cout << ",\n";
            std::cout << std::string(indent + 2, ' ') << "\"" << pair.first << "\": ";
            if (pair.second->getType() == JSONType::OBJECT || 
                pair.second->getType() == JSONType::ARRAY) {
                std::cout << "\n";
                pair.second->print(indent + 2);
            } else {
                pair.second->print(0);
            }
            first = false;
        }
        std::cout << "\n" << std::string(indent, ' ') << "}";
    }
};

// ============================================
// JSON PARSER
// ============================================

class JSONParser {
private:
    std::string json;
    size_t pos;
    
    void skipWhitespace() {
        while (pos < json.length() && std::isspace(json[pos])) {
            pos++;
        }
    }
    
    char peek() {
        skipWhitespace();
        if (pos < json.length()) {
            return json[pos];
        }
        return '\0';
    }
    
    char get() {
        skipWhitespace();
        if (pos < json.length()) {
            return json[pos++];
        }
        return '\0';
    }
    
    bool expect(char c) {
        skipWhitespace();
        if (pos < json.length() && json[pos] == c) {
            pos++;
            return true;
        }
        return false;
    }
    
    std::string parseString() {
        if (!expect('"')) {
            throw std::runtime_error("Expected '\"'");
        }
        
        std::string result;
        while (pos < json.length() && json[pos] != '"') {
            if (json[pos] == '\\') {
                pos++;
                if (pos >= json.length()) break;
                
                switch (json[pos]) {
                    case 'n': result += '\n'; break;
                    case 't': result += '\t'; break;
                    case 'r': result += '\r'; break;
                    case '"': result += '"'; break;
                    case '\\': result += '\\'; break;
                    default: result += json[pos];
                }
                pos++;
            } else {
                result += json[pos++];
            }
        }
        
        if (!expect('"')) {
            throw std::runtime_error("Expected closing '\"'");
        }
        
        return result;
    }
    
    double parseNumber() {
        size_t start = pos;
        
        if (json[pos] == '-') pos++;
        
        while (pos < json.length() && std::isdigit(json[pos])) {
            pos++;
        }
        
        if (pos < json.length() && json[pos] == '.') {
            pos++;
            while (pos < json.length() && std::isdigit(json[pos])) {
                pos++;
            }
        }
        
        if (pos < json.length() && (json[pos] == 'e' || json[pos] == 'E')) {
            pos++;
            if (pos < json.length() && (json[pos] == '+' || json[pos] == '-')) {
                pos++;
            }
            while (pos < json.length() && std::isdigit(json[pos])) {
                pos++;
            }
        }
        
        return std::stod(json.substr(start, pos - start));
    }
    
    std::shared_ptr<JSONValue> parseValue() {
        char c = peek();
        
        if (c == '"') {
            return std::make_shared<JSONString>(parseString());
        } else if (c == '{') {
            return parseObject();
        } else if (c == '[') {
            return parseArray();
        } else if (c == 't' || c == 'f') {
            return parseBoolean();
        } else if (c == 'n') {
            return parseNull();
        } else if (c == '-' || std::isdigit(c)) {
            return std::make_shared<JSONNumber>(parseNumber());
        }
        
        throw std::runtime_error("Unexpected character: " + std::string(1, c));
    }
    
    std::shared_ptr<JSONObject> parseObject() {
        if (!expect('{')) {
            throw std::runtime_error("Expected '{'");
        }
        
        auto obj = std::make_shared<JSONObject>();
        
        if (peek() == '}') {
            expect('}');
            return obj;
        }
        
        while (true) {
            std::string key = parseString();
            
            if (!expect(':')) {
                throw std::runtime_error("Expected ':'");
            }
            
            auto value = parseValue();
            obj->set(key, value);
            
            if (expect('}')) {
                break;
            }
            
            if (!expect(',')) {
                throw std::runtime_error("Expected ',' or '}'");
            }
        }
        
        return obj;
    }
    
    std::shared_ptr<JSONArray> parseArray() {
        if (!expect('[')) {
            throw std::runtime_error("Expected '['");
        }
        
        auto arr = std::make_shared<JSONArray>();
        
        if (peek() == ']') {
            expect(']');
            return arr;
        }
        
        while (true) {
            arr->add(parseValue());
            
            if (expect(']')) {
                break;
            }
            
            if (!expect(',')) {
                throw std::runtime_error("Expected ',' or ']'");
            }
        }
        
        return arr;
    }
    
    std::shared_ptr<JSONBoolean> parseBoolean() {
        if (json.substr(pos, 4) == "true") {
            pos += 4;
            return std::make_shared<JSONBoolean>(true);
        } else if (json.substr(pos, 5) == "false") {
            pos += 5;
            return std::make_shared<JSONBoolean>(false);
        }
        throw std::runtime_error("Expected boolean value");
    }
    
    std::shared_ptr<JSONNull> parseNull() {
        if (json.substr(pos, 4) == "null") {
            pos += 4;
            return std::make_shared<JSONNull>();
        }
        throw std::runtime_error("Expected null");
    }
    
public:
    JSONParser(const std::string& jsonStr) : json(jsonStr), pos(0) {}
    
    std::shared_ptr<JSONValue> parse() {
        return parseValue();
    }
};

// ============================================
// FIELD EXTRACTOR
// ============================================

class JSONFieldExtractor {
public:
    // Extract string field
    static std::string getString(std::shared_ptr<JSONValue> root, const std::string& path) {
        auto value = getField(root, path);
        if (value && value->getType() == JSONType::STRING) {
            return std::static_pointer_cast<JSONString>(value)->getValue();
        }
        return "";
    }
    
    // Extract number field
    static double getNumber(std::shared_ptr<JSONValue> root, const std::string& path) {
        auto value = getField(root, path);
        if (value && value->getType() == JSONType::NUMBER) {
            return std::static_pointer_cast<JSONNumber>(value)->getValue();
        }
        return 0.0;
    }
    
    // Extract boolean field
    static bool getBoolean(std::shared_ptr<JSONValue> root, const std::string& path) {
        auto value = getField(root, path);
        if (value && value->getType() == JSONType::BOOLEAN) {
            return std::static_pointer_cast<JSONBoolean>(value)->getValue();
        }
        return false;
    }
    
    // Extract array field
    static std::shared_ptr<JSONArray> getArray(std::shared_ptr<JSONValue> root, const std::string& path) {
        auto value = getField(root, path);
        if (value && value->getType() == JSONType::ARRAY) {
            return std::static_pointer_cast<JSONArray>(value);
        }
        return nullptr;
    }
    
    // Extract object field
    static std::shared_ptr<JSONObject> getObject(std::shared_ptr<JSONValue> root, const std::string& path) {
        auto value = getField(root, path);
        if (value && value->getType() == JSONType::OBJECT) {
            return std::static_pointer_cast<JSONObject>(value);
        }
        return nullptr;
    }
    
private:
    // Navigate through nested fields using dot notation (e.g., "user.address.city")
    static std::shared_ptr<JSONValue> getField(std::shared_ptr<JSONValue> root, const std::string& path) {
        if (!root) return nullptr;
        
        std::istringstream pathStream(path);
        std::string segment;
        std::shared_ptr<JSONValue> current = root;
        
        while (std::getline(pathStream, segment, '.')) {
            if (current->getType() == JSONType::OBJECT) {
                auto obj = std::static_pointer_cast<JSONObject>(current);
                current = obj->get(segment);
                if (!current) return nullptr;
            } else if (current->getType() == JSONType::ARRAY) {
                try {
                    size_t index = std::stoul(segment);
                    auto arr = std::static_pointer_cast<JSONArray>(current);
                    current = arr->get(index);
                    if (!current) return nullptr;
                } catch (...) {
                    return nullptr;
                }
            } else {
                return nullptr;
            }
        }
        
        return current;
    }
};

// ============================================
// NETWORK SOCKET JSON RECEIVER
// ============================================

class JSONSocketReceiver {
private:
    SOCKET serverSocket;
    SOCKET clientSocket;
    int port;
    
    void initializeWinsock() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            throw std::runtime_error("WSAStartup failed");
        }
#endif
    }
    
    void cleanupWinsock() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
public:
    JSONSocketReceiver(int p = 8080) : port(p), serverSocket(INVALID_SOCKET), 
                                        clientSocket(INVALID_SOCKET) {
        initializeWinsock();
    }
    
    ~JSONSocketReceiver() {
        stop();
        cleanupWinsock();
    }
    
    bool start() {
        serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "Socket creation failed" << std::endl;
            return false;
        }
        
        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, 
                   reinterpret_cast<const char*>(&opt), sizeof(opt));
        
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
        
        if (listen(serverSocket, 1) == SOCKET_ERROR) {
            std::cerr << "Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }
        
        std::cout << "Server listening on port " << port << "..." << std::endl;
        return true;
    }
    
    bool acceptClient() {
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
        std::cout << "Client connected from " << clientIP << std::endl;
        
        return true;
    }
    
    std::string receiveJSON() {
        if (clientSocket == INVALID_SOCKET) {
            return "";
        }
        
        char buffer[4096];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            return std::string(buffer);
        } else if (bytesReceived == 0) {
            std::cout << "Client disconnected" << std::endl;
        }
        
        return "";
    }
    
    void stop() {
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
        }
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
        }
    }
};

// ============================================
// JSON SOCKET CLIENT (FOR TESTING)
// ============================================

class JSONSocketSender {
private:
    SOCKET clientSocket;
    std::string serverIP;
    int serverPort;
    
    void initializeWinsock() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            throw std::runtime_error("WSAStartup failed");
        }
#endif
    }
    
    void cleanupWinsock() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
public:
    JSONSocketSender(const std::string& ip = "127.0.0.1", int port = 8080) 
        : serverIP(ip), serverPort(port), clientSocket(INVALID_SOCKET) {
        initializeWinsock();
    }
    
    ~JSONSocketSender() {
        disconnect();
        cleanupWinsock();
    }
    
    bool connect() {
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Socket creation failed" << std::endl;
            return false;
        }
        
        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(serverPort);
        inet_pton(AF_INET, serverIP.c_str(), &serverAddr.sin_addr);
        
        if (::connect(clientSocket, reinterpret_cast<sockaddr*>(&serverAddr), 
                      sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Connection failed" << std::endl;
            closesocket(clientSocket);
            return false;
        }
        
        std::cout << "Connected to server" << std::endl;
        return true;
    }
    
    bool sendJSON(const std::string& json) {
        if (clientSocket == INVALID_SOCKET) {
            return false;
        }
        
        int result = send(clientSocket, json.c_str(), 
                         static_cast<int>(json.length()), 0);
        return result != SOCKET_ERROR;
    }
    
    void disconnect() {
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
        }
    }
};

// ============================================
// DEMO FUNCTIONS
// ============================================

void demonstrateJSONParsing() {
    std::cout << "\n=== JSON Parsing Demo ===" << std::endl;
    
    std::string jsonData = R"({
        "user": {
            "id": 12345,
            "name": "John Doe",
            "email": "john.doe@example.com",
            "active": true,
            "address": {
                "street": "123 Main St",
                "city": "New York",
                "zipcode": "10001"
            },
            "roles": ["admin", "user", "moderator"]
        },
        "timestamp": 1699876543,
        "metadata": {
            "version": "1.0",
            "source": "mobile_app"
        }
    })";
    
    std::cout << "\nOriginal JSON:\n" << jsonData << std::endl;
    
    try {
        JSONParser parser(jsonData);
        auto root = parser.parse();
        
        std::cout << "\n--- Parsed and Pretty Printed ---" << std::endl;
        root->print();
        std::cout << std::endl;
        
        std::cout << "\n--- Extracting Specific Fields ---" << std::endl;
        
        std::string userName = JSONFieldExtractor::getString(root, "user.name");
        std::cout << "User Name: " << userName << std::endl;
        
        std::string email = JSONFieldExtractor::getString(root, "user.email");
        std::cout << "Email: " << email << std::endl;
        
        double userId = JSONFieldExtractor::getNumber(root, "user.id");
        std::cout << "User ID: " << userId << std::endl;
        
        bool isActive = JSONFieldExtractor::getBoolean(root, "user.active");
        std::cout << "Active: " << (isActive ? "Yes" : "No") << std::endl;
        
        std::string city = JSONFieldExtractor::getString(root, "user.address.city");
        std::cout << "City: " << city << std::endl;
        
        auto roles = JSONFieldExtractor::getArray(root, "user.roles");
        if (roles) {
            std::cout << "Roles: ";
            for (size_t i = 0; i < roles->size(); i++) {
                auto role = roles->get(i);
                if (role && role->getType() == JSONType::STRING) {
                    std::cout << std::static_pointer_cast<JSONString>(role)->getValue();
                    if (i < roles->size() - 1) std::cout << ", ";
                }
            }
            std::cout << std::endl;
        }
        
        double timestamp = JSONFieldExtractor::getNumber(root, "timestamp");
        std::cout << "Timestamp: " << timestamp << std::endl;
        
        std::string version = JSONFieldExtractor::getString(root, "metadata.version");
        std::cout << "Version: " << version << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void runServer() {
    std::cout << "\n=== JSON Socket Server ===" << std::endl;
    
    JSONSocketReceiver receiver(8080);
    
    if (!receiver.start()) {
        return;
    }
    
    if (!receiver.acceptClient()) {
        return;
    }
    
    std::cout << "\nWaiting for JSON data..." << std::endl;
    
    while (true) {
        std::string jsonData = receiver.receiveJSON();
        
        if (jsonData.empty()) {
            break;
        }
        
        std::cout << "\n--- Received JSON ---" << std::endl;
        std::cout << jsonData << std::endl;
        
        try {
            JSONParser parser(jsonData);
            auto root = parser.parse();
            
            std::cout << "\n--- Parsed JSON ---" << std::endl;
            root->print();
            std::cout << std::endl;
            
            std::cout << "\n--- Extracted Fields ---" << std::endl;
            
            // Try to extract common fields
            std::string name = JSONFieldExtractor::getString(root, "name");
            if (!name.empty()) {
                std::cout << "Name: " << name << std::endl;
            }
            
            std::string message = JSONFieldExtractor::getString(root, "message");
            if (!message.empty()) {
                std::cout << "Message: " << message << std::endl;
            }
            
            double id = JSONFieldExtractor::getNumber(root, "id");
            if (id != 0.0) {
                std::cout << "ID: " << id << std::endl;
            }
            
            std::cout << std::string(50, '-') << std::endl;
            
        } catch (const std::exception& e) {
            std::cerr << "Parse error: " << e.what() << std::endl;
        }
    }
}

void runClient() {
    std::cout << "\n=== JSON Socket Client ===" << std::endl;
    
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    JSONSocketSender sender("127.0.0.1", 8080);
    
    if (!sender.connect()) {
        return;
    }
    
    // Send sample JSON messages
    std::vector<std::string> messages = {
        R"({"id": 1, "name": "Alice", "message": "Hello from client!"})",
        R"({"id": 2, "name": "Bob", "message": "Testing JSON parsing", "active": true})",
        R"({"user": {"name": "Charlie", "age": 30}, "timestamp": 1699876543})"
    };
    
    for (const auto& msg : messages) {
        std::cout << "\nSending: " << msg << std::endl;
        sender.sendJSON(msg);
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
    
    std::cout << "\nAll messages sent!" << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "=== JSON Network Parser Demo ===" << std::endl;
    
    // First, demonstrate local JSON parsing
    demonstrateJSONParsing();
    
    // Then demonstrate network parsing
    if (argc > 1 && std::string(argv[1]) == "server") {
        runServer();
    } else if (argc > 1 && std::string(argv[1]) == "client") {
        runClient();
    } else {
        std::cout << "\n=== Usage ===" << std::endl;
        std::cout << "Run server: " << argv[0] << " server" << std::endl;
        std::cout << "Run client: " << argv[0] << " client (in another terminal)" << std::endl;
    }
    
    return 0;
}