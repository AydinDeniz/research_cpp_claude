// ============================================
// PLUGIN INTERFACE HEADER
// ============================================

#ifndef PLUGIN_INTERFACE_H
#define PLUGIN_INTERFACE_H

#include <string>

// Plugin interface version
#define PLUGIN_API_VERSION 1

// Plugin information structure
struct PluginInfo {
    std::string name;
    std::string version;
    std::string author;
    std::string description;
};

// Plugin interface class
class IPlugin {
public:
    virtual ~IPlugin() {}
    
    // Get plugin information
    virtual PluginInfo getInfo() const = 0;
    
    // Initialize plugin
    virtual bool initialize() = 0;
    
    // Execute plugin functionality
    virtual std::string execute(const std::string& input) = 0;
    
    // Shutdown plugin
    virtual void shutdown() = 0;
    
    // Get API version
    virtual int getAPIVersion() const { return PLUGIN_API_VERSION; }
};

// Plugin creation/destruction functions
extern "C" {
    typedef IPlugin* (*CreatePluginFunc)();
    typedef void (*DestroyPluginFunc)(IPlugin*);
}

#endif // PLUGIN_INTERFACE_H
// ============================================
// UPPERCASE PLUGIN
// ============================================

#include "plugin_interface.h"
#include <algorithm>
#include <cctype>

class UppercasePlugin : public IPlugin {
public:
    PluginInfo getInfo() const override {
        PluginInfo info;
        info.name = "Uppercase Converter";
        info.version = "1.0.0";
        info.author = "Plugin Developer";
        info.description = "Converts text to uppercase";
        return info;
    }
    
    bool initialize() override {
        return true;
    }
    
    std::string execute(const std::string& input) override {
        std::string result = input;
        std::transform(result.begin(), result.end(), result.begin(), ::toupper);
        return result;
    }
    
    void shutdown() override {
        // Cleanup if needed
    }
};

extern "C" {
    IPlugin* createPlugin() {
        return new UppercasePlugin();
    }
    
    void destroyPlugin(IPlugin* plugin) {
        delete plugin;
    }
}
// ============================================
// UPPERCASE PLUGIN
// ============================================

#include "plugin_interface.h"
#include <algorithm>
#include <cctype>

class UppercasePlugin : public IPlugin {
public:
    PluginInfo getInfo() const override {
        PluginInfo info;
        info.name = "Uppercase Converter";
        info.version = "1.0.0";
        info.author = "Plugin Developer";
        info.description = "Converts text to uppercase";
        return info;
    }
    
    bool initialize() override {
        return true;
    }
    
    std::string execute(const std::string& input) override {
        std::string result = input;
        std::transform(result.begin(), result.end(), result.begin(), ::toupper);
        return result;
    }
    
    void shutdown() override {
        // Cleanup if needed
    }
};

extern "C" {
    IPlugin* createPlugin() {
        return new UppercasePlugin();
    }
    
    void destroyPlugin(IPlugin* plugin) {
        delete plugin;
    }
}
// ============================================
// REVERSE PLUGIN
// ============================================

#include "plugin_interface.h"
#include <algorithm>

class ReversePlugin : public IPlugin {
public:
    PluginInfo getInfo() const override {
        PluginInfo info;
        info.name = "String Reverser";
        info.version = "1.0.0";
        info.author = "Plugin Developer";
        info.description = "Reverses input string";
        return info;
    }
    
    bool initialize() override {
        return true;
    }
    
    std::string execute(const std::string& input) override {
        std::string result = input;
        std::reverse(result.begin(), result.end());
        return result;
    }
    
    void shutdown() override {
        // Cleanup if needed
    }
};

extern "C" {
    IPlugin* createPlugin() {
        return new ReversePlugin();
    }
    
    void destroyPlugin(IPlugin* plugin) {
        delete plugin;
    }
}
// ============================================
// WORD COUNT PLUGIN
// ============================================

#include "plugin_interface.h"
#include <sstream>

class WordCountPlugin : public IPlugin {
public:
    PluginInfo getInfo() const override {
        PluginInfo info;
        info.name = "Word Counter";
        info.version = "1.0.0";
        info.author = "Plugin Developer";
        info.description = "Counts words in text";
        return info;
    }
    
