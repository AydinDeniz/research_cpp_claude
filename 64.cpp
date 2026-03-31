// ============================================================================
// BINARY SERIALIZER WITH VERSIONING
// ============================================================================

class BinarySerializer {
private:
    struct ClassMetadata {
        std::string className;
        uint32_t version;
        std::map<std::string, std::string> fields; // field name -> type
        
        void serialize(std::ostream& out) const {
            uint32_t nameLen = className.length();
            out.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
            out.write(className.c_str(), nameLen);
            
            out.write(reinterpret_cast<const char*>(&version), sizeof(version));
            
            uint32_t fieldCount = fields.size();
            out.write(reinterpret_cast<const char*>(&fieldCount), sizeof(fieldCount));
            
            for (const auto& field : fields) {
                uint32_t keyLen = field.first.length();
                out.write(reinterpret_cast<const char*>(&keyLen), sizeof(keyLen));
                out.write(field.first.c_str(), keyLen);
                
                uint32_t valLen = field.second.length();
                out.write(reinterpret_cast<const char*>(&valLen), sizeof(valLen));
                out.write(field.second.c_str(), valLen);
            }
        }
        
        void deserialize(std::istream& in) {
            uint32_t nameLen;
            in.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));
            className.resize(nameLen);
            in.read(&className[0], nameLen);
            
            in.read(reinterpret_cast<char*>(&version), sizeof(version));
            
            uint32_t fieldCount;
            in.read(reinterpret_cast<char*>(&fieldCount), sizeof(fieldCount));
            
            for (uint32_t i = 0; i < fieldCount; i++) {
                uint32_t keyLen;
                in.read(reinterpret_cast<char*>(&keyLen), sizeof(keyLen));
                std::string key(keyLen, '\0');
                in.read(&key[0], keyLen);
                
                uint32_t valLen;
                in.read(reinterpret_cast<char*>(&valLen), sizeof(valLen));
                std::string val(valLen, '\0');
                in.read(&val[0], valLen);
                
                fields[key] = val;
            }
        }
    };
    
    struct SerializedObject {
        std::string className;
        std::map<std::string, std::string> data; // field name -> serialized value
        
        void serialize(std::ostream& out) const {
            uint32_t nameLen = className.length();
            out.write(reinterpret_cast<const char*>(&nameLen), sizeof(nameLen));
            out.write(className.c_str(), nameLen);
            
            uint32_t fieldCount = data.size();
            out.write(reinterpret_cast<const char*>(&fieldCount), sizeof(fieldCount));
            
            for (const auto& field : data) {
                uint32_t keyLen = field.first.length();
                out.write(reinterpret_cast<const char*>(&keyLen), sizeof(keyLen));
                out.write(field.first.c_str(), keyLen);
                
                uint32_t valLen = field.second.length();
                out.write(reinterpret_cast<const char*>(&valLen), sizeof(valLen));
                out.write(field.second.c_str(), valLen);
            }
        }
        
        void deserialize(std::istream& in) {
            uint32_t nameLen;
            in.read(reinterpret_cast<char*>(&nameLen), sizeof(nameLen));
            className.resize(nameLen);
            in.read(&className[0], nameLen);
            
            uint32_t fieldCount;
            in.read(reinterpret_cast<char*>(&fieldCount), sizeof(fieldCount));
            
            for (uint32_t i = 0; i < fieldCount; i++) {
                uint32_t keyLen;
                in.read(reinterpret_cast<char*>(&keyLen), sizeof(keyLen));
                std::string key(keyLen, '\0');
                in.read(&key[0], keyLen);
                
                uint32_t valLen;
                in.read(reinterpret_cast<char*>(&valLen), sizeof(valLen));
                std::string val(valLen, '\0');
                in.read(&val[0], valLen);
                
                data[key] = val;
            }
        }
    };
    
    std::map<std::string, ClassMetadata> metadata_;
    std::vector<SerializedObject> objects_;
    
    static const uint32_t MAGIC_NUMBER = 0x42494E53; // "BINS"
    static const uint32_t FILE_VERSION = 1;
    
