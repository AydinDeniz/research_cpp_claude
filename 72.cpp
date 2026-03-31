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
// INI CONFIGURATION MANAGER
// ============================================================================

class ConfigValue {
private:
    std::string value;
    
public:
    ConfigValue() = default;
    ConfigValue(const std::string& val) : value(val) {}
    
    std::string asString() const {
        return value;
    }
    
    int asInt() const {
        try {
            return std::stoi(value);
        } catch (...) {
            return 0;
        }
    }
    
    double asDouble() const {
        try {
            return std::stod(value);
        } catch (...) {
            return 0.0;
        }
    }
    
    bool asBool() const {
        std::string lower = value;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        return (lower == "true" || lower == "1" || lower == "yes" || lower == "on");
    }
    
    std::vector<std::string> asArray(char delimiter = ',') const {
        std::vector<std::string> result;
        std::stringstream ss(value);
        std::string item;
        
        while (std::getline(ss, item, delimiter)) {
            // Trim whitespace
            item.erase(0, item.find_first_not_of(" \t"));
            item.erase(item.find_last_not_of(" \t") + 1);
            result.push_back(item);
        }
        
        return result;
    }
    
    void setValue(const std::string& val) {
        value = val;
    }
    
    bool isEmpty() const {
        return value.empty();
    }
};

class ConfigSection {
private:
    std::string name;
    std::map<std::string, ConfigValue> values;
    std::map<std::string, std::shared_ptr<ConfigSection>> subsections;
    
public:
    ConfigSection(const std::string& sectionName = "") : name(sectionName) {}
    
    void set(const std::string& key, const std::string& value) {
        values[key] = ConfigValue(value);
    }
    
    ConfigValue get(const std::string& key) const {
        auto it = values.find(key);
        return (it != values.end()) ? it->second : ConfigValue();
    }
    
    bool has(const std::string& key) const {
        return values.find(key) != values.end();
    }
    
    void addSubsection(const std::string& name, 
                      std::shared_ptr<ConfigSection> section) {
        subsections[name] = section;
    }
    
    std::shared_ptr<ConfigSection> getSubsection(const std::string& name) {
        auto it = subsections.find(name);
        return (it != subsections.end()) ? it->second : nullptr;
    }
    
    bool hasSubsection(const std::string& name) const {
        return subsections.find(name) != subsections.end();
    }
    
    std::vector<std::string> getKeys() const {
        std::vector<std::string> keys;
        for (const auto& pair : values) {
            keys.push_back(pair.first);
        }
        return keys;
    }
    
    std::vector<std::string> getSubsectionNames() const {
        std::vector<std::string> names;
        for (const auto& pair : subsections) {
            names.push_back(pair.first);
        }
        return names;
    }
    
    std::string getName() const { return name; }
    
    void print(int indent = 0) const {
        std::string indentStr(indent * 2, ' ');
        
        if (!name.empty()) {
            std::cout << indentStr << "[" << name << "]" << std::endl;
        }
        
        for (const auto& pair : values) {
            std::cout << indentStr << pair.first << " = " 
                     << pair.second.asString() << std::endl;
        }
        
        for (const auto& pair : subsections) {
            std::cout << std::endl;
            pair.second->print(indent + 1);
        }
    }
};

class ConfigManager {
private:
    std::map<std::string, std::shared_ptr<ConfigSection>> sections;
    std::string filename;
    
    std::string trim(const std::string& str) {
        size_t first = str.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        
        size_t last = str.find_last_not_of(" \t\r\n");
        return str.substr(first, last - first + 1);
    }
    
    bool isComment(const std::string& line) {
        return line.empty() || line[0] == ';' || line[0] == '#';
    }
    
    bool isSectionHeader(const std::string& line, std::string& sectionName) {
        if (line.front() == '[' && line.back() == ']') {
            sectionName = line.substr(1, line.length() - 2);
            return true;
        }
        return false;
    }
    
    bool parseKeyValue(const std::string& line, std::string& key, 
                      std::string& value) {
        size_t pos = line.find('=');
        if (pos != std::string::npos) {
            key = trim(line.substr(0, pos));
            value = trim(line.substr(pos + 1));
            
            // Remove quotes if present
            if (value.length() >= 2 && 
                ((value.front() == '"' && value.back() == '"') ||
                 (value.front() == '\'' && value.back() == '\''))) {
                value = value.substr(1, value.length() - 2);
            }
            
            return true;
        }
        return false;
    }
    
