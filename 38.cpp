// ============================================
// REST API CLIENT WITH RAW SOCKETS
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
    typedef int socklen_t;
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
    typedef int SOCKET;
#endif

// ============================================
// HTTP RESPONSE STRUCTURE
// ============================================

struct HTTPResponse {
    int statusCode;
    std::string statusMessage;
    std::map<std::string, std::string> headers;
    std::string body;
    
    HTTPResponse() : statusCode(0) {}
    
    void print() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    HTTP RESPONSE                               ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📊 Status: " << statusCode << " " << statusMessage << std::endl;
        std::cout << "\n📋 Headers:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (const auto& header : headers) {
            std::cout << "  " << header.first << ": " << header.second << std::endl;
        }
        
        std::cout << "\n📄 Body (" << body.length() << " bytes):" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        if (body.length() > 500) {
            std::cout << body.substr(0, 500) << "\n... (truncated)" << std::endl;
        } else {
            std::cout << body << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
    }
};

// ============================================
// URL PARSER
// ============================================

struct URL {
    std::string protocol;
    std::string host;
    int port;
    std::string path;
    
    URL() : port(80) {}
    
    static URL parse(const std::string& url) {
        URL result;
        
        size_t pos = 0;
        
        // Parse protocol
        size_t protocolEnd = url.find("://");
        if (protocolEnd != std::string::npos) {
            result.protocol = url.substr(0, protocolEnd);
            pos = protocolEnd + 3;
        } else {
            result.protocol = "http";
        }
        
        // Parse host and port
        size_t pathStart = url.find('/', pos);
        std::string hostPort = (pathStart != std::string::npos) 
            ? url.substr(pos, pathStart - pos) 
            : url.substr(pos);
        
        size_t portPos = hostPort.find(':');
        if (portPos != std::string::npos) {
            result.host = hostPort.substr(0, portPos);
            result.port = std::stoi(hostPort.substr(portPos + 1));
        } else {
            result.host = hostPort;
            result.port = (result.protocol == "https") ? 443 : 80;
        }
        
        // Parse path
        if (pathStart != std::string::npos) {
            result.path = url.substr(pathStart);
        } else {
            result.path = "/";
        }
        
        return result;
    }
    
    void print() const {
        std::cout << "\n🔗 URL Components:" << std::endl;
        std::cout << "  Protocol: " << protocol << std::endl;
        std::cout << "  Host: " << host << std::endl;
        std::cout << "  Port: " << port << std::endl;
        std::cout << "  Path: " << path << std::endl;
    }
};

// ============================================
// HTTP CLIENT CLASS
// ============================================

class HTTPClient {
private:
    SOCKET clientSocket;
    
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
    
    bool connectToHost(const std::string& host, int port) {
        std::cout << "🔌 Connecting to " << host << ":" << port << "..." << std::endl;
        
        // Resolve hostname
        struct hostent* server = gethostbyname(host.c_str());
        if (server == nullptr) {
            std::cerr << "❌ Failed to resolve hostname: " << host << std::endl;
            return false;
        }
        
        // Create socket
        clientSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "❌ Failed to create socket" << std::endl;
            return false;
        }
        
        // Setup server address
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        memcpy(&serverAddr.sin_addr.s_addr, server->h_addr, server->h_length);
        
        // Connect
        if (connect(clientSocket, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "❌ Connection failed" << std::endl;
            closesocket(clientSocket);
            clientSocket = INVALID_SOCKET;
            return false;
        }
        
        std::cout << "✅ Connected successfully!" << std::endl;
        return true;
    }
    
    bool sendRequest(const std::string& request) {
        std::cout << "\n📤 Sending request..." << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        std::cout << request << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        int bytesSent = send(clientSocket, request.c_str(), request.length(), 0);
        
        if (bytesSent == SOCKET_ERROR) {
            std::cerr << "❌ Send failed" << std::endl;
            return false;
        }
        
        std::cout << "✅ Sent " << bytesSent << " bytes" << std::endl;
        return true;
    }
    
    std::string receiveResponse() {
        std::cout << "\n📥 Receiving response..." << std::endl;
        
        std::string response;
        char buffer[4096];
        int bytesReceived;
        
        while ((bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            response += buffer;
            
            // Check if we've received the complete response
            if (response.find("\r\n\r\n") != std::string::npos) {
                // Check for Content-Length
                size_t contentLengthPos = response.find("Content-Length:");
                if (contentLengthPos != std::string::npos) {
                    size_t valueStart = contentLengthPos + 15;
                    size_t valueEnd = response.find("\r\n", valueStart);
                    int contentLength = std::stoi(response.substr(valueStart, valueEnd - valueStart));
                    
                    size_t bodyStart = response.find("\r\n\r\n") + 4;
                    if (response.length() - bodyStart >= (size_t)contentLength) {
                        break;
                    }
                } else {
                    // No Content-Length, check for chunked encoding or connection close
                    break;
                }
            }
        }
        
        std::cout << "✅ Received " << response.length() << " bytes" << std::endl;
        return response;
    }
    
    HTTPResponse parseResponse(const std::string& rawResponse) {
        HTTPResponse response;
        
        std::istringstream stream(rawResponse);
        std::string line;
        
        // Parse status line
        if (std::getline(stream, line)) {
            std::istringstream statusLine(line);
            std::string httpVersion;
            statusLine >> httpVersion >> response.statusCode;
            std::getline(statusLine, response.statusMessage);
            
            // Trim whitespace
            response.statusMessage.erase(0, response.statusMessage.find_first_not_of(" \t\r\n"));
            response.statusMessage.erase(response.statusMessage.find_last_not_of(" \t\r\n") + 1);
        }
        
        // Parse headers
        while (std::getline(stream, line) && line != "\r") {
            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                std::string key = line.substr(0, colonPos);
                std::string value = line.substr(colonPos + 1);
                
                // Trim whitespace
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t\r\n") + 1);
                
                response.headers[key] = value;
            }
        }
        
        // Parse body
        std::string body;
        while (std::getline(stream, line)) {
            body += line + "\n";
        }
        response.body = body;
        
        return response;
    }
    
public:
    HTTPClient() : clientSocket(INVALID_SOCKET) {
#ifdef _WIN32
        initializeWinsock();
#endif
    }
    