    bool initialize() override {
        return true;
    }
    
    std::string execute(const std::string& input) override {
        std::istringstream iss(input);
        std::string word;
        int count = 0;
        
        while (iss >> word) {
            count++;
        }
        
        return "Word count: " + std::to_string(count);
    }
    
    void shutdown() override {
        // Cleanup if needed
    }
};

extern "C" {
    IPlugin* createPlugin() {
        return new WordCountPlugin();
    }
    
    void destroyPlugin(IPlugin* plugin) {
        delete plugin;
    }
}
// ============================================
// PLUGIN MANAGER APPLICATION
// ============================================

#include "plugin_interface.h"
#include <iostream>
#include <vector>
#include <string>
#include <iomanip>
#include <memory>

#ifdef _WIN32
    #include <windows.h>
    #define LIBRARY_HANDLE HMODULE
    #define LOAD_LIBRARY(path) LoadLibraryA(path)
    #define GET_FUNCTION(handle, name) GetProcAddress(handle, name)
    #define CLOSE_LIBRARY(handle) FreeLibrary(handle)
    #define LIBRARY_EXTENSION ".dll"
#else
    #include <dlfcn.h>
    #define LIBRARY_HANDLE void*
    #define LOAD_LIBRARY(path) dlopen(path, RTLD_LAZY)
    #define GET_FUNCTION(handle, name) dlsym(handle, name)
    #define CLOSE_LIBRARY(handle) dlclose(handle)
    #define LIBRARY_EXTENSION ".so"
#endif

// ============================================
// PLUGIN WRAPPER
// ============================================

class PluginWrapper {
private:
    LIBRARY_HANDLE libraryHandle;
    IPlugin* plugin;
    CreatePluginFunc createFunc;
    DestroyPluginFunc destroyFunc;
    std::string libraryPath;
    
public:
    PluginWrapper() : libraryHandle(nullptr), plugin(nullptr), 
                     createFunc(nullptr), destroyFunc(nullptr) {}
    
    ~PluginWrapper() {
        unload();
    }
    
    bool load(const std::string& path) {
        libraryPath = path;
        
        std::cout << "📦 Loading plugin: " << path << std::endl;
        
        libraryHandle = LOAD_LIBRARY(path.c_str());
        if (!libraryHandle) {
            std::cerr << "❌ Failed to load library: " << path << std::endl;
#ifndef _WIN32
            std::cerr << "   Error: " << dlerror() << std::endl;
#endif
            return false;
        }
        
        createFunc = (CreatePluginFunc)GET_FUNCTION(libraryHandle, "createPlugin");
        destroyFunc = (DestroyPluginFunc)GET_FUNCTION(libraryHandle, "destroyPlugin");
        
        if (!createFunc || !destroyFunc) {
            std::cerr << "❌ Failed to find plugin functions" << std::endl;
            CLOSE_LIBRARY(libraryHandle);
            libraryHandle = nullptr;
            return false;
        }
        
        plugin = createFunc();
        if (!plugin) {
            std::cerr << "❌ Failed to create plugin instance" << std::endl;
            CLOSE_LIBRARY(libraryHandle);
            libraryHandle = nullptr;
            return false;
        }
        
        if (!plugin->initialize()) {
            std::cerr << "❌ Plugin initialization failed" << std::endl;
            destroyFunc(plugin);
            CLOSE_LIBRARY(libraryHandle);
            libraryHandle = nullptr;
            plugin = nullptr;
            return false;
        }
        
        PluginInfo info = plugin->getInfo();
        std::cout << "✅ Loaded: " << info.name << " v" << info.version << std::endl;
        
        return true;
    }
    
    void unload() {
        if (plugin) {
            plugin->shutdown();
            destroyFunc(plugin);
            plugin = nullptr;
        }
        
        if (libraryHandle) {
            CLOSE_LIBRARY(libraryHandle);
            libraryHandle = nullptr;
        }
    }
    
    IPlugin* getPlugin() { return plugin; }
    const std::string& getPath() const { return libraryPath; }
    bool isLoaded() const { return plugin != nullptr; }
};

// ============================================
// PLUGIN MANAGER
// ============================================

