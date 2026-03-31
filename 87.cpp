#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cstring>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

// Simple JSON Parser
class JSON {
private:
    enum class Type {
        NULL_TYPE,
        BOOLEAN,
        NUMBER,
        STRING,
        ARRAY,
        OBJECT
    };
    
    Type type;
    std::string stringValue;
    double numberValue;
    bool boolValue;
    std::map<std::string, JSON> objectValue;
    std::vector<JSON> arrayValue;
    
    static std::string trim(const std::string& str) {
        size_t start = str.find_first_not_of(" \t\n\r");
        size_t end = str.find_last_not_of(" \t\n\r");
        if (start == std::string::npos) return "";
        return str.substr(start, end - start + 1);
    }
    
    static std::string unescapeString(const std::string& str) {
        std::string result;
        for (size_t i = 0; i < str.length(); i++) {
            if (str[i] == '\\' && i + 1 < str.length()) {
                switch (str[i + 1]) {
                    case 'n': result += '\n'; i++; break;
                    case 't': result += '\t'; i++; break;
                    case 'r': result += '\r'; i++; break;
                    case '"': result += '"'; i++; break;
                    case '\\': result += '\\'; i++; break;
                    default: result += str[i]; break;
                }
            } else {
                result += str[i];
            }
        }
        return result;
    }
    
    static JSON parseValue(const std::string& json, size_t& pos);
    
    static JSON parseObject(const std::string& json, size_t& pos) {
        JSON obj;
        obj.type = Type::OBJECT;
        pos++; // Skip '{'
        
        while (pos < json.length()) {
            // Skip whitespace
            while (pos < json.length() && std::isspace(json[pos])) pos++;
            
            if (json[pos] == '}') {
                pos++;
                return obj;
            }
            
            // Parse key
            if (json[pos] != '"') {
                throw std::runtime_error("Expected string key");
            }
            pos++;
            
            size_t keyStart = pos;
            while (pos < json.length() && json[pos] != '"') {
                if (json[pos] == '\\') pos++;
                pos++;
            }
            std::string key = json.substr(keyStart, pos - keyStart);
            pos++; // Skip closing quote
            
            // Skip whitespace and colon
            while (pos < json.length() && (std::isspace(json[pos]) || json[pos] == ':')) pos++;
            
            // Parse value
            obj.objectValue[key] = parseValue(json, pos);
            
            // Skip whitespace
            while (pos < json.length() && std::isspace(json[pos])) pos++;
            
            if (json[pos] == ',') {
                pos++;
            } else if (json[pos] != '}') {
                throw std::runtime_error("Expected ',' or '}'");
            }
        }
        
        return obj;
    }
    
    static JSON parseArray(const std::string& json, size_t& pos) {
        JSON arr;
        arr.type = Type::ARRAY;
        pos++; // Skip '['
        
        while (pos < json.length()) {
            // Skip whitespace
            while (pos < json.length() && std::isspace(json[pos])) pos++;
            
            if (json[pos] == ']') {
                pos++;
                return arr;
            }
            
            arr.arrayValue.push_back(parseValue(json, pos));
            
            // Skip whitespace
            while (pos < json.length() && std::isspace(json[pos])) pos++;
            
            if (json[pos] == ',') {
                pos++;
            } else if (json[pos] != ']') {
                throw std::runtime_error("Expected ',' or ']'");
            }
        }
        
        return arr;
    }
    
    static JSON parseString(const std::string& json, size_t& pos) {
        JSON str;
        str.type = Type::STRING;
        pos++; // Skip opening quote
        
        size_t start = pos;
        while (pos < json.length() && json[pos] != '"') {
            if (json[pos] == '\\') pos++;
            pos++;
        }
        
        str.stringValue = unescapeString(json.substr(start, pos - start));
        pos++; // Skip closing quote
        
        return str;
    }
    
    static JSON parseNumber(const std::string& json, size_t& pos) {
        JSON num;
        num.type = Type::NUMBER;
        
        size_t start = pos;
        if (json[pos] == '-') pos++;
        
        while (pos < json.length() && (std::isdigit(json[pos]) || json[pos] == '.' || 
               json[pos] == 'e' || json[pos] == 'E' || json[pos] == '+' || json[pos] == '-')) {
            pos++;
        }
        
        num.numberValue = std::stod(json.substr(start, pos - start));
        return num;
    }
    
