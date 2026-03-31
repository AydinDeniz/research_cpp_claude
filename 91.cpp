#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <sstream>
#include <cstring>
#include <algorithm>
#include <random>
#include <iomanip>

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

class HTTPUploader {
private:
    std::string host;
    int port;
    std::string path;
    std::string filename;
    SOCKET sock;
    
    std::string generateBoundary() {
        std::random_device rd;
        std::mt19937 gen(rd());
        std::uniform_int_distribution<> dis(0, 15);
        
        std::stringstream ss;
        ss << "----WebKitFormBoundary";
        for (int i = 0; i < 16; i++) {
            ss << std::hex << dis(gen);
        }
        return ss.str();
    }
    
    std::string getFileExtension(const std::string& filename) {
        size_t pos = filename.find_last_of('.');
        if (pos != std::string::npos) {
            return filename.substr(pos + 1);
        }
        return "";
    }
    
    std::string getContentType(const std::string& filename) {
        std::string ext = getFileExtension(filename);
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
        
        if (ext == "txt") return "text/plain";
        if (ext == "html" || ext == "htm") return "text/html";
        if (ext == "css") return "text/css";
        if (ext == "js") return "application/javascript";
        if (ext == "json") return "application/json";
        if (ext == "xml") return "application/xml";
        if (ext == "pdf") return "application/pdf";
        if (ext == "zip") return "application/zip";
        if (ext == "jpg" || ext == "jpeg") return "image/jpeg";
        if (ext == "png") return "image/png";
        if (ext == "gif") return "image/gif";
        if (ext == "svg") return "image/svg+xml";
        if (ext == "mp3") return "audio/mpeg";
        if (ext == "mp4") return "video/mp4";
        if (ext == "avi") return "video/x-msvideo";
        
        return "application/octet-stream";
    }
    
    std::string getFilename(const std::string& filepath) {
        size_t pos = filepath.find_last_of("/\\");
        if (pos != std::string::npos) {
            return filepath.substr(pos + 1);
        }
        return filepath;
    }
    
    bool resolveHost(const std::string& hostname, std::string& ipAddress) {
        struct addrinfo hints, *result;
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        
        if (getaddrinfo(hostname.c_str(), nullptr, &hints, &result) != 0) {
            return false;
        }
        
        struct sockaddr_in* addr = (struct sockaddr_in*)result->ai_addr;
        ipAddress = inet_ntoa(addr->sin_addr);
        
        freeaddrinfo(result);
        return true;
    }
    
    bool connectToServer() {
        sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            std::cerr << "Failed to create socket" << std::endl;
            return false;
        }
        
        std::string ipAddress;
        if (!resolveHost(host, ipAddress)) {
            std::cerr << "Failed to resolve host: " << host << std::endl;
            closesocket(sock);
            return false;
        }
        
        std::cout << "Resolved " << host << " to " << ipAddress << std::endl;
        
        struct sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(port);
        serverAddr.sin_addr.s_addr = inet_addr(ipAddress.c_str());
        
        std::cout << "Connecting to " << ipAddress << ":" << port << "..." << std::endl;
        
        if (connect(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
            std::cerr << "Failed to connect to server" << std::endl;
            closesocket(sock);
            return false;
        }
        
        std::cout << "Connected successfully!" << std::endl;
        return true;
    }
    
