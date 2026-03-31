#include <iostream>
#include <string>
#include <thread>
#include <vector>
#include <sstream>
#include <cstring>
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
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

#include <cstdlib>
#include <fstream>

class JSONParser {
public:
    static std::string getValue(const std::string& json, const std::string& key) {
        std::string searchKey = "\"" + key + "\"";
        size_t pos = json.find(searchKey);
        if (pos == std::string::npos) return "";
        
        pos = json.find(":", pos);
        if (pos == std::string::npos) return "";
        
        pos = json.find("\"", pos);
        if (pos == std::string::npos) return "";
        
        size_t endPos = json.find("\"", pos + 1);
        if (endPos == std::string::npos) return "";
        
        return json.substr(pos + 1, endPos - pos - 1);
    }
};

class CommandExecutor {
public:
    static std::string execute(const std::string& command, const std::string& args) {
        if (command == "echo") {
            return "{\"status\":\"success\",\"result\":\"" + args + "\"}";
        } else if (command == "list") {
            std::string result = executeSystemCommand("ls -la");
            return "{\"status\":\"success\",\"result\":\"" + escapeJSON(result) + "\"}";
        } else if (command == "pwd") {
            std::string result = executeSystemCommand("pwd");
            return "{\"status\":\"success\",\"result\":\"" + escapeJSON(result) + "\"}";
        } else if (command == "date") {
            std::string result = executeSystemCommand("date");
            return "{\"status\":\"success\",\"result\":\"" + escapeJSON(result) + "\"}";
        } else if (command == "system") {
            std::string result = executeSystemCommand(args);
            return "{\"status\":\"success\",\"result\":\"" + escapeJSON(result) + "\"}";
        } else {
            return "{\"status\":\"error\",\"message\":\"Unknown command\"}";
        }
    }

private:
    static std::string executeSystemCommand(const std::string& cmd) {
        std::string result;
        FILE* pipe = popen(cmd.c_str(), "r");
        if (!pipe) return "Error executing command";
        
        char buffer[128];
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            result += buffer;
        }
        pclose(pipe);
        return result;
    }

    static std::string escapeJSON(const std::string& str) {
        std::string escaped;
        for (char c : str) {
            if (c == '\"') escaped += "\\\"";
            else if (c == '\\') escaped += "\\\\";
            else if (c == '\n') escaped += "\\n";
            else if (c == '\r') escaped += "\\r";
            else if (c == '\t') escaped += "\\t";
            else escaped += c;
        }
        return escaped;
    }
};

class TCPServer {
private:
    SOCKET serverSocket;
    int port;
    bool running;

public:
    TCPServer(int p) : port(p), running(false), serverSocket(INVALID_SOCKET) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }

    ~TCPServer() {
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
        std::cout << "Server listening on port " << port << std::endl;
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

            std::thread clientThread(&TCPServer::handleClient, this, clientSocket);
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

private:
    void handleClient(SOCKET clientSocket) {
        char buffer[4096];
        int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::string jsonRequest(buffer);

            std::cout << "Received: " << jsonRequest << std::endl;

            std::string command = JSONParser::getValue(jsonRequest, "command");
            std::string args = JSONParser::getValue(jsonRequest, "args");

            std::string response = CommandExecutor::execute(command, args);

            send(clientSocket, response.c_str(), response.length(), 0);
            std::cout << "Sent: " << response << std::endl;
        }

        closesocket(clientSocket);
    }
};

int main() {
    TCPServer server(8080);

    if (!server.start()) {
        return 1;
    }

    server.run();

    return 0;
}