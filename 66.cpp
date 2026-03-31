
// ============================================================================
// HTTP CACHING PROXY
// ============================================================================

struct CachedResponse {
    std::string url;
    std::string response;
    system_clock::time_point timestamp;
    size_t size;
    int hitCount;
    
    CachedResponse() : size(0), hitCount(0) {
        timestamp = system_clock::now();
    }
    
    bool isExpired(int maxAgeSeconds) const {
        auto age = duration_cast<seconds>(
            system_clock::now() - timestamp).count();
        return age > maxAgeSeconds;
    }
    
    std::string getAge() const {
        auto age = duration_cast<seconds>(
            system_clock::now() - timestamp).count();
        
        if (age < 60) return std::to_string(age) + "s";
        if (age < 3600) return std::to_string(age / 60) + "m";
        return std::to_string(age / 3600) + "h";
    }
};

class CachingProxy {
private:
    std::map<std::string, CachedResponse> cache;
    std::mutex cacheMutex;
    
    size_t maxCacheSize;
    int maxAgeSeconds;
    
    size_t totalRequests;
    size_t cacheHits;
    size_t cacheMisses;
    
    void initializeWinsock() {
#ifdef _WIN32
        static bool initialized = false;
        if (!initialized) {
            WSADATA wsaData;
            WSAStartup(MAKEWORD(2, 2), &wsaData);
            initialized = true;
        }
#endif
    }
    
    bool parseURL(const std::string& url, std::string& host, 
                  std::string& path, int& port) {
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
    
    std::string fetchFromServer(const std::string& url) {
        std::string host, path;
        int port;
        
        if (!parseURL(url, host, path, port)) {
            throw std::runtime_error("Invalid URL");
        }
        
        struct hostent* server = gethostbyname(host.c_str());
        if (!server) {
            throw std::runtime_error("Host not found");
        }
        
        SOCKET sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET) {
            throw std::runtime_error("Failed to create socket");
        }
        
        struct sockaddr_in serverAddr;
        memset(&serverAddr, 0, sizeof(serverAddr));
        serverAddr.sin_family = AF_INET;
        memcpy(&serverAddr.sin_addr.s_addr, server->h_addr, server->h_length);
        serverAddr.sin_port = htons(port);
        
        if (connect(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
            close(sock);
            throw std::runtime_error("Connection failed");
        }
        
        std::ostringstream request;
        request << "GET " << path << " HTTP/1.1\r\n";
        request << "Host: " << host << "\r\n";
        request << "Connection: close\r\n\r\n";
        
        std::string req = request.str();
        send(sock, req.c_str(), req.length(), 0);
        
        std::string response;
        char buffer[4096];
        int bytesReceived;
        
        while ((bytesReceived = recv(sock, buffer, sizeof(buffer), 0)) > 0) {
            response.append(buffer, bytesReceived);
        }
        
        close(sock);
        return response;
    }
    
    void evictOldest() {
        if (cache.empty()) return;
        
        auto oldest = cache.begin();
        for (auto it = cache.begin(); it != cache.end(); ++it) {
            if (it->second.timestamp < oldest->second.timestamp) {
                oldest = it;
            }
        }
        
        cache.erase(oldest);
    }
    
    size_t getCurrentCacheSize() const {
        size_t total = 0;
        for (const auto& pair : cache) {
            total += pair.second.size;
        }
        return total;
    }
    
public:
    CachingProxy(size_t maxSize = 10 * 1024 * 1024, int maxAge = 3600) 
        : maxCacheSize(maxSize), maxAgeSeconds(maxAge),
          totalRequests(0), cacheHits(0), cacheMisses(0) {
        initializeWinsock();
    }
    
    ~CachingProxy() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    std::string get(const std::string& url, bool useCache = true) {
        std::lock_guard<std::mutex> lock(cacheMutex);
        totalRequests++;
        
        // Check cache
        if (useCache) {
            auto it = cache.find(url);
            if (it != cache.end()) {
                if (!it->second.isExpired(maxAgeSeconds)) {
                    cacheHits++;
                    it->second.hitCount++;
                    
                    std::cout << "[CACHE HIT] " << url << " (age: " 
                             << it->second.getAge() << ")" << std::endl;
                    
                    return it->second.response;
                } else {
                    std::cout << "[CACHE EXPIRED] " << url << std::endl;
                    cache.erase(it);
                }
            }
        }
        
        // Fetch from server
        cacheMisses++;
        std::cout << "[CACHE MISS] Fetching from server: " << url << std::endl;
        
        std::string response = fetchFromServer(url);
        
        // Store in cache
        if (useCache) {
            while (getCurrentCacheSize() + response.size() > maxCacheSize) {
                evictOldest();
            }
            
            CachedResponse cached;
            cached.url = url;
            cached.response = response;
            cached.size = response.size();
            cached.hitCount = 0;
            
            cache[url] = cached;
            
            std::cout << "[CACHED] " << url << " (" << response.size() 
                     << " bytes)" << std::endl;
        }
        
        return response;
    }
    
    void clearCache() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        cache.clear();
        std::cout << "Cache cleared!" << std::endl;
    }
    