    static JSON parseValue(const std::string& json, size_t& pos) {
        // Skip whitespace
        while (pos < json.length() && std::isspace(json[pos])) pos++;
        
        if (pos >= json.length()) {
            throw std::runtime_error("Unexpected end of JSON");
        }
        
        char c = json[pos];
        
        if (c == '{') {
            return parseObject(json, pos);
        } else if (c == '[') {
            return parseArray(json, pos);
        } else if (c == '"') {
            return parseString(json, pos);
        } else if (c == 't' && json.substr(pos, 4) == "true") {
            JSON val;
            val.type = Type::BOOLEAN;
            val.boolValue = true;
            pos += 4;
            return val;
        } else if (c == 'f' && json.substr(pos, 5) == "false") {
            JSON val;
            val.type = Type::BOOLEAN;
            val.boolValue = false;
            pos += 5;
            return val;
        } else if (c == 'n' && json.substr(pos, 4) == "null") {
            JSON val;
            val.type = Type::NULL_TYPE;
            pos += 4;
            return val;
        } else if (c == '-' || std::isdigit(c)) {
            return parseNumber(json, pos);
        }
        
        throw std::runtime_error("Invalid JSON value");
    }
    
public:
    JSON() : type(Type::NULL_TYPE), numberValue(0), boolValue(false) {}
    
    static JSON parse(const std::string& json) {
        size_t pos = 0;
        return parseValue(json, pos);
    }
    
    bool isObject() const { return type == Type::OBJECT; }
    bool isArray() const { return type == Type::ARRAY; }
    bool isString() const { return type == Type::STRING; }
    bool isNumber() const { return type == Type::NUMBER; }
    bool isBoolean() const { return type == Type::BOOLEAN; }
    bool isNull() const { return type == Type::NULL_TYPE; }
    
    const JSON& operator[](const std::string& key) const {
        if (type != Type::OBJECT) {
            throw std::runtime_error("Not an object");
        }
        auto it = objectValue.find(key);
        if (it == objectValue.end()) {
            static JSON nullJson;
            return nullJson;
        }
        return it->second;
    }
    
    const JSON& operator[](size_t index) const {
        if (type != Type::ARRAY) {
            throw std::runtime_error("Not an array");
        }
        if (index >= arrayValue.size()) {
            throw std::out_of_range("Array index out of range");
        }
        return arrayValue[index];
    }
    
    std::string asString() const {
        if (type != Type::STRING) throw std::runtime_error("Not a string");
        return stringValue;
    }
    
    double asNumber() const {
        if (type != Type::NUMBER) throw std::runtime_error("Not a number");
        return numberValue;
    }
    
    bool asBoolean() const {
        if (type != Type::BOOLEAN) throw std::runtime_error("Not a boolean");
        return boolValue;
    }
    
    size_t size() const {
        if (type == Type::ARRAY) return arrayValue.size();
        if (type == Type::OBJECT) return objectValue.size();
        return 0;
    }
    
    bool has(const std::string& key) const {
        if (type != Type::OBJECT) return false;
        return objectValue.find(key) != objectValue.end();
    }
    
    std::vector<std::string> keys() const {
        std::vector<std::string> result;
        if (type == Type::OBJECT) {
            for (const auto& pair : objectValue) {
                result.push_back(pair.first);
            }
        }
        return result;
    }
    
    void print(std::ostream& os = std::cout, int indent = 0) const {
        std::string indentStr(indent * 2, ' ');
        
        switch (type) {
            case Type::NULL_TYPE:
                os << "null";
                break;
                
            case Type::BOOLEAN:
                os << (boolValue ? "true" : "false");
                break;
                
            case Type::NUMBER:
                os << numberValue;
                break;
                
            case Type::STRING:
                os << "\"" << stringValue << "\"";
                break;
                
            case Type::ARRAY:
                os << "[";
                if (!arrayValue.empty()) {
                    os << "\n";
                    for (size_t i = 0; i < arrayValue.size(); i++) {
                        os << indentStr << "  ";
                        arrayValue[i].print(os, indent + 1);
                        if (i < arrayValue.size() - 1) os << ",";
                        os << "\n";
                    }
                    os << indentStr;
                }
                os << "]";
                break;
                
            case Type::OBJECT:
                os << "{";
                if (!objectValue.empty()) {
                    os << "\n";
                    size_t count = 0;
                    for (const auto& pair : objectValue) {
                        os << indentStr << "  \"" << pair.first << "\": ";
                        pair.second.print(os, indent + 1);
                        if (++count < objectValue.size()) os << ",";
                        os << "\n";
                    }
                    os << indentStr;
                }
                os << "}";
                break;
        }
    }
    
