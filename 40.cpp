// ============================================
// JSON NETWORK CONFIGURATION READER
// ============================================

#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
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
// SIMPLE JSON PARSER
// ============================================

class JSONValue {
public:
    enum Type { STRING, NUMBER, BOOLEAN, OBJECT, ARRAY, NULL_TYPE };
    
private:
    Type type;
    std::string stringValue;
    double numberValue;
    bool boolValue;
    std::map<std::string, JSONValue*> objectValue;
    std::vector<JSONValue*> arrayValue;
    
public:
    JSONValue(Type t = NULL_TYPE) : type(t), numberValue(0), boolValue(false) {}
    
    ~JSONValue() {
        for (auto& pair : objectValue) {
            delete pair.second;
        }
        for (auto& val : arrayValue) {
            delete val;
        }
    }
    
    Type getType() const { return type; }
    
    void setString(const std::string& val) {
        type = STRING;
        stringValue = val;
    }
    
    void setNumber(double val) {
        type = NUMBER;
        numberValue = val;
    }
    
    void setBool(bool val) {
        type = BOOLEAN;
        boolValue = val;
    }
    
    std::string getString() const { return stringValue; }
    double getNumber() const { return numberValue; }
    bool getBool() const { return boolValue; }
    
    void addProperty(const std::string& key, JSONValue* value) {
        type = OBJECT;
        objectValue[key] = value;
    }
    
    void addElement(JSONValue* value) {
        type = ARRAY;
        arrayValue.push_back(value);
    }
    
    JSONValue* getProperty(const std::string& key) const {
        auto it = objectValue.find(key);
        return (it != objectValue.end()) ? it->second : nullptr;
    }
    
    bool hasProperty(const std::string& key) const {
        return objectValue.find(key) != objectValue.end();
    }
    
    const std::map<std::string, JSONValue*>& getObject() const {
        return objectValue;
    }
    
    const std::vector<JSONValue*>& getArray() const {
        return arrayValue;
    }
    
    void print(int indent = 0) const {
        std::string indentStr(indent * 2, ' ');
        
        switch (type) {
            case STRING:
                std::cout << "\"" << stringValue << "\"";
                break;
            case NUMBER:
                std::cout << numberValue;
                break;
            case BOOLEAN:
                std::cout << (boolValue ? "true" : "false");
                break;
            case OBJECT:
                std::cout << "{" << std::endl;
                for (auto it = objectValue.begin(); it != objectValue.end(); ++it) {
                    std::cout << indentStr << "  \"" << it->first << "\": ";
                    it->second->print(indent + 1);
                    if (std::next(it) != objectValue.end()) {
                        std::cout << ",";
                    }
                    std::cout << std::endl;
                }
                std::cout << indentStr << "}";
                break;
            case ARRAY:
                std::cout << "[" << std::endl;
                for (size_t i = 0; i < arrayValue.size(); i++) {
                    std::cout << indentStr << "  ";
                    arrayValue[i]->print(indent + 1);
                    if (i < arrayValue.size() - 1) {
                        std::cout << ",";
                    }
                    std::cout << std::endl;
                }
                std::cout << indentStr << "]";
                break;
            case NULL_TYPE:
                std::cout << "null";
                break;
        }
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
        while (pos < json.length() && isspace(json[pos])) {
            pos++;
        }
    }
    
    std::string parseString() {
        std::string result;
        pos++; // Skip opening quote
        
        while (pos < json.length() && json[pos] != '"') {
            if (json[pos] == '\\') {
                pos++;
                if (pos < json.length()) {
                    switch (json[pos]) {
                        case 'n': result += '\n'; break;
                        case 't': result += '\t'; break;
                        case 'r': result += '\r'; break;
                        case '"': result += '"'; break;
                        case '\\': result += '\\'; break;
                        default: result += json[pos];
                    }
                }
            } else {
                result += json[pos];
            }
            pos++;
        }
        
        pos++; // Skip closing quote
        return result;
    }
    
