#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <map>
#include <vector>
#include <memory>
#include <algorithm>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <cstring>
#include <cmath>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    #define close closesocket
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
#endif

using namespace std::chrono;

// ============================================================================
// MULTITHREADED HTTP FILE DOWNLOADER
// ============================================================================

struct DownloadProgress {
    std::atomic<size_t> bytesDownloaded{0};
    std::atomic<size_t> totalBytes{0};
    std::atomic<bool> completed{false};
    std::atomic<bool> error{false};
    std::string errorMessage;
    system_clock::time_point startTime;
    
    DownloadProgress() {
        startTime = system_clock::now();
    }
    
    double getProgress() const {
        if (totalBytes == 0) return 0.0;
        return (static_cast<double>(bytesDownloaded) / totalBytes) * 100.0;
    }
    
    double getSpeed() const {
        auto duration = duration_cast<seconds>(
            system_clock::now() - startTime).count();
        
        if (duration == 0) return 0.0;
        return static_cast<double>(bytesDownloaded) / duration / 1024.0; // KB/s
    }
    
    std::string getETA() const {
        double speed = getSpeed() * 1024.0; // bytes/s
        if (speed == 0) return "Unknown";
        
        size_t remaining = totalBytes - bytesDownloaded;
        int seconds = static_cast<int>(remaining / speed);
        
        int hours = seconds / 3600;
        int minutes = (seconds % 3600) / 60;
        int secs = seconds % 60;
        
        std::ostringstream oss;
        if (hours > 0) oss << hours << "h ";
        if (minutes > 0) oss << minutes << "m ";
        oss << secs << "s";
        
        return oss.str();
    }
};

struct DownloadChunk {
    size_t start;
    size_t end;
    size_t bytesDownloaded;
    bool completed;
    
    DownloadChunk(size_t s, size_t e) 
        : start(s), end(e), bytesDownloaded(0), completed(false) {}
};

class HTTPDownloader {
private:
    std::string url;
    std::string outputFile;
    int numThreads;
    
    std::string host;
    std::string path;
    int port;
    
    std::vector<std::thread> threads;
    std::vector<DownloadChunk> chunks;
    std::mutex fileMutex;
    std::mutex progressMutex;
    
    DownloadProgress progress;
    
    bool parseURL(const std::string& url) {
        // Simple URL parser for http://host:port/path
        size_t protocolEnd = url.find("://");
        if (protocolEnd == std::string::npos) return false;
        
        size_t hostStart = protocolEnd + 3;
        size_t pathStart = url.find('/', hostStart);
        
        std::string hostPort;
        if (pathStart != std::string::npos) {
            hostPort = url.substr(hostStart, pathStart - hostStart);
            path = url.substr(pathStart);
        } else {
            hostPort = url.substr(hostStart);
            path = "/";
        }
        
        size_t portPos = hostPort.find(':');
        if (portPos != std::string::npos) {
            host = hostPort.substr(0, portPos);
            port = std::stoi(hostPort.substr(portPos + 1));
        } else {
            host = hostPort;
            port = 80;
        }
        
        return true;
    }
    
    SOCKET connectToServer() {
#ifdef _WIN32
        static bool wsaInitialized = false;
        if (!wsaInitialized) {
            WSADATA wsaData;
            WSAStartup(MAKEWORD(2, 2), &wsaData);
            wsaInitialized = true;
        }
#endif
        
        struct hostent* server = gethostbyname(host.c_str());
        if (!server) return INVALID_SOCKET;
        
        SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) return INVALID_SOCKET;
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        memcpy(&serverAddr.sin_addr.s_addr, server->h_addr, server->h_length);
        serverAddr.sin_port = htons(port);
        
        if (connect(sock, (struct sockaddr*)&serverAddr, 
                   sizeof(serverAddr)) < 0) {
            close(sock);
            return INVALID_SOCKET;
        }
        