public:
    void registerClass(const std::string& className, uint32_t version,
                      const std::map<std::string, std::string>& fields) {
        ClassMetadata meta;
        meta.className = className;
        meta.version = version;
        meta.fields = fields;
        metadata_[className] = meta;
    }
    
    void addObject(const std::string& className,
                  const std::map<std::string, std::string>& data) {
        SerializedObject obj;
        obj.className = className;
        obj.data = data;
        objects_.push_back(obj);
    }
    
    bool saveToFile(const std::string& filename) {
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for writing: " << filename << std::endl;
            return false;
        }
        
        // Write header
        file.write(reinterpret_cast<const char*>(&MAGIC_NUMBER), sizeof(MAGIC_NUMBER));
        file.write(reinterpret_cast<const char*>(&FILE_VERSION), sizeof(FILE_VERSION));
        
        // Write timestamp
        time_t now = time(nullptr);
        file.write(reinterpret_cast<const char*>(&now), sizeof(now));
        
        // Write metadata
        uint32_t metaCount = metadata_.size();
        file.write(reinterpret_cast<const char*>(&metaCount), sizeof(metaCount));
        
        for (const auto& meta : metadata_) {
            meta.second.serialize(file);
        }
        
        // Write objects
        uint32_t objCount = objects_.size();
        file.write(reinterpret_cast<const char*>(&objCount), sizeof(objCount));
        
        for (const auto& obj : objects_) {
            obj.serialize(file);
        }
        
        file.close();
        
        std::cout << "Serialized " << metaCount << " class(es) and " 
                 << objCount << " object(s) to " << filename << std::endl;
        
        return true;
    }
    
    bool loadFromFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for reading: " << filename << std::endl;
            return false;
        }
        
        // Read header
        uint32_t magic;
        file.read(reinterpret_cast<char*>(&magic), sizeof(magic));
        
        if (magic != MAGIC_NUMBER) {
            std::cerr << "Invalid file format" << std::endl;
            return false;
        }
        
        uint32_t fileVersion;
        file.read(reinterpret_cast<char*>(&fileVersion), sizeof(fileVersion));
        
        if (fileVersion != FILE_VERSION) {
            std::cerr << "Unsupported file version: " << fileVersion << std::endl;
            return false;
        }
        
        // Read timestamp
        time_t timestamp;
        file.read(reinterpret_cast<char*>(&timestamp), sizeof(timestamp));
        
        std::cout << "File created: " << std::ctime(&timestamp);
        
        // Read metadata
        uint32_t metaCount;
        file.read(reinterpret_cast<char*>(&metaCount), sizeof(metaCount));
        
        metadata_.clear();
        for (uint32_t i = 0; i < metaCount; i++) {
            ClassMetadata meta;
            meta.deserialize(file);
            metadata_[meta.className] = meta;
        }
        
        // Read objects
        uint32_t objCount;
        file.read(reinterpret_cast<char*>(&objCount), sizeof(objCount));
        
        objects_.clear();
        for (uint32_t i = 0; i < objCount; i++) {
            SerializedObject obj;
            obj.deserialize(file);
            objects_.push_back(obj);
        }
        
        file.close();
        
        std::cout << "Deserialized " << metaCount << " class(es) and " 
                 << objCount << " object(s) from " << filename << std::endl;
        
        return true;
    }
    
    void printMetadata() const {
        std::cout << "\n=== Class Metadata ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        for (const auto& meta : metadata_) {
            std::cout << "Class: " << meta.second.className 
                     << " (Version " << meta.second.version << ")" << std::endl;
            std::cout << "Fields:" << std::endl;
            
            for (const auto& field : meta.second.fields) {
                std::cout << "  " << field.first << ": " << field.second << std::endl;
            }
            
            std::cout << std::endl;
        }
    }
    
    void printObjects() const {
        std::cout << "\n=== Serialized Objects ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        for (size_t i = 0; i < objects_.size(); i++) {
            std::cout << "[" << i << "] " << objects_[i].className << std::endl;
            
            for (const auto& field : objects_[i].data) {
                std::cout << "  " << field.first << " = " << field.second << std::endl;
            }
            
            std::cout << std::endl;
        }
    }
    
    const std::vector<SerializedObject>& getObjects() const {
        return objects_;
    }
    
    const std::map<std::string, ClassMetadata>& getMetadata() const {
        return metadata_;
    }
};

// ============================================================================
// CONFIGURATION MERGER
// ============================================================================

class ConfigurationMerger {
private:
    std::shared_ptr<JSONValue> localConfig_;
    std::shared_ptr<JSONValue> remoteConfig_;
    std::shared_ptr<JSONValue> mergedConfig_;
    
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
    
    std::string fetchFromAPI(const std::string& url) {
        initializeWinsock();
        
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
        request << "Accept: application/json\r\n";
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
        
        // Extract JSON body
        size_t bodyStart = response.find("\r\n\r\n");
        if (bodyStart != std::string::npos) {
            return response.substr(bodyStart + 4);
        }
        
        return response;
    }
    