    double parseNumber() {
        size_t start = pos;
        
        if (json[pos] == '-') pos++;
        
        while (pos < json.length() && (isdigit(json[pos]) || json[pos] == '.')) {
            pos++;
        }
        
        return std::stod(json.substr(start, pos - start));
    }
    
    bool parseBoolean() {
        if (json.substr(pos, 4) == "true") {
            pos += 4;
            return true;
        } else {
            pos += 5; // "false"
            return false;
        }
    }
    
    JSONValue* parseValue() {
        skipWhitespace();
        
        if (pos >= json.length()) {
            return new JSONValue(JSONValue::NULL_TYPE);
        }
        
        char c = json[pos];
        
        if (c == '"') {
            JSONValue* val = new JSONValue();
            val->setString(parseString());
            return val;
        } else if (c == '{') {
            return parseObject();
        } else if (c == '[') {
            return parseArray();
        } else if (c == 't' || c == 'f') {
            JSONValue* val = new JSONValue();
            val->setBool(parseBoolean());
            return val;
        } else if (c == 'n') {
            pos += 4; // "null"
            return new JSONValue(JSONValue::NULL_TYPE);
        } else if (c == '-' || isdigit(c)) {
            JSONValue* val = new JSONValue();
            val->setNumber(parseNumber());
            return val;
        }
        
        return new JSONValue(JSONValue::NULL_TYPE);
    }
    
    JSONValue* parseObject() {
        JSONValue* obj = new JSONValue(JSONValue::OBJECT);
        pos++; // Skip '{'
        
        skipWhitespace();
        
        if (json[pos] == '}') {
            pos++;
            return obj;
        }
        
        while (pos < json.length()) {
            skipWhitespace();
            
            if (json[pos] != '"') break;
            
            std::string key = parseString();
            
            skipWhitespace();
            if (json[pos] == ':') pos++;
            
            JSONValue* value = parseValue();
            obj->addProperty(key, value);
            
            skipWhitespace();
            
            if (json[pos] == ',') {
                pos++;
            } else if (json[pos] == '}') {
                pos++;
                break;
            }
        }
        
        return obj;
    }
    
    JSONValue* parseArray() {
        JSONValue* arr = new JSONValue(JSONValue::ARRAY);
        pos++; // Skip '['
        
        skipWhitespace();
        
        if (json[pos] == ']') {
            pos++;
            return arr;
        }
        
        while (pos < json.length()) {
            JSONValue* value = parseValue();
            arr->addElement(value);
            
            skipWhitespace();
            
            if (json[pos] == ',') {
                pos++;
            } else if (json[pos] == ']') {
                pos++;
                break;
            }
        }
        
        return arr;
    }
    
public:
    JSONValue* parse(const std::string& jsonStr) {
        json = jsonStr;
        pos = 0;
        return parseValue();
    }
};

// ============================================
// CONFIGURATION VALIDATOR
// ============================================

class ConfigValidator {
private:
    std::vector<std::string> errors;
    
public:
    bool validateServerConfig(JSONValue* config) {
        errors.clear();
        
        if (config->getType() != JSONValue::OBJECT) {
            errors.push_back("Configuration must be a JSON object");
            return false;
        }
        
        // Validate required fields
        if (!config->hasProperty("server")) {
            errors.push_back("Missing required field: server");
        } else {
            JSONValue* server = config->getProperty("server");
            if (server->getType() != JSONValue::OBJECT) {
                errors.push_back("'server' must be an object");
            } else {
                validateServerSection(server);
            }
        }
        
        if (!config->hasProperty("database")) {
            errors.push_back("Missing required field: database");
        } else {
            validateDatabaseSection(config->getProperty("database"));
        }
        
        if (config->hasProperty("logging")) {
            validateLoggingSection(config->getProperty("logging"));
        }
        
        return errors.empty();
    }
    