    std::string toString() const {
        std::ostringstream oss;
        print(oss, 0);
        return oss.str();
    }
};

// REST Client
class RESTClient {
private:
    std::string baseURL;
    std::map<std::string, std::string> defaultHeaders;
    
#ifdef _WIN32
    bool wsaInitialized;
#endif
    
    struct URLComponents {
        std::string protocol;
        std::string host;
        int port;
        std::string path;
    };
    
    URLComponents parseURL(const std::string& url) {
        URLComponents components;
        size_t pos = 0;
        
        // Parse protocol
        size_t protocolEnd = url.find("://");
        if (protocolEnd != std::string::npos) {
            components.protocol = url.substr(0, protocolEnd);
            pos = protocolEnd + 3;
        } else {
            components.protocol = "http";
        }
        
        // Parse host and port
        size_t pathStart = url.find('/', pos);
        std::string hostPort;
        
        if (pathStart != std::string::npos) {
            hostPort = url.substr(pos, pathStart - pos);
            components.path = url.substr(pathStart);
        } else {
            hostPort = url.substr(pos);
            components.path = "/";
        }
        
        size_t portPos = hostPort.find(':');
        if (portPos != std::string::npos) {
            components.host = hostPort.substr(0, portPos);
            components.port = std::stoi(hostPort.substr(portPos + 1));
        } else {
            components.host = hostPort;
            components.port = (components.protocol == "https") ? 443 : 80;
        }
        
        return components;
    }
    
    std::string resolveHost(const std::string& hostname) {
        struct addrinfo hints, *result;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        
        if (getaddrinfo(hostname.c_str(), nullptr, &hints, &result) != 0) {
            throw std::runtime_error("Failed to resolve host: " + hostname);
        }
        
        struct sockaddr_in* addr = (struct sockaddr_in*)result->ai_addr;
        std::string ip = inet_ntoa(addr->sin_addr);
        
        freeaddrinfo(result);
        return ip;
    }
    
    SOCKET connectToServer(const std::string& host, int port) {
        SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            throw std::runtime_error("Failed to create socket");
        }
        
        std::string ip = resolveHost(host);
        
        struct sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        serverAddr.sin_addr.s_addr = inet_addr(ip.c_str());
        
        if (connect(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            closesocket(sock);
            throw std::runtime_error("Failed to connect to server");
        }
        
        return sock;
    }
    
    std::string buildRequest(const std::string& method, const std::string& path,
                            const std::map<std::string, std::string>& headers,
                            const std::string& body) {
        std::ostringstream request;
        
        request << method << " " << path << " HTTP/1.1\r\n";
        
        // Add headers
        for (const auto& header : headers) {
            request << header.first << ": " << header.second << "\r\n";
        }
        
        // Add default headers
        for (const auto& header : defaultHeaders) {
            if (headers.find(header.first) == headers.end()) {
                request << header.first << ": " << header.second << "\r\n";
            }
        }
        
        if (!body.empty()) {
            request << "Content-Length: " << body.length() << "\r\n";
        }
        
        request << "\r\n";
        
        if (!body.empty()) {
            request << body;
        }
        
        return request.str();
    }
    
    struct HTTPResponse {
        int statusCode;
        std::string statusMessage;
        std::map<std::string, std::string> headers;
        std::string body;
    };
    
    HTTPResponse parseResponse(const std::string& response) {
        HTTPResponse result;
        std::istringstream stream(response);
        std::string line;
        
        // Parse status line
        if (std::getline(stream, line)) {
            if (line.back() == '\r') line.pop_back();
            
            std::istringstream statusLine(line);
            std::string httpVersion;
            statusLine >> httpVersion >> result.statusCode;
            std::getline(statusLine, result.statusMessage);
            result.statusMessage = result.statusMessage.substr(1); // Remove leading space
        }
        
        // Parse headers
        while (std::getline(stream, line) && line != "\r") {
            if (line.back() == '\r') line.pop_back();
            
            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                std::string key = line.substr(0, colonPos);
                std::string value = line.substr(colonPos + 1);
                
                // Trim whitespace
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t") + 1);
                
                result.headers[key] = value;
            }
        }
        
        // Parse body
        std::ostringstream bodyStream;
        bodyStream << stream.rdbuf();
        result.body = bodyStream.str();
        