    std::shared_ptr<JSONValue> mergeObjects(std::shared_ptr<JSONValue> local,
                                           std::shared_ptr<JSONValue> remote,
                                           const std::string& strategy) {
        auto merged = JSONValue::createObject();
        
        // Get all keys from both objects
        std::vector<std::string> allKeys;
        
        if (local && local->getType() == JSONValue::OBJECT) {
            auto localKeys = local->getObjectKeys();
            allKeys.insert(allKeys.end(), localKeys.begin(), localKeys.end());
        }
        
        if (remote && remote->getType() == JSONValue::OBJECT) {
            auto remoteKeys = remote->getObjectKeys();
            for (const auto& key : remoteKeys) {
                if (std::find(allKeys.begin(), allKeys.end(), key) == allKeys.end()) {
                    allKeys.push_back(key);
                }
            }
        }
        
        // Merge each key
        for (const auto& key : allKeys) {
            auto localVal = local ? local->getObjectProperty(key) : nullptr;
            auto remoteVal = remote ? remote->getObjectProperty(key) : nullptr;
            
            if (localVal && remoteVal) {
                // Both have the value
                if (strategy == "local-priority") {
                    merged->setObjectProperty(key, localVal);
                } else if (strategy == "remote-priority") {
                    merged->setObjectProperty(key, remoteVal);
                } else if (strategy == "deep-merge") {
                    if (localVal->getType() == JSONValue::OBJECT && 
                        remoteVal->getType() == JSONValue::OBJECT) {
                        merged->setObjectProperty(key, 
                            mergeObjects(localVal, remoteVal, strategy));
                    } else {
                        merged->setObjectProperty(key, remoteVal);
                    }
                }
            } else if (localVal) {
                merged->setObjectProperty(key, localVal);
            } else if (remoteVal) {
                merged->setObjectProperty(key, remoteVal);
            }
        }
        
        return merged;
    }
    
public:
    ConfigurationMerger() {
        localConfig_ = JSONValue::createObject();
        remoteConfig_ = JSONValue::createObject();
        mergedConfig_ = JSONValue::createObject();
    }
    
    ~ConfigurationMerger() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool loadLocalConfig(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open local config: " << filename << std::endl;
            return false;
        }
        
        std::stringstream buffer;
        buffer << file.rdbuf();
        file.close();
        
        JSONParser parser;
        localConfig_ = parser.parse(buffer.str());
        
        std::cout << "Loaded local configuration from " << filename << std::endl;
        return true;
    }
    
    bool loadRemoteConfig(const std::string& url) {
        try {
            std::cout << "Fetching remote configuration from " << url << "..." << std::endl;
            
            std::string jsonData = fetchFromAPI(url);
            
            JSONParser parser;
            remoteConfig_ = parser.parse(jsonData);
            
            std::cout << "Loaded remote configuration successfully" << std::endl;
            return true;
            
        } catch (const std::exception& e) {
            std::cerr << "Failed to load remote config: " << e.what() << std::endl;
            return false;
        }
    }
    
    void merge(const std::string& strategy = "deep-merge") {
        std::cout << "\nMerging configurations with strategy: " << strategy << std::endl;
        
        mergedConfig_ = mergeObjects(localConfig_, remoteConfig_, strategy);
        
        std::cout << "Configuration merged successfully!" << std::endl;
    }
    
    void printLocal() const {
        std::cout << "\n=== Local Configuration ===" << std::endl;
        std::cout << localConfig_->toString() << std::endl;
    }
    
    void printRemote() const {
        std::cout << "\n=== Remote Configuration ===" << std::endl;
        std::cout << remoteConfig_->toString() << std::endl;
    }
    
    void printMerged() const {
        std::cout << "\n=== Merged Configuration ===" << std::endl;
        std::cout << mergedConfig_->toString() << std::endl;
    }
    
    bool saveMerged(const std::string& filename) {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to save merged config" << std::endl;
            return false;
        }
        
        file << mergedConfig_->toString();
        file.close();
        
        std::cout << "Merged configuration saved to " << filename << std::endl;
        return true;
    }
    
    std::shared_ptr<JSONValue> getMergedConfig() const {
        return mergedConfig_;
    }
};

// ============================================================================
// DEMONSTRATIONS
// ============================================================================