    ~HTTPClient() {
        if (clientSocket != INVALID_SOCKET) {
            closesocket(clientSocket);
        }
#ifdef _WIN32
        cleanupWinsock();
#endif
    }
    
    HTTPResponse get(const std::string& url, const std::map<std::string, std::string>& headers = {}) {
        URL parsedURL = URL::parse(url);
        parsedURL.print();
        
        if (!connectToHost(parsedURL.host, parsedURL.port)) {
            return HTTPResponse();
        }
        
        // Build HTTP request
        std::ostringstream request;
        request << "GET " << parsedURL.path << " HTTP/1.1\r\n";
        request << "Host: " << parsedURL.host << "\r\n";
        request << "User-Agent: CustomHTTPClient/1.0\r\n";
        request << "Accept: */*\r\n";
        request << "Connection: close\r\n";
        
        // Add custom headers
        for (const auto& header : headers) {
            request << header.first << ": " << header.second << "\r\n";
        }
        
        request << "\r\n";
        
        if (!sendRequest(request.str())) {
            return HTTPResponse();
        }
        
        std::string rawResponse = receiveResponse();
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
        
        return parseResponse(rawResponse);
    }
    
    HTTPResponse post(const std::string& url, const std::string& data, 
                     const std::map<std::string, std::string>& headers = {}) {
        URL parsedURL = URL::parse(url);
        parsedURL.print();
        
        if (!connectToHost(parsedURL.host, parsedURL.port)) {
            return HTTPResponse();
        }
        
        // Build HTTP request
        std::ostringstream request;
        request << "POST " << parsedURL.path << " HTTP/1.1\r\n";
        request << "Host: " << parsedURL.host << "\r\n";
        request << "User-Agent: CustomHTTPClient/1.0\r\n";
        request << "Accept: */*\r\n";
        request << "Content-Length: " << data.length() << "\r\n";
        request << "Content-Type: application/x-www-form-urlencoded\r\n";
        request << "Connection: close\r\n";
        
        // Add custom headers
        for (const auto& header : headers) {
            request << header.first << ": " << header.second << "\r\n";
        }
        
        request << "\r\n";
        request << data;
        
        if (!sendRequest(request.str())) {
            return HTTPResponse();
        }
        
        std::string rawResponse = receiveResponse();
        closesocket(clientSocket);
        clientSocket = INVALID_SOCKET;
        
        return parseResponse(rawResponse);
    }
};

// ============================================
// INTERACTIVE HTTP CLIENT
// ============================================

class InteractiveHTTPClient {
private:
    HTTPClient client;
    std::vector<HTTPResponse> history;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          REST API CLIENT MENU                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. GET request" << std::endl;
        std::cout << "  2. POST request" << std::endl;
        std::cout << "  3. View request history" << std::endl;
        std::cout << "  4. Quick test (httpbin.org)" << std::endl;
        std::cout << "  5. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║        REST API CLIENT WITH RAW SOCKETS        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n🌐 Enter URL (e.g., http://example.com/api/data): ";
                    std::string url;
                    std::getline(std::cin, url);
                    
                    HTTPResponse response = client.get(url);
                    response.print();
                    history.push_back(response);
                    break;
                }
                
                case 2: {
                    std::cout << "\n🌐 Enter URL: ";
                    std::string url;
                    std::getline(std::cin, url);
                    
                    std::cout << "📝 Enter POST data: ";
                    std::string data;
                    std::getline(std::cin, data);
                    
                    HTTPResponse response = client.post(url, data);
                    response.print();
                    history.push_back(response);
                    break;
                }
                
                case 3: {
                    std::cout << "\n📜 Request History:" << std::endl;
                    std::cout << std::string(70, '─') << std::endl;
                    
                    if (history.empty()) {
                        std::cout << "  (empty)" << std::endl;
                    } else {
                        for (size_t i = 0; i < history.size(); i++) {
                            std::cout << "  [" << (i + 1) << "] Status: " 
                                      << history[i].statusCode << " " 
                                      << history[i].statusMessage << std::endl;
                        }
                    }
                    
                    std::cout << std::string(70, '─') << std::endl;
                    break;
                }
                
                case 4: {
                    std::cout << "\n🧪 Testing with httpbin.org..." << std::endl;
                    
                    HTTPResponse response = client.get("http://httpbin.org/get");
                    response.print();
                    history.push_back(response);
                    break;
                }
                
                case 5:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice" << std::endl;
            }
        }
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo_simpleGet() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO: Simple GET Request                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    HTTPClient client;
    HTTPResponse response = client.get("http://httpbin.org/get");
    response.print();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║     REST API CLIENT WITH RAW SOCKETS           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1) {
        // Command-line mode
        std::string url = argv[1];
        
        HTTPClient client;
        HTTPResponse response = client.get(url);
        response.print();
    } else {
        std::cout << "\nChoose mode:" << std::endl;
        std::cout << "  1. Interactive mode" << std::endl;
        std::cout << "  2. Quick demo" << std::endl;
        std::cout << "\nEnter choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 1) {
            InteractiveHTTPClient client;
            client.run();
        } else {
            demo_simpleGet();
        }
    }
    
    std::cout << "\n";
    return 0;
}