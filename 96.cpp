#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <vector>
#include <sstream>
#include <cstring>
#include <map>
#include <filesystem>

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

class HTTPRequest {
public:
    std::string method;
    std::string path;
    std::string version;
    std::map<std::string, std::string> headers;
    std::string body;
    std::vector<char> rawBody;

    void parse(const std::string& request) {
        std::istringstream stream(request);
        std::string line;

        if (std::getline(stream, line)) {
            std::istringstream requestLine(line);
            requestLine >> method >> path >> version;
        }

        while (std::getline(stream, line) && line != "\r") {
            if (line.back() == '\r') {
                line.pop_back();
            }

            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                std::string key = line.substr(0, colonPos);
                std::string value = line.substr(colonPos + 1);
                
                while (!value.empty() && value[0] == ' ') {
                    value.erase(0, 1);
                }
                
                headers[key] = value;
            }
        }

        std::string remaining;
        char ch;
        while (stream.get(ch)) {
            remaining += ch;
        }
        body = remaining;
    }

    std::string getHeader(const std::string& key) {
        auto it = headers.find(key);
        if (it != headers.end()) {
            return it->second;
        }
        return "";
    }
};

class MultipartParser {
public:
    struct FilePart {
        std::string filename;
        std::string contentType;
        std::vector<char> data;
        std::map<std::string, std::string> headers;
    };

    static std::vector<FilePart> parse(const std::vector<char>& body, const std::string& boundary) {
        std::vector<FilePart> files;
        std::string fullBoundary = "--" + boundary;
        std::string endBoundary = "--" + boundary + "--";

        size_t pos = 0;
        while (pos < body.size()) {
            size_t boundaryPos = findSequence(body, fullBoundary, pos);
            if (boundaryPos == std::string::npos) break;

            pos = boundaryPos + fullBoundary.length();
            
            if (pos + 2 < body.size() && body[pos] == '\r' && body[pos + 1] == '\n') {
                pos += 2;
            }

            size_t nextBoundary = findSequence(body, fullBoundary, pos);
            if (nextBoundary == std::string::npos) break;

            std::vector<char> part(body.begin() + pos, body.begin() + nextBoundary);
            
            FilePart file = parsePart(part);
            if (!file.filename.empty()) {
                files.push_back(file);
            }

            pos = nextBoundary;
        }

        return files;
    }

private:
    static size_t findSequence(const std::vector<char>& data, const std::string& seq, size_t start = 0) {
        if (start + seq.length() > data.size()) return std::string::npos;

        for (size_t i = start; i <= data.size() - seq.length(); i++) {
            bool found = true;
            for (size_t j = 0; j < seq.length(); j++) {
                if (data[i + j] != seq[j]) {
                    found = false;
                    break;
                }
            }
            if (found) return i;
        }
        return std::string::npos;
    }

    static FilePart parsePart(const std::vector<char>& part) {
        FilePart file;
        
        size_t headerEnd = findSequence(part, "\r\n\r\n", 0);
        if (headerEnd == std::string::npos) return file;

        std::string headers(part.begin(), part.begin() + headerEnd);
        std::istringstream headerStream(headers);
        std::string line;

        while (std::getline(headerStream, line)) {
            if (line.back() == '\r') line.pop_back();
            
            if (line.find("Content-Disposition:") != std::string::npos) {
                size_t filenamePos = line.find("filename=\"");
                if (filenamePos != std::string::npos) {
                    filenamePos += 10;
                    size_t filenameEnd = line.find("\"", filenamePos);
                    file.filename = line.substr(filenamePos, filenameEnd - filenamePos);
                }
            } else if (line.find("Content-Type:") != std::string::npos) {
                size_t typePos = line.find(":") + 1;
                while (typePos < line.length() && line[typePos] == ' ') typePos++;
                file.contentType = line.substr(typePos);
            }
        }

        size_t dataStart = headerEnd + 4;
        size_t dataEnd = part.size();
        
        if (dataEnd >= 2 && part[dataEnd - 2] == '\r' && part[dataEnd - 1] == '\n') {
            dataEnd -= 2;
        }

        file.data = std::vector<char>(part.begin() + dataStart, part.begin() + dataEnd);

        return file;
    }
};

class HTTPServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;
    std::string uploadDir;

    std::string getBoundary(const std::string& contentType) {
        size_t pos = contentType.find("boundary=");
        if (pos != std::string::npos) {
            return contentType.substr(pos + 9);
        }
        return "";
    }

    std::string urlDecode(const std::string& str) {
        std::string result;
        for (size_t i = 0; i < str.length(); i++) {
            if (str[i] == '%' && i + 2 < str.length()) {
                int value;
                std::istringstream is(str.substr(i + 1, 2));
                if (is >> std::hex >> value) {
                    result += static_cast<char>(value);
                    i += 2;
                } else {
                    result += str[i];
                }
            } else if (str[i] == '+') {
                result += ' ';
            } else {
                result += str[i];
            }
        }
        return result;
    }

    void handleFileUpload(SOCKET clientSocket) {
        std::vector<char> requestData;
        char buffer[4096];
        int bytesReceived;
        int totalReceived = 0;
        int contentLength = 0;
        bool headersComplete = false;
        std::string headers;

        while ((bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0)) > 0) {
            requestData.insert(requestData.end(), buffer, buffer + bytesReceived);
            totalReceived += bytesReceived;

            if (!headersComplete) {
                std::string currentData(requestData.begin(), requestData.end());
                size_t headerEnd = currentData.find("\r\n\r\n");
                
                if (headerEnd != std::string::npos) {
                    headersComplete = true;
                    headers = currentData.substr(0, headerEnd);
                    
                    size_t clPos = headers.find("Content-Length:");
                    if (clPos != std::string::npos) {
                        size_t clEnd = headers.find("\r\n", clPos);
                        std::string clStr = headers.substr(clPos + 15, clEnd - clPos - 15);
                        while (!clStr.empty() && clStr[0] == ' ') clStr.erase(0, 1);
                        contentLength = std::stoi(clStr);
                    }
                }
            }

            if (headersComplete && contentLength > 0) {
                std::string currentData(requestData.begin(), requestData.end());
                size_t headerEnd = currentData.find("\r\n\r\n");
                int bodyReceived = totalReceived - (headerEnd + 4);
                
                if (bodyReceived >= contentLength) {
                    break;
                }
            }
        }

        std::string requestStr(requestData.begin(), requestData.end());
        HTTPRequest request;
        request.parse(requestStr);

        size_t headerEnd = requestStr.find("\r\n\r\n");
        if (headerEnd != std::string::npos) {
            request.rawBody = std::vector<char>(requestData.begin() + headerEnd + 4, requestData.end());
        }

        std::string response;

        if (request.method == "POST" && request.path == "/upload") {
            std::string contentType = request.getHeader("Content-Type");
            
            if (contentType.find("multipart/form-data") != std::string::npos) {
                std::string boundary = getBoundary(contentType);
                auto files = MultipartParser::parse(request.rawBody, boundary);

                std::string fileList;
                for (const auto& file : files) {
                    std::string filepath = uploadDir + "/" + file.filename;
                    std::ofstream outFile(filepath, std::ios::binary);
                    outFile.write(file.data.data(), file.data.size());
                    outFile.close();

                    std::cout << "Saved file: " << filepath << " (" << file.data.size() << " bytes)" << std::endl;
                    fileList += "<li>" + file.filename + " (" + std::to_string(file.data.size()) + " bytes)</li>";
                }

                response = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n";
                response += "<html><body><h1>Upload Successful</h1><ul>" + fileList + "</ul>";
                response += "<a href='/'>Upload More</a></body></html>";
            } else {
                response = "HTTP/1.1 400 Bad Request\r\n\r\nInvalid content type";
            }
        } else if (request.method == "GET" && request.path == "/") {
            response = "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n";
            response += R"(
<html>
<head><title>File Upload Server</title></head>
<body>
    <h1>File Upload Server</h1>
    <form action="/upload" method="post" enctype="multipart/form-data">
        <input type="file" name="file" multiple><br><br>
        <input type="submit" value="Upload">
    </form>
</body>
</html>
)";
        } else {
            response = "HTTP/1.1 404 Not Found\r\n\r\nPage not found";
        }

        send(clientSocket, response.c_str(), response.length(), 0);
        closesocket(clientSocket);
    }

public:
    HTTPServer(int p, const std::string& uploadDirectory) : port(p), running(false), 
                                                              serverSocket(INVALID_SOCKET), 
                                                              uploadDir(uploadDirectory) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
        if (!fs::exists(uploadDir)) {
            fs::create_directories(uploadDir);
        }
    }

    ~HTTPServer() {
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

        if (listen(serverSocket, 5) == SOCKET_ERROR) {
            std::cerr << "Listen failed" << std::endl;
            closesocket(serverSocket);
            return false;
        }

        running = true;
        std::cout << "HTTP File Upload Server listening on port " << port << std::endl;
        std::cout << "Upload directory: " << uploadDir << std::endl;
        std::cout << "Visit http://localhost:" << port << " to upload files" << std::endl;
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

            std::thread clientThread(&HTTPServer::handleFileUpload, this, clientSocket);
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
};

int main() {
    HTTPServer server(8080, "uploads");

    if (!server.start()) {
        return 1;
    }

    server.run();

    return 0;
}