// ============================================
// HTTP CLIENT WITH JSON PARSING
// ============================================

#include <iostream>
#include <string>
#include <sstream>
#include <map>
#include <vector>
#include <cstring>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <netdb.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

// Simple JSON Parser (for demonstration)
class SimpleJSON {
private:
    std::string jsonString;
    
    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t\n\r");
        if (first == std::string::npos) return "";
        size_t last = str.find_last_not_of(" \t\n\r");
        return str.substr(first, last - first + 1);
    }
    
public:
    SimpleJSON(const std::string& json) : jsonString(json) {}
    
    void prettyPrint(int indent = 0) const {
        std::string indentStr(indent * 2, ' ');
        bool inString = false;
        bool escaped = false;
        
        for (size_t i = 0; i < jsonString.length(); i++) {
            char c = jsonString[i];
            
            if (escaped) {
                std::cout << c;
                escaped = false;
                continue;
            }
            
            if (c == '\\') {
                std::cout << c;
                escaped = true;
                continue;
            }
            
            if (c == '"') {
                inString = !inString;
                std::cout << c;
                continue;
            }
            
            if (inString) {
                std::cout << c;
                continue;
            }
            
            switch (c) {
                case '{':
                case '[':
                    std::cout << c << '\n';
                    indent++;
                    std::cout << std::string(indent * 2, ' ');
                    break;
                case '}':
                case ']':
                    std::cout << '\n';
                    indent--;
                    std::cout << std::string(indent * 2, ' ') << c;
                    break;
                case ',':
                    std::cout << c << '\n';
                    std::cout << std::string(indent * 2, ' ');
                    break;
                case ':':
                    std::cout << c << ' ';
                    break;
                case ' ':
                case '\t':
                case '\n':
                case '\r':
                    break;
                default:
                    std::cout << c;
            }
        }
        std::cout << std::endl;
    }
    
    std::string getRaw() const {
        return jsonString;
    }
};

class HTTPClient {
private:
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
    
    struct URL {
        std::string protocol;
        std::string host;
        std::string path;
        int port;
        
        URL() : port(80) {}
    };
    
    URL parseURL(const std::string& url) {
        URL result;
        
        size_t protocolEnd = url.find("://");
        if (protocolEnd != std::string::npos) {
            result.protocol = url.substr(0, protocolEnd);
            protocolEnd += 3;
        } else {
            result.protocol = "http";
            protocolEnd = 0;
        }
        
        size_t pathStart = url.find('/', protocolEnd);
        std::string hostPort;
        
        if (pathStart != std::string::npos) {
            hostPort = url.substr(protocolEnd, pathStart - protocolEnd);
            result.path = url.substr(pathStart);
        } else {
            hostPort = url.substr(protocolEnd);
            result.path = "/";
        }
        
        size_t portStart = hostPort.find(':');
        if (portStart != std::string::npos) {
            result.host = hostPort.substr(0, portStart);
            result.port = std::stoi(hostPort.substr(portStart + 1));
        } else {
            result.host = hostPort;
            result.port = (result.protocol == "https") ? 443 : 80;
        }
        
        return result;
    }
    
    SOCKET connectToHost(const std::string& host, int port) {
        struct addrinfo hints, *result, *rp;
        SOCKET sock = INVALID_SOCKET;
        
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        
        std::string portStr = std::to_string(port);
        
        if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &result) != 0) {
            throw std::runtime_error("Failed to resolve host: " + host);
        }
        
        for (rp = result; rp != nullptr; rp = rp->ai_next) {
            sock = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
            if (sock == INVALID_SOCKET) continue;
            
            if (connect(sock, rp->ai_addr, static_cast<int>(rp->ai_addrlen)) != SOCKET_ERROR) {
                break;
            }
            
            closesocket(sock);
            sock = INVALID_SOCKET;
        }
        
        freeaddrinfo(result);
        
        if (sock == INVALID_SOCKET) {
            throw std::runtime_error("Failed to connect to host: " + host);
        }
        
        return sock;
    }
    
    std::string buildHTTPRequest(const std::string& method, const URL& url, 
                                  const std::map<std::string, std::string>& headers,
                                  const std::string& body = "") {
        std::ostringstream request;
        
        request << method << " " << url.path << " HTTP/1.1\r\n";
        request << "Host: " << url.host << "\r\n";
        request << "User-Agent: SimpleHTTPClient/1.0\r\n";
        request << "Accept: */*\r\n";
        request << "Connection: close\r\n";
        
        for (const auto& header : headers) {
            request << header.first << ": " << header.second << "\r\n";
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
        
        size_t headerEnd = response.find("\r\n\r\n");
        if (headerEnd == std::string::npos) {
            throw std::runtime_error("Invalid HTTP response");
        }
        
        std::string headerSection = response.substr(0, headerEnd);
        result.body = response.substr(headerEnd + 4);
        
        std::istringstream headerStream(headerSection);
        std::string line;
        
        // Parse status line
        if (std::getline(headerStream, line)) {
            std::istringstream statusLine(line);
            std::string httpVersion;
            statusLine >> httpVersion >> result.statusCode;
            std::getline(statusLine, result.statusMessage);
            
            // Trim status message
            size_t start = result.statusMessage.find_first_not_of(" \t\r\n");
            if (start != std::string::npos) {
                result.statusMessage = result.statusMessage.substr(start);
            }
        }
        
        // Parse headers
        while (std::getline(headerStream, line)) {
            if (line.empty() || line == "\r") break;
            
            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                std::string key = line.substr(0, colonPos);
                std::string value = line.substr(colonPos + 1);
                
                // Trim
                size_t start = value.find_first_not_of(" \t\r\n");
                size_t end = value.find_last_not_of(" \t\r\n");
                if (start != std::string::npos && end != std::string::npos) {
                    value = value.substr(start, end - start + 1);
                }
                
                result.headers[key] = value;
            }
        }
        
        return result;
    }
    