        return sock;
    }
    
    size_t getContentLength() {
        SOCKET sock = connectToServer();
        if (sock == INVALID_SOCKET) return 0;
        
        std::ostringstream request;
        request << "HEAD " << path << " HTTP/1.1\r\n";
        request << "Host: " << host << "\r\n";
        request << "Connection: close\r\n\r\n";
        
        std::string req = request.str();
        send(sock, req.c_str(), req.length(), 0);
        
        char buffer[4096];
        int bytesReceived = recv(sock, buffer, sizeof(buffer) - 1, 0);
        buffer[bytesReceived] = '\0';
        
        close(sock);
        
        std::string response(buffer);
        size_t pos = response.find("Content-Length:");
        if (pos != std::string::npos) {
            size_t endPos = response.find("\r\n", pos);
            std::string lengthStr = response.substr(pos + 15, 
                                                    endPos - pos - 15);
            return std::stoull(lengthStr);
        }
        
        return 0;
    }
    
    void downloadChunk(int chunkIndex) {
        DownloadChunk& chunk = chunks[chunkIndex];
        
        SOCKET sock = connectToServer();
        if (sock == INVALID_SOCKET) {
            progress.error = true;
            progress.errorMessage = "Failed to connect to server";
            return;
        }
        
        std::ostringstream request;
        request << "GET " << path << " HTTP/1.1\r\n";
        request << "Host: " << host << "\r\n";
        request << "Range: bytes=" << chunk.start << "-" << chunk.end << "\r\n";
        request << "Connection: close\r\n\r\n";
        
        std::string req = request.str();
        send(sock, req.c_str(), req.length(), 0);
        
        // Read headers
        std::string headers;
        char c;
        while (recv(sock, &c, 1, 0) > 0) {
            headers += c;
            if (headers.size() >= 4 && 
                headers.substr(headers.size() - 4) == "\r\n\r\n") {
                break;
            }
        }
        
        // Read body
        std::vector<char> buffer(8192);
        std::ofstream tempFile("temp_chunk_" + std::to_string(chunkIndex), 
                              std::ios::binary);
        
        int bytesReceived;
        while ((bytesReceived = recv(sock, buffer.data(), buffer.size(), 0)) > 0) {
            tempFile.write(buffer.data(), bytesReceived);
            chunk.bytesDownloaded += bytesReceived;
            progress.bytesDownloaded += bytesReceived;
        }
        
        tempFile.close();
        close(sock);
        
        chunk.completed = true;
    }
    
    void mergeChunks() {
        std::ofstream output(outputFile, std::ios::binary);
        
        for (size_t i = 0; i < chunks.size(); i++) {
            std::string tempFile = "temp_chunk_" + std::to_string(i);
            std::ifstream input(tempFile, std::ios::binary);
            
            if (input.is_open()) {
                output << input.rdbuf();
                input.close();
                std::remove(tempFile.c_str());
            }
        }
        
        output.close();
    }
    
    void printProgress() {
        while (!progress.completed && !progress.error) {
            std::cout << "\r";
            std::cout << "Progress: " << std::fixed << std::setprecision(1) 
                     << progress.getProgress() << "% ";
            std::cout << "(" << progress.bytesDownloaded / 1024 << " KB / " 
                     << progress.totalBytes / 1024 << " KB) ";
            std::cout << "Speed: " << std::fixed << std::setprecision(2) 
                     << progress.getSpeed() << " KB/s ";
            std::cout << "ETA: " << progress.getETA() << "    ";
            std::cout.flush();
            
            std::this_thread::sleep_for(milliseconds(100));
        }
        
        std::cout << std::endl;
    }
    