        return result;
    }
    
    HTTPResponse sendRequest(const std::string& method, const std::string& url,
                            const std::map<std::string, std::string>& headers,
                            const std::string& body) {
        URLComponents components = parseURL(url);
        
        SOCKET sock = connectToServer(components.host, components.port);
        
        std::map<std::string, std::string> allHeaders = headers;
        allHeaders["Host"] = components.host;
        allHeaders["Connection"] = "close";
        
        std::string request = buildRequest(method, components.path, allHeaders, body);
        
        // Send request
        if (send(sock, request.c_str(), request.length(), 0) == SOCKET_ERROR) {
            closesocket(sock);
            throw std::runtime_error("Failed to send request");
        }
        
        // Receive response
        std::string response;
        char buffer[4096];
        int bytesReceived;
        
        while ((bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            response += buffer;
        }
        
        closesocket(sock);
        
        return parseResponse(response);
    }
    
public:
    RESTClient(const std::string& base = "") : baseURL(base) {
#ifdef _WIN32
        WSADATA wsaData;
        wsaInitialized = (WSAStartup(MAKEWORD(2, 2), &wsaData) == 0);
#endif
        defaultHeaders["User-Agent"] = "C++ REST Client/1.0";
        defaultHeaders["Accept"] = "*/*";
    }
    
    ~RESTClient() {
#ifdef _WIN32
        if (wsaInitialized) {
            WSACleanup();
        }
#endif
    }
    
    void setDefaultHeader(const std::string& key, const std::string& value) {
        defaultHeaders[key] = value;
    }
    
    JSON get(const std::string& endpoint, 
             const std::map<std::string, std::string>& headers = {}) {
        std::string url = baseURL.empty() ? endpoint : baseURL + endpoint;
        
        std::cout << "GET " << url << std::endl;
        
        HTTPResponse response = sendRequest("GET", url, headers, "");
        
        std::cout << "Status: " << response.statusCode << " " 
                 << response.statusMessage << std::endl;
        
        if (response.statusCode >= 200 && response.statusCode < 300) {
            return JSON::parse(response.body);
        } else {
            throw std::runtime_error("HTTP Error: " + std::to_string(response.statusCode));
        }
    }
    
    JSON post(const std::string& endpoint, const std::string& body,
              const std::map<std::string, std::string>& headers = {}) {
        std::string url = baseURL.empty() ? endpoint : baseURL + endpoint;
        
        std::cout << "POST " << url << std::endl;
        
        std::map<std::string, std::string> allHeaders = headers;
        if (allHeaders.find("Content-Type") == allHeaders.end()) {
            allHeaders["Content-Type"] = "application/json";
        }
        
        HTTPResponse response = sendRequest("POST", url, allHeaders, body);
        
        std::cout << "Status: " << response.statusCode << " " 
                 << response.statusMessage << std::endl;
        
        if (response.statusCode >= 200 && response.statusCode < 300) {
            if (!response.body.empty()) {
                return JSON::parse(response.body);
            }
            return JSON();
        } else {
            throw std::runtime_error("HTTP Error: " + std::to_string(response.statusCode));
        }
    }
    
    JSON put(const std::string& endpoint, const std::string& body,
             const std::map<std::string, std::string>& headers = {}) {
        std::string url = baseURL.empty() ? endpoint : baseURL + endpoint;
        
        std::map<std::string, std::string> allHeaders = headers;
        if (allHeaders.find("Content-Type") == allHeaders.end()) {
            allHeaders["Content-Type"] = "application/json";
        }
        
        HTTPResponse response = sendRequest("PUT", url, allHeaders, body);
        
        if (response.statusCode >= 200 && response.statusCode < 300) {
            if (!response.body.empty()) {
                return JSON::parse(response.body);
            }
            return JSON();
        } else {
            throw std::runtime_error("HTTP Error: " + std::to_string(response.statusCode));
        }
    }
    
    JSON del(const std::string& endpoint,
             const std::map<std::string, std::string>& headers = {}) {
        std::string url = baseURL.empty() ? endpoint : baseURL + endpoint;
        
        HTTPResponse response = sendRequest("DELETE", url, headers, "");
        
        if (response.statusCode >= 200 && response.statusCode < 300) {
            if (!response.body.empty()) {
                return JSON::parse(response.body);
            }
            return JSON();
        } else {
            throw std::runtime_error("HTTP Error: " + std::to_string(response.statusCode));
        }
    }
};