    std::vector<std::string> parseSectionPath(const std::string& path) {
        std::vector<std::string> parts;
        std::stringstream ss(path);
        std::string part;
        
        while (std::getline(ss, part, '.')) {
            parts.push_back(part);
        }
        
        return parts;
    }
    
public:
    ConfigManager() = default;
    
    bool load(const std::string& file) {
        filename = file;
        sections.clear();
        
        std::ifstream infile(filename);
        if (!infile.is_open()) {
            std::cerr << "Failed to open config file: " << filename << std::endl;
            return false;
        }
        
        std::shared_ptr<ConfigSection> currentSection = nullptr;
        std::string line;
        int lineNumber = 0;
        
        while (std::getline(infile, line)) {
            lineNumber++;
            line = trim(line);
            
            if (isComment(line)) continue;
            
            std::string sectionName;
            if (isSectionHeader(line, sectionName)) {
                // Handle nested sections (e.g., [parent.child])
                auto parts = parseSectionPath(sectionName);
                
                if (parts.size() == 1) {
                    // Top-level section
                    currentSection = std::make_shared<ConfigSection>(parts[0]);
                    sections[parts[0]] = currentSection;
                } else {
                    // Nested section
                    auto parent = getSection(parts[0]);
                    if (!parent) {
                        parent = std::make_shared<ConfigSection>(parts[0]);
                        sections[parts[0]] = parent;
                    }
                    
                    for (size_t i = 1; i < parts.size() - 1; i++) {
                        auto child = parent->getSubsection(parts[i]);
                        if (!child) {
                            child = std::make_shared<ConfigSection>(parts[i]);
                            parent->addSubsection(parts[i], child);
                        }
                        parent = child;
                    }
                    
                    currentSection = std::make_shared<ConfigSection>(
                        parts.back());
                    parent->addSubsection(parts.back(), currentSection);
                }
                
            } else {
                std::string key, value;
                if (parseKeyValue(line, key, value)) {
                    if (currentSection) {
                        currentSection->set(key, value);
                    } else {
                        std::cerr << "Warning: Key-value pair outside section at line " 
                                 << lineNumber << std::endl;
                    }
                }
            }
        }
        
        infile.close();
        return true;
    }
    
    bool save(const std::string& file = "") {
        std::string outputFile = file.empty() ? filename : file;
        
        std::ofstream outfile(outputFile);
        if (!outfile.is_open()) {
            std::cerr << "Failed to open file for writing: " << outputFile 
                     << std::endl;
            return false;
        }
        
        for (const auto& pair : sections) {
            writeSectionToFile(outfile, pair.second, "");
            outfile << std::endl;
        }
        
        outfile.close();
        return true;
    }
    
    void writeSectionToFile(std::ofstream& file, 
                           std::shared_ptr<ConfigSection> section,
                           const std::string& prefix) {
        std::string fullName = prefix.empty() ? section->getName() : 
                              prefix + "." + section->getName();
        
        file << "[" << fullName << "]" << std::endl;
        
        for (const auto& key : section->getKeys()) {
            file << key << " = " << section->get(key).asString() << std::endl;
        }
        
        for (const auto& subName : section->getSubsectionNames()) {
            file << std::endl;
            writeSectionToFile(file, section->getSubsection(subName), fullName);
        }
    }
    
    std::shared_ptr<ConfigSection> getSection(const std::string& path) {
        auto parts = parseSectionPath(path);
        
        if (parts.empty()) return nullptr;
        
        auto section = sections[parts[0]];
        if (!section) return nullptr;
        
        for (size_t i = 1; i < parts.size(); i++) {
            section = section->getSubsection(parts[i]);
            if (!section) return nullptr;
        }
        
        return section;
    }
    
    ConfigValue get(const std::string& section, const std::string& key) {
        auto sec = getSection(section);
        return sec ? sec->get(key) : ConfigValue();
    }
    
    void set(const std::string& section, const std::string& key, 
            const std::string& value) {
        auto sec = getSection(section);
        if (!sec) {
            sec = std::make_shared<ConfigSection>(section);
            sections[section] = sec;
        }
        sec->set(key, value);
    }
    
    bool has(const std::string& section, const std::string& key) {
        auto sec = getSection(section);
        return sec ? sec->has(key) : false;
    }
    
    std::vector<std::string> getSectionNames() const {
        std::vector<std::string> names;
        for (const auto& pair : sections) {
            names.push_back(pair.first);
        }
        return names;
    }
    
    void print() const {
        std::cout << "=== Configuration ===" << std::endl;
        for (const auto& pair : sections) {
            pair.second->print();
            std::cout << std::endl;
        }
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