public:
    HTTPClient() {
        initializeWinsock();
    }
    
    ~HTTPClient() {
        cleanupWinsock();
    }
    
    HTTPResponse request(const std::string& method, const std::string& url,
                        const std::map<std::string, std::string>& headers = {},
                        const std::string& body = "") {
        URL parsedURL = parseURL(url);
        
        std::cout << "Connecting to " << parsedURL.host << ":" << parsedURL.port << "..." << std::endl;
        SOCKET sock = connectToHost(parsedURL.host, parsedURL.port);
        
        std::string request = buildHTTPRequest(method, parsedURL, headers, body);
        
        std::cout << "Sending request..." << std::endl;
        if (send(sock, request.c_str(), static_cast<int>(request.length()), 0) == SOCKET_ERROR) {
            closesocket(sock);
            throw std::runtime_error("Failed to send request");
        }
        
        std::cout << "Receiving response..." << std::endl;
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
    
    HTTPResponse get(const std::string& url, 
                     const std::map<std::string, std::string>& headers = {}) {
        return request("GET", url, headers);
    }
    
    HTTPResponse post(const std::string& url, const std::string& body,
                      const std::map<std::string, std::string>& headers = {}) {
        std::map<std::string, std::string> postHeaders = headers;
        if (postHeaders.find("Content-Type") == postHeaders.end()) {
            postHeaders["Content-Type"] = "application/json";
        }
        return request("POST", url, postHeaders, body);
    }
};

// Example API response handler
void printAPIResponse(const std::string& apiName, const std::string& url) {
    std::cout << "\n========================================" << std::endl;
    std::cout << "Fetching from: " << apiName << std::endl;
    std::cout << "URL: " << url << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    try {
        HTTPClient client;
        auto response = client.get(url);
        
        std::cout << "Status: " << response.statusCode << " " 
                  << response.statusMessage << std::endl;
        std::cout << "\nHeaders:" << std::endl;
        for (const auto& header : response.headers) {
            std::cout << "  " << header.first << ": " << header.second << std::endl;
        }
        
        std::cout << "\nResponse Body (Pretty JSON):" << std::endl;
        std::cout << "----------------------------------------" << std::endl;
        
        SimpleJSON json(response.body);
        json.prettyPrint();
        
        std::cout << "----------------------------------------" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

int main() {
    std::cout << "=== HTTP API Client Demo ===" << std::endl;
    
    // Example 1: JSONPlaceholder API - Get a post
    printAPIResponse(
        "JSONPlaceholder - Get Post",
        "http://jsonplaceholder.typicode.com/posts/1"
    );
    
    // Example 2: JSONPlaceholder API - Get user
    printAPIResponse(
        "JSONPlaceholder - Get User",
        "http://jsonplaceholder.typicode.com/users/1"
    );
    
    // Example 3: JSONPlaceholder API - Get todos
    printAPIResponse(
        "JSONPlaceholder - Get Todos",
        "http://jsonplaceholder.typicode.com/todos/1"
    );
    
    // Example 4: POST request
    std::cout << "\n========================================" << std::endl;
    std::cout << "POST Request Example" << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    try {
        HTTPClient client;
        
        std::string postData = R"({
            "title": "Test Post",
            "body": "This is a test post from C++",
            "userId": 1
        })";
        
        auto response = client.post(
            "http://jsonplaceholder.typicode.com/posts",
            postData
        );
        
        std::cout << "Status: " << response.statusCode << " " 
                  << response.statusMessage << std::endl;
        std::cout << "\nResponse:" << std::endl;
        
        SimpleJSON json(response.body);
        json.prettyPrint();
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    
    // Example 5: Custom headers
    std::cout << "\n========================================" << std::endl;
    std::cout << "Request with Custom Headers" << std::endl;
    std::cout << "========================================\n" << std::endl;
    
    try {
        HTTPClient client;
        
        std::map<std::string, std::string> customHeaders = {
            {"Accept", "application/json"},
            {"X-Custom-Header", "MyValue"}
        };
        
        auto response = client.get(
            "http://jsonplaceholder.typicode.com/comments/1",
            customHeaders
        );
        
        std::cout << "Status: " << response.statusCode << std::endl;
        std::cout << "\nResponse:" << std::endl;
        
        SimpleJSON json(response.body);
        json.prettyPrint();
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    
    return 0;
}