class PluginManager {
private:
    std::vector<std::unique_ptr<PluginWrapper>> plugins;
    
public:
    ~PluginManager() {
        unloadAll();
    }
    
    bool loadPlugin(const std::string& path) {
        auto wrapper = std::make_unique<PluginWrapper>();
        
        if (wrapper->load(path)) {
            plugins.push_back(std::move(wrapper));
            return true;
        }
        
        return false;
    }
    
    void unloadAll() {
        std::cout << "\n🧹 Unloading all plugins..." << std::endl;
        plugins.clear();
    }
    
    void listPlugins() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    LOADED PLUGINS                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (plugins.empty()) {
            std::cout << "No plugins loaded." << std::endl;
            return;
        }
        
        for (size_t i = 0; i < plugins.size(); i++) {
            IPlugin* plugin = plugins[i]->getPlugin();
            PluginInfo info = plugin->getInfo();
            
            std::cout << "[" << (i + 1) << "] " << info.name << std::endl;
            std::cout << "    Version: " << info.version << std::endl;
            std::cout << "    Author: " << info.author << std::endl;
            std::cout << "    Description: " << info.description << std::endl;
            std::cout << "    Path: " << plugins[i]->getPath() << std::endl;
            std::cout << std::endl;
        }
    }
    
    void executePlugin(size_t index, const std::string& input) {
        if (index >= plugins.size()) {
            std::cout << "❌ Invalid plugin index" << std::endl;
            return;
        }
        
        IPlugin* plugin = plugins[index]->getPlugin();
        PluginInfo info = plugin->getInfo();
        
        std::cout << "\n🚀 Executing: " << info.name << std::endl;
        std::cout << "📥 Input: " << input << std::endl;
        
        std::string result = plugin->execute(input);
        
        std::cout << "📤 Output: " << result << std::endl;
    }
    
    void executeAll(const std::string& input) {
        std::cout << "\n🚀 Executing all plugins..." << std::endl;
        std::cout << "📥 Input: " << input << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (size_t i = 0; i < plugins.size(); i++) {
            IPlugin* plugin = plugins[i]->getPlugin();
            PluginInfo info = plugin->getInfo();
            
            std::string result = plugin->execute(input);
            
            std::cout << "\n[" << info.name << "]" << std::endl;
            std::cout << "  Output: " << result << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
    }
    
    size_t getPluginCount() const {
        return plugins.size();
    }
};

// ============================================
// INTERACTIVE INTERFACE
// ============================================

class PluginSystemInterface {
private:
    PluginManager manager;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          PLUGIN SYSTEM MENU                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Load plugin" << std::endl;
        std::cout << "  2. List plugins" << std::endl;
        std::cout << "  3. Execute specific plugin" << std::endl;
        std::cout << "  4. Execute all plugins" << std::endl;
        std::cout << "  5. Unload all plugins" << std::endl;
        std::cout << "  6. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      DYNAMIC PLUGIN LOADING SYSTEM             ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📂 Enter plugin path (e.g., ./plugin_uppercase" 
                              << LIBRARY_EXTENSION << "): ";
                    std::string path;
                    std::getline(std::cin, path);
                    
                    manager.loadPlugin(path);
                    break;
                }
                
                case 2:
                    manager.listPlugins();
                    break;
                
                case 3: {
                    if (manager.getPluginCount() == 0) {
                        std::cout << "❌ No plugins loaded" << std::endl;
                        break;
                    }
                    
                    manager.listPlugins();
                    
                    std::cout << "Enter plugin number: ";
                    size_t index;
                    std::cin >> index;
                    std::cin.ignore();
                    
                    std::cout << "Enter input text: ";
                    std::string input;
                    std::getline(std::cin, input);
                    
                    manager.executePlugin(index - 1, input);
                    break;
                }
                
                case 4: {
                    if (manager.getPluginCount() == 0) {
                        std::cout << "❌ No plugins loaded" << std::endl;
                        break;
                    }
                    
                    std::cout << "Enter input text: ";
                    std::string input;
                    std::getline(std::cin, input);
                    
                    manager.executeAll(input);
                    break;
                }
                
                case 5:
                    manager.unloadAll();
                    break;
                
                case 6:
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
    PluginSystemInterface interface;
    interface.run();
    
    return 0;
}