    void validateServerSection(JSONValue* server) {
        if (!server->hasProperty("host")) {
            errors.push_back("Missing server.host");
        } else if (server->getProperty("host")->getType() != JSONValue::STRING) {
            errors.push_back("server.host must be a string");
        }
        
        if (!server->hasProperty("port")) {
            errors.push_back("Missing server.port");
        } else if (server->getProperty("port")->getType() != JSONValue::NUMBER) {
            errors.push_back("server.port must be a number");
        } else {
            double port = server->getProperty("port")->getNumber();
            if (port < 1 || port > 65535) {
                errors.push_back("server.port must be between 1 and 65535");
            }
        }
        
        if (server->hasProperty("ssl")) {
            if (server->getProperty("ssl")->getType() != JSONValue::BOOLEAN) {
                errors.push_back("server.ssl must be a boolean");
            }
        }
    }
    
    void validateDatabaseSection(JSONValue* database) {
        if (database->getType() != JSONValue::OBJECT) {
            errors.push_back("'database' must be an object");
            return;
        }
        
        if (!database->hasProperty("type")) {
            errors.push_back("Missing database.type");
        }
        
        if (!database->hasProperty("connection_string")) {
            errors.push_back("Missing database.connection_string");
        }
    }
    
    void validateLoggingSection(JSONValue* logging) {
        if (logging->getType() != JSONValue::OBJECT) {
            errors.push_back("'logging' must be an object");
            return;
        }
        
        if (logging->hasProperty("level")) {
            if (logging->getProperty("level")->getType() != JSONValue::STRING) {
                errors.push_back("logging.level must be a string");
            } else {
                std::string level = logging->getProperty("level")->getString();
                if (level != "DEBUG" && level != "INFO" && level != "WARNING" && level != "ERROR") {
                    errors.push_back("logging.level must be DEBUG, INFO, WARNING, or ERROR");
                }
            }
        }
    }
    
    const std::vector<std::string>& getErrors() const {
        return errors;
    }
    
    void printErrors() const {
        if (errors.empty()) {
            std::cout << "✅ Configuration is valid!" << std::endl;
        } else {
            std::cout << "❌ Configuration validation failed:" << std::endl;
            for (const auto& error : errors) {
                std::cout << "  • " << error << std::endl;
            }
        }
    }
};

// ============================================
// NETWORK CONFIG READER
// ============================================

class NetworkConfigReader {
private:
    SOCKET serverSocket;
    int port;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
public:
    NetworkConfigReader(int p) : serverSocket(INVALID_SOCKET), port(p) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~NetworkConfigReader() {
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
        }
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool startServer() {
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
            return false;
        }
        
        if (listen(serverSocket, 5) == SOCKET_ERROR) {
            std::cerr << "❌ Listen failed" << std::endl;
            return false;
        }
        
        std::cout << "✅ Config server listening on port " << port << std::endl;
        return true;
    }
    
    void receiveAndValidateConfig() {
        std::cout << "👂 Waiting for configuration data..." << std::endl;
        
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        
        SOCKET clientSocket = accept(serverSocket, (struct sockaddr*)&clientAddr, &clientLen);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Accept failed" << std::endl;
            return;
        }
        
        char addrStr[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &clientAddr.sin_addr, addrStr, sizeof(addrStr));
        std::cout << "📥 Receiving config from " << addrStr << std::endl;
        
        // Receive JSON data
        std::string jsonData;
        char buffer[4096];
        int bytesReceived;
        
        while ((bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            jsonData += buffer;
            
            // Check for end marker
            if (jsonData.find("}\n") != std::string::npos) {
                break;
            }
        }
        
        std::cout << "\n📄 Received JSON (" << jsonData.length() << " bytes):" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        std::cout << jsonData << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        // Parse JSON
        JSONParser parser;
        JSONValue* config = parser.parse(jsonData);
        
        std::cout << "\n🔍 Parsed Configuration:" << std::endl;
        config->print();
        std::cout << std::endl;
        
        // Validate
        std::cout << "\n✔️  Validating configuration..." << std::endl;
        ConfigValidator validator;
        bool isValid = validator.validateServerConfig(config);
        
        std::cout << std::endl;
        validator.printErrors();
        
        // Send response
        std::string response = isValid ? "CONFIG_VALID\n" : "CONFIG_INVALID\n";
        send(clientSocket, response.c_str(), response.length(), 0);
        
        delete config;
        closesocket(clientSocket);
    }
};

