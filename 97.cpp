#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <map>
#include <mutex>
#include <sstream>
#include <cstring>
#include <chrono>
#include <memory>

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
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

struct CacheEntry {
    std::string response;
    std::chrono::steady_clock::time_point timestamp;
    int ttl;
};

class HTTPCache {
private:
    std::map<std::string, CacheEntry> cache;
    std::mutex cacheMutex;
    int defaultTTL;

public:
    HTTPCache(int ttl = 300) : defaultTTL(ttl) {}

    bool get(const std::string& key, std::string& response) {
        std::lock_guard<std::mutex> lock(cacheMutex);
        auto it = cache.find(key);
        
        if (it != cache.end()) {
            auto now = std::chrono::steady_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - it->second.timestamp).count();
            
            if (elapsed < it->second.ttl) {
                response = it->second.response;
                return true;
            } else {
                cache.erase(it);
            }
        }
        return false;
    }

    void put(const std::string& key, const std::string& response) {
        std::lock_guard<std::mutex> lock(cacheMutex);
        CacheEntry entry;
        entry.response = response;
        entry.timestamp = std::chrono::steady_clock::now();
        entry.ttl = defaultTTL;
        cache[key] = entry;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        cache.clear();
    }

    size_t size() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        return cache.size();
    }
};

class HTTPParser {
public:
    static std::string getMethod(const std::string& request) {
        size_t pos = request.find(' ');
        if (pos != std::string::npos) {
            return request.substr(0, pos);
        }
        return "";
    }

    static std::string getPath(const std::string& request) {
        size_t start = request.find(' ');
        if (start == std::string::npos) return "";
        start++;
        
        size_t end = request.find(' ', start);
        if (end == std::string::npos) return "";
        
        return request.substr(start, end - start);
    }

    static std::string getHost(const std::string& request) {
        size_t pos = request.find("Host: ");
        if (pos == std::string::npos) return "";
        
        pos += 6;
        size_t end = request.find("\r\n", pos);
        if (end == std::string::npos) return "";
        
        std::string host = request.substr(pos, end - pos);
        size_t colonPos = host.find(':');
        if (colonPos != std::string::npos) {
            return host.substr(0, colonPos);
        }
        return host;
    }

    static int getPort(const std::string& request) {
        size_t pos = request.find("Host: ");
        if (pos == std::string::npos) return 80;
        
        pos += 6;
        size_t end = request.find("\r\n", pos);
        if (end == std::string::npos) return 80;
        
        std::string host = request.substr(pos, end - pos);
        size_t colonPos = host.find(':');
        if (colonPos != std::string::npos) {
            return std::stoi(host.substr(colonPos + 1));
        }
        return 80;
    }

    static std::string getCacheKey(const std::string& request) {
        return getHost(request) + getPath(request);
    }
};

class HTTPProxyServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;
    HTTPCache cache;
    std::mutex logMutex;

    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(logMutex);
        std::cout << message << std::endl;
    }

    SOCKET connectToServer(const std::string& host, int port) {
        struct addrinfo hints, *result;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;

        std::string portStr = std::to_string(port);
        if (getaddrinfo(host.c_str(), portStr.c_str(), &hints, &result) != 0) {
            return INVALID_SOCKET;
        }

        SOCKET sock = socket(result->ai_family, result->ai_socktype, result->ai_protocol);
        if (sock == INVALID_SOCKET) {
            freeaddrinfo(result);
            return INVALID_SOCKET;
        }

        if (connect(sock, result->ai_addr, result->ai_addrlen) == SOCKET_ERROR) {
            closesocket(sock);
            freeaddrinfo(result);
            return INVALID_SOCKET;
        }

        freeaddrinfo(result);
        return sock;
    }

    std::string forwardRequest(const std::string& request, const std::string& host, int port) {
        SOCKET serverSock = connectToServer(host, port);
        if (serverSock == INVALID_SOCKET) {
            return "HTTP/1.1 502 Bad Gateway\r\n\r\nFailed to connect to target server";
        }

        send(serverSock, request.c_str(), request.length(), 0);

        std::string response;
        char buffer[4096];
        int bytesReceived;

        while ((bytesReceived = recv(serverSock, buffer, sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            response += buffer;
            
            if (response.find("\r\n\r\n") != std::string::npos) {
                size_t headerEnd = response.find("\r\n\r\n");
                std::string headers = response.substr(0, headerEnd);
                
                if (headers.find("Content-Length:") != std::string::npos) {
                    size_t clPos = headers.find("Content-Length:");
                    size_t clEnd = headers.find("\r\n", clPos);
                    std::string clStr = headers.substr(clPos + 15, clEnd - clPos - 15);
                    int contentLength = std::stoi(clStr);
                    
                    int bodyReceived = response.length() - headerEnd - 4;
                    if (bodyReceived >= contentLength) {
                        break;
                    }
                } else if (headers.find("Transfer-Encoding: chunked") != std::string::npos) {
                    if (response.find("\r\n0\r\n\r\n") != std::string::npos) {
                        break;
                    }
                }
            }
        }

        closesocket(serverSock);
        return response;
    }

    void handleClient(SOCKET clientSocket) {
        char buffer[8192];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

        if (bytesReceived <= 0) {
            closesocket(clientSocket);
            return;
        }

        buffer[bytesReceived] = '\0';
        std::string request(buffer);

        std::string method = HTTPParser::getMethod(request);
        std::string host = HTTPParser::getHost(request);
        std::string path = HTTPParser::getPath(request);
        int targetPort = HTTPParser::getPort(request);

        log("Request: " + method + " " + host + path);

        std::string response;
        std::string cacheKey = HTTPParser::getCacheKey(request);

        if (method == "GET" && cache.get(cacheKey, response)) {
            log("Cache HIT: " + cacheKey);
        } else {
            log("Cache MISS: " + cacheKey);
            response = forwardRequest(request, host, targetPort);
            
            if (method == "GET" && response.find("200 OK") != std::string::npos) {
                cache.put(cacheKey, response);
            }
        }

        send(clientSocket, response.c_str(), response.length(), 0);
        closesocket(clientSocket);
    }

public:
    HTTPProxyServer(int p) : port(p), running(false), serverSocket(INVALID_SOCKET), cache(300) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }

    ~HTTPProxyServer() {
        stop();
#ifdef _WIN32
        WSACleanup();
#endif
    }

    bool start() {
        serverSocket = socket(AF_INET, SOCK_STREAM, 0);
        if (serverSocket == INVALID_SOCKET) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }

        int opt = 1;
        setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt));

        sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        serverAddr.sin_port = htons(port);

        if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Bind failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }

        if (listen(serverSocket, 10) == SOCKET_ERROR) {
            std::cerr << "Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }

        running = true;
        log("HTTP Proxy Server listening on port " + std::to_string(port));
        return true;
    }

    void run() {
        while (running) {
            sockaddr_in clientAddr;
            socklen_t clientLen = sizeof(clientAddr);
            SOCKET clientSocket = accept(serverSocket, (sockaddr*)&clientAddr, &clientLen);

            if (clientSocket == INVALID_SOCKET) {
                if (running) {
                    std::cerr << "Accept failed" << std::endl;
                }
                continue;
            }

            std::thread clientThread(&HTTPProxyServer::handleClient, this, clientSocket);
            clientThread.detach();
        }
    }

    void stop() {
        running = false;
        if (serverSocket != INVALID_SOCKET) {
            closesocket(serverSocket);
            serverSocket = INVALID_SOCKET;
        }
    }

    void printCacheStats() {
        log("Cache entries: " + std::to_string(cache.size()));
    }
};

int main() {
    HTTPProxyServer proxy(8888);

    if (!proxy.start()) {
        return 1;
    }

    std::cout << "Proxy server running. Press Ctrl+C to stop." << std::endl;
    std::cout << "Configure your browser to use proxy: localhost:8888" << std::endl;

    proxy.run();

    return 0;
}