// ============================================
// API KEY MANAGER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <ctime>
#include <chrono>
#include <sstream>
#include <iomanip>
#include <cstdlib>

// ============================================
// API KEY STRUCTURE
// ============================================

struct APIKey {
    std::string name;
    std::string key;
    std::string token;
    std::chrono::system_clock::time_point expiryTime;
    std::chrono::system_clock::time_point lastRefresh;
    int refreshIntervalMinutes;
    bool isExpired;
    
    APIKey() : refreshIntervalMinutes(60), isExpired(false) {}
    
    bool needsRefresh() const {
        auto now = std::chrono::system_clock::now();
        auto timeSinceRefresh = std::chrono::duration_cast<std::chrono::minutes>(now - lastRefresh);
        return timeSinceRefresh.count() >= refreshIntervalMinutes;
    }
    
    bool isValid() const {
        auto now = std::chrono::system_clock::now();
        return now < expiryTime && !isExpired;
    }
    
    std::string getExpiryTime() const {
        auto time = std::chrono::system_clock::to_time_t(expiryTime);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
    
    std::string getLastRefreshTime() const {
        auto time = std::chrono::system_clock::to_time_t(lastRefresh);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&time));
        return std::string(buffer);
    }
    
    int getMinutesUntilExpiry() const {
        auto now = std::chrono::system_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::minutes>(expiryTime - now);
        return duration.count();
    }
    
    void print() const {
        std::cout << "\n📋 API Key Information:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "  Name: " << name << std::endl;
        std::cout << "  Key: " << key.substr(0, 10) << "..." << std::endl;
        std::cout << "  Token: " << token.substr(0, 10) << "..." << std::endl;
        std::cout << "  Status: " << (isValid() ? "✅ Valid" : "❌ Expired") << std::endl;
        std::cout << "  Expires: " << getExpiryTime() << std::endl;
        std::cout << "  Minutes until expiry: " << getMinutesUntilExpiry() << std::endl;
        std::cout << "  Last refresh: " << getLastRefreshTime() << std::endl;
        std::cout << "  Refresh interval: " << refreshIntervalMinutes << " minutes" << std::endl;
        std::cout << "  Needs refresh: " << (needsRefresh() ? "Yes" : "No") << std::endl;
        std::cout << std::string(70, '─') << std::endl;
    }
};

// ============================================
// API KEY MANAGER CLASS
// ============================================

class APIKeyManager {
private:
    std::map<std::string, APIKey> keys;
    std::string configFile;
    
    std::string generateRandomString(int length) {
        const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        std::string result;
        
        srand(time(nullptr) + rand());
        
        for (int i = 0; i < length; i++) {
            result += charset[rand() % (sizeof(charset) - 1)];
        }
        
        return result;
    }
    
    std::string loadFromEnvironment(const std::string& varName) {
        const char* value = std::getenv(varName.c_str());
        return value ? std::string(value) : "";
    }
    
    void saveToEnvironment(const std::string& varName, const std::string& value) {
#ifdef _WIN32
        _putenv_s(varName.c_str(), value.c_str());
#else
        setenv(varName.c_str(), value.c_str(), 1);
#endif
    }
    
public:
    APIKeyManager(const std::string& configPath = "api_keys.conf") 
        : configFile(configPath) {
        loadFromFile();
    }
    
    ~APIKeyManager() {
        saveToFile();
    }
    
    void addKey(const std::string& name, const std::string& key, 
                int expiryMinutes = 1440, int refreshInterval = 60) {
        APIKey apiKey;
        apiKey.name = name;
        apiKey.key = key;
        apiKey.token = generateRandomString(32);
        apiKey.lastRefresh = std::chrono::system_clock::now();
        apiKey.expiryTime = apiKey.lastRefresh + std::chrono::minutes(expiryMinutes);
        apiKey.refreshIntervalMinutes = refreshInterval;
        apiKey.isExpired = false;
        
        keys[name] = apiKey;
        
        // Save to environment variable
        saveToEnvironment("API_KEY_" + name, key);
        saveToEnvironment("API_TOKEN_" + name, apiKey.token);
        
        std::cout << "✅ API key added: " << name << std::endl;
        apiKey.print();
    }
    