public:
    HTTPDownloader(const std::string& downloadURL, 
                   const std::string& output,
                   int threads = 4)
        : url(downloadURL), outputFile(output), numThreads(threads) {
        
        if (!parseURL(url)) {
            throw std::runtime_error("Invalid URL format");
        }
    }
    
    bool download(bool resume = false) {
        std::cout << "Connecting to " << host << ":" << port << std::endl;
        
        size_t contentLength = getContentLength();
        if (contentLength == 0) {
            std::cerr << "Failed to get content length" << std::endl;
            return false;
        }
        
        progress.totalBytes = contentLength;
        
        std::cout << "File size: " << contentLength / 1024 << " KB" << std::endl;
        std::cout << "Using " << numThreads << " thread(s)" << std::endl;
        
        // Check for existing partial download
        size_t resumeFrom = 0;
        if (resume && std::ifstream(outputFile).good()) {
            std::ifstream existing(outputFile, std::ios::binary | std::ios::ate);
            resumeFrom = existing.tellg();
            existing.close();
            
            if (resumeFrom > 0 && resumeFrom < contentLength) {
                std::cout << "Resuming from " << resumeFrom / 1024 
                         << " KB" << std::endl;
                progress.bytesDownloaded = resumeFrom;
            } else {
                resumeFrom = 0;
            }
        }
        
        // Create chunks
        size_t chunkSize = (contentLength - resumeFrom) / numThreads;
        
        for (int i = 0; i < numThreads; i++) {
            size_t start = resumeFrom + i * chunkSize;
            size_t end = (i == numThreads - 1) ? contentLength - 1 : 
                        resumeFrom + (i + 1) * chunkSize - 1;
            
            chunks.emplace_back(start, end);
        }
        
        std::cout << "Starting download..." << std::endl;
        
        // Start progress display thread
        std::thread progressThread(&HTTPDownloader::printProgress, this);
        
        // Start download threads
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back(&HTTPDownloader::downloadChunk, this, i);
        }
        
        // Wait for all threads to complete
        for (auto& thread : threads) {
            if (thread.joinable()) {
                thread.join();
            }
        }
        
        progress.completed = true;
        
        if (progressThread.joinable()) {
            progressThread.join();
        }
        
        if (progress.error) {
            std::cerr << "Download failed: " << progress.errorMessage 
                     << std::endl;
            return false;
        }
        
        std::cout << "Merging chunks..." << std::endl;
        mergeChunks();
        
        std::cout << "Download completed successfully!" << std::endl;
        
        return true;
    }
    
    const DownloadProgress& getProgress() const {
        return progress;
    }
};

void demonstrateConfigManager() {
    std::cout << "=== Configuration Manager Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create sample config file
    std::ofstream configFile("config.ini");
    configFile << "; Application Configuration\n";
    configFile << "[database]\n";
    configFile << "host = localhost\n";
    configFile << "port = 5432\n";
    configFile << "username = admin\n";
    configFile << "password = secret123\n";
    configFile << "enabled = true\n";
    configFile << "\n";
    configFile << "[database.pool]\n";
    configFile << "min_connections = 5\n";
    configFile << "max_connections = 20\n";
    configFile << "timeout = 30\n";
    configFile << "\n";
    configFile << "[server]\n";
    configFile << "host = 0.0.0.0\n";
    configFile << "port = 8080\n";
    configFile << "ssl_enabled = false\n";
    configFile << "allowed_origins = localhost,example.com,api.example.com\n";
    configFile << "\n";
    configFile << "[server.logging]\n";
    configFile << "level = INFO\n";
    configFile << "file = /var/log/app.log\n";
    configFile << "max_size = 10485760\n";
    configFile << "\n";
    configFile << "[cache]\n";
    configFile << "enabled = true\n";
    configFile << "ttl = 3600\n";
    configFile << "max_entries = 1000\n";
    configFile.close();
    
    // Load configuration
    ConfigManager config;
    if (!config.load("config.ini")) {
        std::cerr << "Failed to load config" << std::endl;
        return;
    }
    
    std::cout << "Configuration loaded successfully!\n" << std::endl;
    
    // Query values
    std::cout << "Database Configuration:" << std::endl;
    std::cout << "  Host: " << config.get("database", "host").asString() 
             << std::endl;
    std::cout << "  Port: " << config.get("database", "port").asInt() 
             << std::endl;
    std::cout << "  Enabled: " << (config.get("database", "enabled").asBool() ? 
             "Yes" : "No") << std::endl;
    
    std::cout << "\nDatabase Pool Configuration:" << std::endl;
    std::cout << "  Min Connections: " 
             << config.get("database.pool", "min_connections").asInt() 
             << std::endl;
    std::cout << "  Max Connections: " 
             << config.get("database.pool", "max_connections").asInt() 
             << std::endl;
    
    std::cout << "\nServer Configuration:" << std::endl;
    std::cout << "  Host: " << config.get("server", "host").asString() 
             << std::endl;
    std::cout << "  Port: " << config.get("server", "port").asInt() 
             << std::endl;
    
    auto origins = config.get("server", "allowed_origins").asArray();
    std::cout << "  Allowed Origins:" << std::endl;
    for (const auto& origin : origins) {
        std::cout << "    - " << origin << std::endl;
    }
    
    std::cout << "\nLogging Configuration:" << std::endl;
    std::cout << "  Level: " << config.get("server.logging", "level").asString() 
             << std::endl;
    std::cout << "  File: " << config.get("server.logging", "file").asString() 
             << std::endl;
    
    // Modify and save
    config.set("cache", "ttl", "7200");
    config.set("server", "port", "9090");
    
    std::cout << "\nSaving modified configuration..." << std::endl;
    config.save("config_modified.ini");
    
    std::cout << "\nFull Configuration:" << std::endl;
    config.print();
}