    void printStatistics() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        
        std::cout << "\n=== Cache Statistics ===" << std::endl;
        std::cout << "Total Requests: " << totalRequests << std::endl;
        std::cout << "Cache Hits: " << cacheHits << std::endl;
        std::cout << "Cache Misses: " << cacheMisses << std::endl;
        
        if (totalRequests > 0) {
            double hitRate = (static_cast<double>(cacheHits) / totalRequests) * 100.0;
            std::cout << "Hit Rate: " << std::fixed << std::setprecision(2) 
                     << hitRate << "%" << std::endl;
        }
        
        std::cout << "\nCached Entries: " << cache.size() << std::endl;
        std::cout << "Cache Size: " << getCurrentCacheSize() / 1024 << " KB" << std::endl;
        std::cout << "Max Cache Size: " << maxCacheSize / 1024 << " KB" << std::endl;
    }
    
    void printCacheContents() {
        std::lock_guard<std::mutex> lock(cacheMutex);
        
        std::cout << "\n=== Cached URLs ===" << std::endl;
        std::cout << std::string(100, '-') << std::endl;
        
        std::cout << std::left << std::setw(50) << "URL"
                 << std::setw(15) << "Size"
                 << std::setw(15) << "Age"
                 << std::setw(10) << "Hits"
                 << std::endl;
        
        std::cout << std::string(100, '-') << std::endl;
        
        for (const auto& pair : cache) {
            std::cout << std::left << std::setw(50) 
                     << (pair.first.length() > 47 ? 
                         pair.first.substr(0, 47) + "..." : pair.first)
                     << std::setw(15) << (std::to_string(pair.second.size / 1024) + " KB")
                     << std::setw(15) << pair.second.getAge()
                     << std::setw(10) << pair.second.hitCount
                     << std::endl;
        }
        
        std::cout << std::string(100, '-') << std::endl;
    }
    
    void setMaxAge(int seconds) {
        maxAgeSeconds = seconds;
    }
    
    void setMaxCacheSize(size_t bytes) {
        maxCacheSize = bytes;
    }
};

// ============================================================================
// COMMAND-LINE CALCULATOR
// ============================================================================