    std::vector<char> readFile(const std::string& filepath) {
        std::ifstream file(filepath, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + filepath);
        }
        
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);
        
        std::vector<char> buffer(size);
        if (!file.read(buffer.data(), size)) {
            throw std::runtime_error("Failed to read file: " + filepath);
        }
        
        return buffer;
    }
    
    std::string buildMultipartBody(const std::vector<char>& fileData, 
                                   const std::string& boundary,
                                   const std::string& fieldName = "file") {
        std::ostringstream body;
        
        body << "--" << boundary << "\r\n";
        body << "Content-Disposition: form-data; name=\"" << fieldName << "\"; filename=\"" 
             << filename << "\"\r\n";
        body << "Content-Type: " << getContentType(filename) << "\r\n";
        body << "\r\n";
        
        std::string bodyStr = body.str();
        bodyStr.append(fileData.begin(), fileData.end());
        bodyStr += "\r\n--" + boundary + "--\r\n";
        
        return bodyStr;
    }
    
    std::string buildHTTPRequest(const std::string& body, const std::string& boundary) {
        std::ostringstream request;
        
        request << "POST " << path << " HTTP/1.1\r\n";
        request << "Host: " << host << "\r\n";
        request << "User-Agent: C++ HTTP Uploader/1.0\r\n";
        request << "Accept: */*\r\n";
        request << "Content-Type: multipart/form-data; boundary=" << boundary << "\r\n";
        request << "Content-Length: " << body.length() << "\r\n";
        request << "Connection: close\r\n";
        request << "\r\n";
        request << body;
        
        return request.str();
    }
    
    bool sendData(const std::string& data) {
        size_t totalSent = 0;
        size_t dataSize = data.length();
        
        std::cout << "Sending " << dataSize << " bytes..." << std::endl;
        
        while (totalSent < dataSize) {
            int sent = send(sock, data.c_str() + totalSent, dataSize - totalSent, 0);
            if (sent == SOCKET_ERROR) {
                std::cerr << "Failed to send data" << std::endl;
                return false;
            }
            totalSent += sent;
            
            int progress = (totalSent * 100) / dataSize;
            std::cout << "\rProgress: " << progress << "% (" << totalSent << "/" 
                     << dataSize << " bytes)" << std::flush;
        }
        
        std::cout << std::endl << "Data sent successfully!" << std::endl;
        return true;
    }
    
    std::string receiveResponse() {
        std::string response;
        char buffer[4096];
        int bytesReceived;
        
        std::cout << "Receiving response..." << std::endl;
        
        while ((bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0)) > 0) {
            buffer[bytesReceived] = '\0';
            response += buffer;
        }
        
        return response;
    }
    
    void parseResponse(const std::string& response) {
        std::istringstream stream(response);
        std::string line;
        
        if (std::getline(stream, line)) {
            std::cout << "\n=== Server Response ===" << std::endl;
            std::cout << "Status: " << line << std::endl;
            
            size_t codePos = line.find(' ');
            if (codePos != std::string::npos) {
                std::string statusCode = line.substr(codePos + 1, 3);
                int code = std::stoi(statusCode);
                
                if (code >= 200 && code < 300) {
                    std::cout << "✓ Upload successful!" << std::endl;
                } else if (code >= 400 && code < 500) {
                    std::cout << "✗ Client error" << std::endl;
                } else if (code >= 500) {
                    std::cout << "✗ Server error" << std::endl;
                }
            }
        }
        
        std::cout << "\n=== Headers ===" << std::endl;
        while (std::getline(stream, line) && line != "\r") {
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            if (!line.empty()) {
                std::cout << line << std::endl;
            }
        }
        
        std::string body;
        while (std::getline(stream, line)) {
            body += line + "\n";
        }
        
        if (!body.empty()) {
            std::cout << "\n=== Response Body ===" << std::endl;
            std::cout << body << std::endl;
        }
    }
    
public:
    HTTPUploader(const std::string& h, int p, const std::string& pth)
        : host(h), port(p), path(pth), sock(INVALID_SOCKET) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~HTTPUploader() {
        if (sock != INVALID_SOCKET) {
            closesocket(sock);
        }
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool upload(const std::string& filepath) {
        try {
            filename = getFilename(filepath);
            
            std::cout << "Reading file: " << filepath << std::endl;
            std::vector<char> fileData = readFile(filepath);
            std::cout << "File size: " << fileData.size() << " bytes" << std::endl;
            
            if (!connectToServer()) {
                return false;
            }
            
            std::string boundary = generateBoundary();
            std::string body = buildMultipartBody(fileData, boundary);
            std::string request = buildHTTPRequest(body, boundary);
            
            if (!sendData(request)) {
                return false;
            }
            
            std::string response = receiveResponse();
            parseResponse(response);
            
            closesocket(sock);
            sock = INVALID_SOCKET;
            
            return true;
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return false;
        }
    }
    
    bool uploadSimple(const std::string& filepath) {
        try {
            filename = getFilename(filepath);
            
            std::cout << "Reading file: " << filepath << std::endl;
            std::vector<char> fileData = readFile(filepath);
            std::cout << "File size: " << fileData.size() << " bytes" << std::endl;
            
            if (!connectToServer()) {
                return false;
            }
            
            std::ostringstream request;
            request << "PUT " << path << "/" << filename << " HTTP/1.1\r\n";
            request << "Host: " << host << "\r\n";
            request << "User-Agent: C++ HTTP Uploader/1.0\r\n";
            request << "Content-Type: " << getContentType(filename) << "\r\n";
            request << "Content-Length: " << fileData.size() << "\r\n";
            request << "Connection: close\r\n";
            request << "\r\n";
            
            std::string requestStr = request.str();
            requestStr.append(fileData.begin(), fileData.end());
            
            if (!sendData(requestStr)) {
                return false;
            }
            
            std::string response = receiveResponse();
            parseResponse(response);
            
            closesocket(sock);
            sock = INVALID_SOCKET;
            
            return true;
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return false;
        }
    }
};