// Demonstration functions
void demonstrateJSONPlaceholder() {
    std::cout << "=== JSONPlaceholder API Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    RESTClient client("https://jsonplaceholder.typicode.com");
    
    try {
        // GET request
        std::cout << "1. Fetching posts..." << std::endl;
        JSON posts = client.get("/posts");
        
        std::cout << "Total posts: " << posts.size() << std::endl;
        std::cout << "\nFirst 3 posts:" << std::endl;
        
        for (size_t i = 0; i < std::min(size_t(3), posts.size()); i++) {
            std::cout << "\n--- Post " << (i + 1) << " ---" << std::endl;
            std::cout << "ID: " << posts[i]["id"].asNumber() << std::endl;
            std::cout << "Title: " << posts[i]["title"].asString() << std::endl;
            std::cout << "Body: " << posts[i]["body"].asString().substr(0, 50) << "..." << std::endl;
        }
        
        // GET single resource
        std::cout << "\n\n2. Fetching single post (ID: 1)..." << std::endl;
        JSON post = client.get("/posts/1");
        std::cout << "\nPost Details:" << std::endl;
        post.print();
        
        // POST request
        std::cout << "\n\n3. Creating new post..." << std::endl;
        std::string newPost = R"({
            "title": "Test Post",
            "body": "This is a test post from C++ REST client",
            "userId": 1
        })";
        
        JSON createdPost = client.post("/posts", newPost);
        std::cout << "\nCreated Post:" << std::endl;
        createdPost.print();
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void demonstrateUsers() {
    std::cout << "\n\n=== User Management Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    RESTClient client("https://jsonplaceholder.typicode.com");
    
    try {
        std::cout << "Fetching users..." << std::endl;
        JSON users = client.get("/users");
        
        std::cout << "\nUser List:" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        for (size_t i = 0; i < users.size(); i++) {
            std::cout << std::setw(3) << users[i]["id"].asNumber() << " | ";
            std::cout << std::setw(20) << std::left << users[i]["name"].asString() << " | ";
            std::cout << users[i]["email"].asString() << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void demonstrateTodos() {
    std::cout << "\n\n=== Todo List Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    RESTClient client("https://jsonplaceholder.typicode.com");
    
    try {
        std::cout << "Fetching todos for user 1..." << std::endl;
        JSON todos = client.get("/todos?userId=1");
        
        int completed = 0;
        int pending = 0;
        
        for (size_t i = 0; i < todos.size(); i++) {
            if (todos[i]["completed"].asBoolean()) {
                completed++;
            } else {
                pending++;
            }
        }
        
        std::cout << "\nTodo Statistics:" << std::endl;
        std::cout << "Total: " << todos.size() << std::endl;
        std::cout << "Completed: " << completed << std::endl;
        std::cout << "Pending: " << pending << std::endl;
        
        std::cout << "\nFirst 5 todos:" << std::endl;
        for (size_t i = 0; i < std::min(size_t(5), todos.size()); i++) {
            std::cout << (todos[i]["completed"].asBoolean() ? "[✓] " : "[ ] ");
            std::cout << todos[i]["title"].asString() << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void interactiveMode() {
    std::cout << "\n\n=== Interactive Mode ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    RESTClient client;
    
    while (true) {
        std::cout << "\n1. GET Request" << std::endl;
        std::cout << "2. POST Request" << std::endl;
        std::cout << "3. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 3) break;
        
        std::string url;
        std::cout << "Enter URL: ";
        std::getline(std::cin, url);
        
        try {
            if (choice == 1) {
                JSON response = client.get(url);
                std::cout << "\nResponse:" << std::endl;
                response.print();
            } else if (choice == 2) {
                std::cout << "Enter JSON body: ";
                std::string body;
                std::getline(std::cin, body);
                
                JSON response = client.post(url, body);
                std::cout << "\nResponse:" << std::endl;
                response.print();
            }
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }
}

int main() {
    std::cout << "=== C++ REST Client with JSON Parser ===" << std::endl;
    std::cout << "Using JSONPlaceholder API for demonstration" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    demonstrateJSONPlaceholder();
    demonstrateUsers();
    demonstrateTodos();
    
    std::cout << "\n\nWould you like to try interactive mode? (y/n): ";
    char choice;
    std::cin >> choice;
    
    if (choice == 'y' || choice == 'Y') {
        interactiveMode();
    }
    
    std::cout << "\n=== Demo completed! ===" << std::endl;
    
    return 0;
}