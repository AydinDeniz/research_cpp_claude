#include <iostream>
#include <fstream>
#include <map>
#include <string>
#include <sstream>

std::map<std::string, std::string> loadConfig(const std::string& filename) {
    std::map<std::string, std::string> config;
    std::ifstream file(filename);
    std::string line;
    
    while (std::getline(file, line)) {
        size_t pos = line.find('=');
        if (pos != std::string::npos && pos > 0 && pos < line.length() - 1) {
            std::string key = line.substr(0, pos);
            std::string value = line.substr(pos + 1);
            
            key.erase(0, key.find_first_not_of(" \t"));
            key.erase(key.find_last_not_of(" \t") + 1);
            value.erase(0, value.find_first_not_of(" \t"));
            value.erase(value.find_last_not_of(" \t") + 1);
            
            if (!key.empty() && !value.empty()) {
                config[key] = value;
            }
        }
    }
    
    return config;
}

int main() {
    auto config = loadConfig("config.txt");
    
    for (const auto& pair : config) {
        std::cout << pair.first << " = " << pair.second << std::endl;
    }
    
    return 0;
}