class URLParser {
public:
    std::string protocol;
    std::string host;
    int port;
    std::string path;
    
    bool parse(const std::string& url) {
        size_t pos = 0;
        
        size_t protocolEnd = url.find("://");
        if (protocolEnd != std::string::npos) {
            protocol = url.substr(0, protocolEnd);
            pos = protocolEnd + 3;
        } else {
            protocol = "http";
        }
        
        size_t pathStart = url.find('/', pos);
        std::string hostPort;
        
        if (pathStart != std::string::npos) {
            hostPort = url.substr(pos, pathStart - pos);
            path = url.substr(pathStart);
        } else {
            hostPort = url.substr(pos);
            path = "/upload";
        }
        
        size_t portPos = hostPort.find(':');
        if (portPos != std::string::npos) {
            host = hostPort.substr(0, portPos);
            port = std::stoi(hostPort.substr(portPos + 1));
        } else {
            host = hostPort;
            port = (protocol == "https") ? 443 : 80;
        }
        
        return !host.empty();
    }
};

void printUsage(const char* programName) {
    std::cout << "HTTP File Uploader" << std::endl;
    std::cout << "==================" << std::endl;
    std::cout << "\nUsage:" << std::endl;
    std::cout << "  " << programName << " <file> <url>" << std::endl;
    std::cout << "\nExamples:" << std::endl;
    std::cout << "  " << programName << " document.pdf http://example.com/upload" << std::endl;
    std::cout << "  " << programName << " image.jpg http://localhost:8080/api/upload" << std::endl;
    std::cout << "  " << programName << " data.json http://192.168.1.100:3000/files" << std::endl;
    std::cout << "\nSupported methods:" << std::endl;
    std::cout << "  - Multipart form-data (default)" << std::endl;
    std::cout << "  - Simple PUT request" << std::endl;
}

void createTestFile() {
    std::ofstream file("test_upload.txt");
    file << "This is a test file for HTTP upload.\n";
    file << "Created at: " << std::time(nullptr) << "\n";
    file << "Content: Lorem ipsum dolor sit amet, consectetur adipiscing elit.\n";
    file.close();
    std::cout << "Created test file: test_upload.txt" << std::endl;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printUsage(argv[0]);
        
        std::cout << "\n=== Running Demo Mode ===" << std::endl;
        std::cout << "Creating test file and uploading to localhost:8080" << std::endl;
        std::cout << "Make sure you have a server running on port 8080!" << std::endl;
        std::cout << "\nPress Enter to continue or Ctrl+C to cancel...";
        std::cin.get();
        
        createTestFile();
        
        HTTPUploader uploader("localhost", 8080, "/upload");
        uploader.upload("test_upload.txt");
        
        return 0;
    }
    
    std::string filepath = argv[1];
    std::string url = argv[2];
    
    URLParser parser;
    if (!parser.parse(url)) {
        std::cerr << "Invalid URL: " << url << std::endl;
        return 1;
    }
    
    std::cout << "=== Upload Configuration ===" << std::endl;
    std::cout << "File: " << filepath << std::endl;
    std::cout << "Host: " << parser.host << std::endl;
    std::cout << "Port: " << parser.port << std::endl;
    std::cout << "Path: " << parser.path << std::endl;
    std::cout << std::string(50, '=') << std::endl << std::endl;
    
    HTTPUploader uploader(parser.host, parser.port, parser.path);
    
    bool success = uploader.upload(filepath);
    
    return success ? 0 : 1;
}