void demonstrateBinarySerializer() {
    std::cout << "=== Binary Serializer Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    BinarySerializer serializer;
    
    // Register class metadata
    std::cout << "Registering class metadata..." << std::endl;
    
    serializer.registerClass("Person", 1, {
        {"id", "int"},
        {"name", "string"},
        {"age", "int"},
        {"email", "string"}
    });
    
    serializer.registerClass("Product", 1, {
        {"id", "int"},
        {"name", "string"},
        {"price", "double"},
        {"stock", "int"}
    });
    
    // Add objects
    std::cout << "Adding objects..." << std::endl;
    
    serializer.addObject("Person", {
        {"id", "1"},
        {"name", "Alice Johnson"},
        {"age", "30"},
        {"email", "alice@example.com"}
    });
    
    serializer.addObject("Person", {
        {"id", "2"},
        {"name", "Bob Smith"},
        {"age", "25"},
        {"email", "bob@example.com"}
    });
    
    serializer.addObject("Product", {
        {"id", "101"},
        {"name", "Laptop"},
        {"price", "999.99"},
        {"stock", "50"}
    });
    
    serializer.addObject("Product", {
        {"id", "102"},
        {"name", "Mouse"},
        {"price", "29.99"},
        {"stock", "200"}
    });
    
    // Save to file
    std::cout << "\nSaving to file..." << std::endl;
    serializer.saveToFile("data.bin");
    
    serializer.printMetadata();
    serializer.printObjects();
    
    // Load from file
    std::cout << "\n--- Loading from file ---\n" << std::endl;
    
    BinarySerializer deserializer;
    deserializer.loadFromFile("data.bin");
    
    deserializer.printMetadata();
    deserializer.printObjects();
}

void demonstrateConfigMerger() {
    std::cout << "\n=== Configuration Merger Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create sample local config
    std::cout << "Creating sample local configuration..." << std::endl;
    
    std::ofstream localFile("config_local.json");
    localFile << R"({
  "app": {
    "name": "MyApp",
    "version": "1.0.0",
    "debug": true
  },
  "database": {
    "host": "localhost",
    "port": 5432,
    "name": "myapp_db"
  },
  "features": {
    "authentication": true,
    "logging": true
  }
})";
    localFile.close();
    
    // Create sample remote config (simulated)
    std::cout << "Creating sample remote configuration..." << std::endl;
    
    std::ofstream remoteFile("config_remote.json");
    remoteFile << R"({
  "app": {
    "version": "1.1.0",
    "environment": "production"
  },
  "database": {
    "host": "db.example.com",
    "port": 5432,
    "ssl": true
  },
  "features": {
    "analytics": true,
    "caching": true
  },
  "api": {
    "endpoint": "https://api.example.com",
    "timeout": 30
  }
})";
    remoteFile.close();
    
    ConfigurationMerger merger;
    
    // Load configurations
    merger.loadLocalConfig("config_local.json");
    merger.loadLocalConfig("config_remote.json"); // Simulating remote as local
    
    merger.printLocal();
    
    // Merge with different strategies
    std::cout << "\n--- Strategy: deep-merge ---" << std::endl;
    merger.merge("deep-merge");
    merger.printMerged();
    
    // Save merged config
    merger.saveMerged("config_merged.json");
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main(int argc, char* argv[]) {
    std::cout << "=== Binary Serializer & Config Merger ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "serialize" && argc >= 3) {
            BinarySerializer serializer;
            // Custom serialization logic here
            return 0;
            
        } else if (mode == "deserialize" && argc >= 3) {
            BinarySerializer deserializer;
            deserializer.loadFromFile(argv[2]);
            deserializer.printMetadata();
            deserializer.printObjects();
            return 0;
            
        } else if (mode == "merge" && argc >= 4) {
            ConfigurationMerger merger;
            merger.loadLocalConfig(argv[2]);
            
            if (argc >= 5) {
                merger.loadRemoteConfig(argv[3]);
            }
            
            merger.merge(argc >= 5 ? argv[4] : "deep-merge");
            merger.printMerged();
            
            if (argc >= 6) {
                merger.saveMerged(argv[5]);
            }
            
            return 0;
        }
    }
    
    // Interactive mode
    while (true) {
        std::cout << "\n=== Main Menu ===" << std::endl;
        std::cout << "1. Binary Serializer Demo" << std::endl;
        std::cout << "2. Configuration Merger Demo" << std::endl;
        std::cout << "3. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 3) break;
        
        switch (choice) {
            case 1:
                demonstrateBinarySerializer();
                break;
                
            case 2:
                demonstrateConfigMerger();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}