    APIKey* getKey(const std::string& name) {
        auto it = keys.find(name);
        
        if (it == keys.end()) {
            std::cerr << "❌ API key not found: " << name << std::endl;
            return nullptr;
        }
        
        APIKey& key = it->second;
        
        // Check if expired
        if (!key.isValid()) {
            std::cout << "⚠️  API key expired: " << name << std::endl;
            return nullptr;
        }
        
        // Check if needs refresh
        if (key.needsRefresh()) {
            std::cout << "🔄 Refreshing API key: " << name << std::endl;
            refreshKey(name);
        }
        
        return &key;
    }
    
    bool refreshKey(const std::string& name) {
        auto it = keys.find(name);
        
        if (it == keys.end()) {
            std::cerr << "❌ API key not found: " << name << std::endl;
            return false;
        }
        
        APIKey& key = it->second;
        
        // Generate new token
        key.token = generateRandomString(32);
        key.lastRefresh = std::chrono::system_clock::now();
        
        // Update environment variable
        saveToEnvironment("API_TOKEN_" + name, key.token);
        
        std::cout << "✅ API key refreshed: " << name << std::endl;
        std::cout << "🔑 New token: " << key.token.substr(0, 10) << "..." << std::endl;
        
        saveToFile();
        return true;
    }
    
    bool revokeKey(const std::string& name) {
        auto it = keys.find(name);
        
        if (it == keys.end()) {
            std::cerr << "❌ API key not found: " << name << std::endl;
            return false;
        }
        
        it->second.isExpired = true;
        
        std::cout << "🔒 API key revoked: " << name << std::endl;
        
        saveToFile();
        return true;
    }
    
    void removeKey(const std::string& name) {
        keys.erase(name);
        
        // Remove from environment
#ifdef _WIN32
        _putenv_s(("API_KEY_" + name).c_str(), "");
        _putenv_s(("API_TOKEN_" + name).c_str(), "");
#else
        unsetenv(("API_KEY_" + name).c_str());
        unsetenv(("API_TOKEN_" + name).c_str());
#endif
        
        std::cout << "🗑️  API key removed: " << name << std::endl;
        
        saveToFile();
    }
    
    void listKeys() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    API KEYS                                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (keys.empty()) {
            std::cout << "No API keys configured." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(20) << "Name"
                  << std::setw(15) << "Status"
                  << std::setw(20) << "Expires In"
                  << std::setw(15) << "Needs Refresh" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (const auto& pair : keys) {
            const APIKey& key = pair.second;
            
            std::string status = key.isValid() ? "✅ Valid" : "❌ Expired";
            std::string expiresIn = std::to_string(key.getMinutesUntilExpiry()) + " min";
            std::string needsRefresh = key.needsRefresh() ? "Yes" : "No";
            
            std::cout << std::left << std::setw(20) << key.name
                      << std::setw(15) << status
                      << std::setw(20) << expiresIn
                      << std::setw(15) << needsRefresh << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "Total keys: " << keys.size() << std::endl;
    }
    
    void checkAndRefreshAll() {
        std::cout << "🔍 Checking all API keys..." << std::endl;
        
        int refreshed = 0;
        int expired = 0;
        
        for (auto& pair : keys) {
            APIKey& key = pair.second;
            
            if (!key.isValid()) {
                expired++;
                std::cout << "⚠️  Expired: " << key.name << std::endl;
            } else if (key.needsRefresh()) {
                refreshKey(key.name);
                refreshed++;
            }
        }
        
        std::cout << "\n📊 Summary:" << std::endl;
        std::cout << "  Refreshed: " << refreshed << std::endl;
        std::cout << "  Expired: " << expired << std::endl;
    }
    
    void saveToFile() {
        std::ofstream file(configFile);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to save configuration" << std::endl;
            return;
        }
        
        file << "# API Key Configuration File" << std::endl;
        file << "# Format: name|key|token|expiryTime|lastRefresh|refreshInterval|isExpired" << std::endl;
        
        for (const auto& pair : keys) {
            const APIKey& key = pair.second;
            
            auto expiryTime = std::chrono::system_clock::to_time_t(key.expiryTime);
            auto lastRefresh = std::chrono::system_clock::to_time_t(key.lastRefresh);
            
            file << key.name << "|"
                 << key.key << "|"
                 << key.token << "|"
                 << expiryTime << "|"
                 << lastRefresh << "|"
                 << key.refreshIntervalMinutes << "|"
                 << (key.isExpired ? "1" : "0") << std::endl;
        }
        
        file.close();
    }
    