void demonstrateHTTPDownloader() {
    std::cout << "\n=== HTTP File Downloader Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Note: This is a demonstration of the downloader structure." 
             << std::endl;
    std::cout << "For actual downloads, you need a valid HTTP URL." << std::endl;
    std::cout << std::endl;
    
    // Example usage (commented out as it requires a real server)
    /*
    try {
        HTTPDownloader downloader(
            "http://example.com/largefile.zip",
            "downloaded_file.zip",
            4  // 4 threads
        );
        
        bool success = downloader.download(true);  // true = resume if possible
        
        if (success) {
            std::cout << "Download completed!" << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
    */
    
    std::cout << "Downloader Features:" << std::endl;
    std::cout << "  ✓ Multi-threaded downloads" << std::endl;
    std::cout << "  ✓ Resume partial downloads" << std::endl;
    std::cout << "  ✓ Real-time progress display" << std::endl;
    std::cout << "  ✓ Speed calculation" << std::endl;
    std::cout << "  ✓ ETA estimation" << std::endl;
    std::cout << "  ✓ Chunk-based downloading" << std::endl;
    std::cout << "  ✓ Automatic chunk merging" << std::endl;
}

void interactiveConfigManager() {
    std::cout << "\n=== Interactive Configuration Manager ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    ConfigManager config;
    
    std::cout << "Enter config file path: ";
    std::string filename;
    std::getline(std::cin, filename);
    
    if (!config.load(filename)) {
        std::cout << "Creating new configuration..." << std::endl;
    }
    
    while (true) {
        std::cout << "\n1. View all sections" << std::endl;
        std::cout << "2. Get value" << std::endl;
        std::cout << "3. Set value" << std::endl;
        std::cout << "4. Print configuration" << std::endl;
        std::cout << "5. Save configuration" << std::endl;
        std::cout << "6. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 6) break;
        
        switch (choice) {
            case 1: {
                auto sections = config.getSectionNames();
                std::cout << "\nSections:" << std::endl;
                for (const auto& section : sections) {
                    std::cout << "  - " << section << std::endl;
                }
                break;
            }
            
            case 2: {
                std::cout << "Section: ";
                std::string section;
                std::getline(std::cin, section);
                
                std::cout << "Key: ";
                std::string key;
                std::getline(std::cin, key);
                
                auto value = config.get(section, key);
                if (!value.isEmpty()) {
                    std::cout << "Value: " << value.asString() << std::endl;
                } else {
                    std::cout << "Key not found" << std::endl;
                }
                break;
            }
            
            case 3: {
                std::cout << "Section: ";
                std::string section;
                std::getline(std::cin, section);
                
                std::cout << "Key: ";
                std::string key;
                std::getline(std::cin, key);
                
                std::cout << "Value: ";
                std::string value;
                std::getline(std::cin, value);
                
                config.set(section, key, value);
                std::cout << "Value set successfully" << std::endl;
                break;
            }
            
            case 4:
                config.print();
                break;
                
            case 5: {
                std::cout << "Save to (press Enter for original file): ";
                std::string saveFile;
                std::getline(std::cin, saveFile);
                
                if (config.save(saveFile)) {
                    std::cout << "Configuration saved" << std::endl;
                }
                break;
            }
            
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
}

int main(int argc, char* argv[]) {
    std::cout << "=== Config Manager & HTTP Downloader ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "download" && argc >= 4) {
            try {
                HTTPDownloader downloader(argv[2], argv[3], 
                    argc >= 5 ? std::stoi(argv[4]) : 4);
                downloader.download(true);
            } catch (const std::exception& e) {
                std::cerr << "Error: " << e.what() << std::endl;
            }
            return 0;
        }
    }
    
    demonstrateConfigManager();
    demonstrateHTTPDownloader();
    
    std::cout << "\nWould you like to use interactive config manager? (y/n): ";
    char choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 'y' || choice == 'Y') {
        interactiveConfigManager();
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}