// ============================================
// CONFIG CLIENT
// ============================================

class ConfigClient {
private:
    SOCKET clientSocket;
    
#ifdef _WIN32
    bool initializeWinsock() {
        WSADATA wsaData;
        return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
    }
    
    void cleanupWinsock() {
        WSACleanup();
    }
#endif
    
public:
    ConfigClient() : clientSocket(INVALID_SOCKET) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~ConfigClient() {
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
        }
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    bool sendConfig(const std::string& host, int port, const std::string& jsonConfig) {
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        struct hostent* server = gethostbyname(host.c_str());
        if (!server) {
            std::cerr << "❌ Failed to resolve host" << std::endl;
            return false;
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        memcpy(&serverAddr.sin_addr, server->h_addr, server->h_length);
        
        std::cout << "🔌 Connecting to " << host << ":" << port << "..." << std::endl;
        
        if (connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed" << std::endl;
            return false;
        }
        
        std::cout << "✅ Connected!" << std::endl;
        std::cout << "📤 Sending configuration..." << std::endl;
        
        send(clientSocket, jsonConfig.c_str(), jsonConfig.length(), 0);
        
        // Receive response
        char buffer[1024];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::cout << "📥 Server response: " << buffer << std::endl;
        }
        
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
        
        return true;
    }
};

// ============================================
// DEMO CONFIGURATIONS
// ============================================

std::string getValidConfig() {
    return R"({
  "server": {
    "host": "0.0.0.0",
    "port": 8080,
    "ssl": true,
    "max_connections": 100
  },
  "database": {
    "type": "postgresql",
    "connection_string": "postgresql://localhost:5432/mydb",
    "pool_size": 10
  },
  "logging": {
    "level": "INFO",
    "file": "/var/log/app.log"
  }
})";
}

std::string getInvalidConfig() {
    return R"({
  "server": {
    "host": "0.0.0.0",
    "port": 99999,
    "ssl": "yes"
  },
  "logging": {
    "level": "INVALID_LEVEL"
  }
})";
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║    JSON NETWORK CONFIGURATION READER           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "--server") {
        int port = (argc > 2) ? std::atoi(argv[2]) : 9999;
        
        NetworkConfigReader reader(port);
        if (reader.startServer()) {
            reader.receiveAndValidateConfig();
        }
    } else if (argc > 1 && std::string(argv[1]) == "--client") {
        std::string host = (argc > 2) ? argv[2] : "127.0.0.1";
        int port = (argc > 3) ? std::atoi(argv[3]) : 9999;
        
        std::cout << "\nSelect configuration to send:" << std::endl;
        std::cout << "  1. Valid configuration" << std::endl;
        std::cout << "  2. Invalid configuration" << std::endl;
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        
        std::string config = (choice == 1) ? getValidConfig() : getInvalidConfig();
        
        ConfigClient client;
        client.sendConfig(host, port, config);
    } else {
        // Local validation demo
        std::cout << "\n🧪 Running local validation demo..." << std::endl;
        
        std::cout << "\n" << std::string(70, '═') << std::endl;
        std::cout << "Testing VALID configuration:" << std::endl;
        std::cout << std::string(70, '═') << std::endl;
        
        JSONParser parser1;
        JSONValue* validConfig = parser1.parse(getValidConfig());
        validConfig->print();
        std::cout << std::endl;
        
        ConfigValidator validator1;
        validator1.validateServerConfig(validConfig);
        validator1.printErrors();
        delete validConfig;
        
        std::cout << "\n" << std::string(70, '═') << std::endl;
        std::cout << "Testing INVALID configuration:" << std::endl;
        std::cout << std::string(70, '═') << std::endl;
        
        JSONParser parser2;
        JSONValue* invalidConfig = parser2.parse(getInvalidConfig());
        invalidConfig->print();
        std::cout << std::endl;
        
        ConfigValidator validator2;
        validator2.validateServerConfig(invalidConfig);
        validator2.printErrors();
        delete invalidConfig;
    }
    
    std::cout << "\n";
    return 0;
}