    void loadFromFile() {
        std::ifstream file(configFile);
        
        if (!file.is_open()) {
            std::cout << "📝 No existing configuration found" << std::endl;
            return;
        }
        
        std::string line;
        
        // Skip header lines
        while (std::getline(file, line) && line[0] == '#') {}
        
        do {
            if (line.empty() || line[0] == '#') continue;
            
            std::istringstream iss(line);
            std::string field;
            APIKey key;
            
            std::getline(iss, key.name, '|');
            std::getline(iss, key.key, '|');
            std::getline(iss, key.token, '|');
            
            std::getline(iss, field, '|');
            time_t expiryTime = std::stol(field);
            key.expiryTime = std::chrono::system_clock::from_time_t(expiryTime);
            
            std::getline(iss, field, '|');
            time_t lastRefresh = std::stol(field);
            key.lastRefresh = std::chrono::system_clock::from_time_t(lastRefresh);
            
            std::getline(iss, field, '|');
            key.refreshIntervalMinutes = std::stoi(field);
            
            std::getline(iss, field, '|');
            key.isExpired = (field == "1");
            
            keys[key.name] = key;
            
            // Load to environment
            saveToEnvironment("API_KEY_" + key.name, key.key);
            saveToEnvironment("API_TOKEN_" + key.name, key.token);
            
        } while (std::getline(file, line));
        
        file.close();
        
        std::cout << "✅ Loaded " << keys.size() << " API key(s)" << std::endl;
    }
};

// ============================================
// INTERACTIVE MANAGER
// ============================================

class InteractiveAPIKeyManager {
private:
    APIKeyManager manager;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          API KEY MANAGER                       ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Add new API key" << std::endl;
        std::cout << "  2. Get API key" << std::endl;
        std::cout << "  3. Refresh API key" << std::endl;
        std::cout << "  4. Revoke API key" << std::endl;
        std::cout << "  5. Remove API key" << std::endl;
        std::cout << "  6. List all keys" << std::endl;
        std::cout << "  7. Check and refresh all" << std::endl;
        std::cout << "  8. Load from environment variable" << std::endl;
        std::cout << "  9. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📝 Enter key name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    std::cout << "🔑 Enter API key: ";
                    std::string key;
                    std::getline(std::cin, key);
                    
                    std::cout << "⏱️  Expiry time (minutes, default 1440): ";
                    std::string input;
                    std::getline(std::cin, input);
                    int expiry = input.empty() ? 1440 : std::stoi(input);
                    
                    std::cout << "🔄 Refresh interval (minutes, default 60): ";
                    std::getline(std::cin, input);
                    int refresh = input.empty() ? 60 : std::stoi(input);
                    
                    manager.addKey(name, key, expiry, refresh);
                    break;
                }
                
                case 2: {
                    std::cout << "\n📝 Enter key name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    APIKey* key = manager.getKey(name);
                    if (key) {
                        key->print();
                    }
                    break;
                }
                
                case 3: {
                    std::cout << "\n📝 Enter key name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    manager.refreshKey(name);
                    break;
                }
                
                case 4: {
                    std::cout << "\n📝 Enter key name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    manager.revokeKey(name);
                    break;
                }
                
                case 5: {
                    std::cout << "\n📝 Enter key name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    manager.removeKey(name);
                    break;
                }
                
                case 6:
                    manager.listKeys();
                    break;
                
                case 7:
                    manager.checkAndRefreshAll();
                    break;
                
                case 8: {
                    std::cout << "\n📝 Enter environment variable name: ";
                    std::string varName;
                    std::getline(std::cin, varName);
                    
                    const char* value = std::getenv(varName.c_str());
                    if (value) {
                        std::cout << "✅ Value: " << value << std::endl;
                    } else {
                        std::cout << "❌ Environment variable not found" << std::endl;
                    }
                    break;
                }
                
                case 9:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice" << std::endl;
            }
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          API KEY MANAGER                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    InteractiveAPIKeyManager manager;
    manager.run();
    
    return 0;
}