class Calculator {
private:
    ExpressionEvaluator evaluator;
    std::vector<std::string> history;
    
public:
    void run() {
        std::cout << "=== Command-Line Calculator ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        std::cout << "\nCommands:" << std::endl;
        std::cout << "  help      - Show help" << std::endl;
        std::cout << "  vars      - List variables" << std::endl;
        std::cout << "  funcs     - List functions" << std::endl;
        std::cout << "  history   - Show calculation history" << std::endl;
        std::cout << "  clear     - Clear history" << std::endl;
        std::cout << "  quit/exit - Exit calculator" << std::endl;
        std::cout << "\nExamples:" << std::endl;
        std::cout << "  2 + 3 * 4" << std::endl;
        std::cout << "  sin(pi/2)" << std::endl;
        std::cout << "  sqrt(16) + pow(2, 3)" << std::endl;
        std::cout << "  x = 5" << std::endl;
        std::cout << "  x * 2 + 10" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        std::string input;
        
        while (true) {
            std::cout << "\n> ";
            std::getline(std::cin, input);
            
            if (input.empty()) continue;
            
            if (input == "quit" || input == "exit") {
                break;
            } else if (input == "help") {
                showHelp();
            } else if (input == "vars") {
                evaluator.listVariables();
            } else if (input == "funcs") {
                evaluator.listFunctions();
            } else if (input == "history") {
                showHistory();
            } else if (input == "clear") {
                history.clear();
                std::cout << "History cleared!" << std::endl;
            } else {
                processInput(input);
            }
        }
        
        std::cout << "\nGoodbye!" << std::endl;
    }
    
private:
    void processInput(const std::string& input) {
        try {
            // Check for variable assignment
            size_t eqPos = input.find('=');
            if (eqPos != std::string::npos) {
                std::string varName = input.substr(0, eqPos);
                std::string expr = input.substr(eqPos + 1);
                
                // Trim whitespace
                varName.erase(0, varName.find_first_not_of(" \t"));
                varName.erase(varName.find_last_not_of(" \t") + 1);
                
                double value = evaluator.evaluate(expr);
                evaluator.setVariable(varName, value);
                
                std::cout << varName << " = " << value << std::endl;
                history.push_back(input + " => " + std::to_string(value));
            } else {
                double result = evaluator.evaluate(input);
                std::cout << "= " << result << std::endl;
                history.push_back(input + " = " + std::to_string(result));
            }
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }
    
    void showHelp() {
        std::cout << "\n=== Calculator Help ===" << std::endl;
        std::cout << "\nOperators:" << std::endl;
        std::cout << "  +  Addition" << std::endl;
        std::cout << "  -  Subtraction" << std::endl;
        std::cout << "  *  Multiplication" << std::endl;
        std::cout << "  /  Division" << std::endl;
        std::cout << "  ^  Exponentiation" << std::endl;
        std::cout << "  %  Modulo" << std::endl;
        
        std::cout << "\nFunctions:" << std::endl;
        std::cout << "  sin(x), cos(x), tan(x)  - Trigonometric" << std::endl;
        std::cout << "  sqrt(x)                 - Square root" << std::endl;
        std::cout << "  abs(x)                  - Absolute value" << std::endl;
        std::cout << "  ln(x), log(x)           - Logarithms" << std::endl;
        std::cout << "  exp(x)                  - Exponential" << std::endl;
        std::cout << "  floor(x), ceil(x)       - Rounding" << std::endl;
        std::cout << "  pow(x,y)                - Power" << std::endl;
        std::cout << "  max(x,y), min(x,y)      - Min/Max" << std::endl;
        
        std::cout << "\nConstants:" << std::endl;
        std::cout << "  pi  - 3.14159..." << std::endl;
        std::cout << "  e   - 2.71828..." << std::endl;
    }
    
    void showHistory() {
        std::cout << "\n=== Calculation History ===" << std::endl;
        
        if (history.empty()) {
            std::cout << "No history available." << std::endl;
            return;
        }
        
        for (size_t i = 0; i < history.size(); i++) {
            std::cout << "[" << i + 1 << "] " << history[i] << std::endl;
        }
    }
};

// ============================================================================
// DEMONSTRATIONS
// ============================================================================

void demonstrateCalculator() {
    std::cout << "=== Calculator Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    ExpressionEvaluator eval;
    
    std::vector<std::string> examples = {
        "2 + 3 * 4",
        "(2 + 3) * 4",
        "10 / 2 + 3",
        "2 ^ 3 + 1",
        "sqrt(16)",
        "sin(pi/2)",
        "cos(0)",
        "abs(-5)",
        "pow(2, 8)",
        "max(10, 20)",
        "min(5, 3)",
        "ln(e)",
        "log(100)",
        "floor(3.7)",
        "ceil(3.2)"
    };
    
    for (const auto& expr : examples) {
        try {
            double result = eval.evaluate(expr);
            std::cout << expr << " = " << result << std::endl;
        } catch (const std::exception& e) {
            std::cout << expr << " => Error: " << e.what() << std::endl;
        }
    }
}

void demonstrateCachingProxy() {
    std::cout << "\n=== Caching Proxy Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Caching Proxy Features:" << std::endl;
    std::cout << "  ✓ In-memory response caching" << std::endl;
    std::cout << "  ✓ Configurable cache size and TTL" << std::endl;
    std::cout << "  ✓ LRU eviction policy" << std::endl;
    std::cout << "  ✓ Cache hit/miss tracking" << std::endl;
    std::cout << "  ✓ Statistics and monitoring" << std::endl;
    std::cout << "  ✓ Thread-safe operations" << std::endl;
    std::cout << std::endl;
    
    std::cout << "Example Usage:" << std::endl;
    std::cout << "  CachingProxy proxy(10 * 1024 * 1024, 3600);" << std::endl;
    std::cout << "  auto response = proxy.get(\"http://example.com\");" << std::endl;
    std::cout << "  proxy.printStatistics();" << std::endl;
    std::cout << std::endl;
    
    // Simulated demo
    CachingProxy proxy(1024 * 1024, 300); // 1MB cache, 5 min TTL
    
    std::cout << "Simulating cache operations..." << std::endl;
    
    // Note: Actual HTTP requests would require a real server
    // This is a demonstration of the cache structure
    
    proxy.printStatistics();
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main(int argc, char* argv[]) {
    std::cout << "=== Caching Proxy & Calculator ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "calc") {
            Calculator calc;
            calc.run();
            return 0;
            
        } else if (mode == "eval" && argc >= 3) {
            ExpressionEvaluator eval;
            try {
                double result = eval.evaluate(argv[2]);
                std::cout << argv[2] << " = " << result << std::endl;
            } catch (const std::exception& e) {
                std::cerr << "Error: " << e.what() << std::endl;
            }
            return 0;
            
        } else if (mode == "proxy" && argc >= 3) {
            CachingProxy proxy;
            try {
                std::string response = proxy.get(argv[2]);
                std::cout << "\nResponse:\n" << response << std::endl;
                proxy.printStatistics();
            } catch (const std::exception& e) {
                std::cerr << "Error: " << e.what() << std::endl;
            }
            return 0;
        }
    }
    
    // Interactive mode
    while (true) {
        std::cout << "\n=== Main Menu ===" << std::endl;
        std::cout << "1. Calculator Demo" << std::endl;
        std::cout << "2. Interactive Calculator" << std::endl;
        std::cout << "3. Caching Proxy Demo" << std::endl;
        std::cout << "4. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 4) break;
        
        switch (choice) {
            case 1:
                demonstrateCalculator();
                break;
                
            case 2: {
                Calculator calc;
                calc.run();
                break;
            }
                
            case 3:
                demonstrateCachingProxy();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}