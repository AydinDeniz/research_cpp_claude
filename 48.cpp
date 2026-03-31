// ============================================
// DYNAMIC MODULE LOADER
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <functional>

#ifdef _WIN32
    #include <windows.h>
    #define LIBRARY_HANDLE HMODULE
    #define LOAD_LIBRARY(path) LoadLibraryA(path)
    #define GET_SYMBOL(handle, name) GetProcAddress(handle, name)
    #define CLOSE_LIBRARY(handle) FreeLibrary(handle)
    #define LIBRARY_EXTENSION ".dll"
#else
    #include <dlfcn.h>
    #define LIBRARY_HANDLE void*
    #define LOAD_LIBRARY(path) dlopen(path, RTLD_LAZY)
    #define GET_SYMBOL(handle, name) dlsym(handle, name)
    #define CLOSE_LIBRARY(handle) dlclose(handle)
    #define LIBRARY_EXTENSION ".so"
#endif

// ============================================
// PLUGIN INTERFACE
// ============================================

struct PluginInfo {
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    
    void print() const {
        std::cout << "\n📦 Plugin Information:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Name: " << name << std::endl;
        std::cout << "  Version: " << version << std::endl;
        std::cout << "  Author: " << author << std::endl;
        std::cout << "  Description: " << description << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
};

// Function pointer types
typedef PluginInfo (*GetPluginInfoFunc)();
typedef void (*InitPluginFunc)();
typedef void (*CleanupPluginFunc)();
typedef int (*ExecuteFunc)(int, int);
typedef const char* (*ProcessStringFunc)(const char*);

// ============================================
// MODULE INFO STRUCTURE
// ============================================

struct ModuleInfo {
    std::string path;
    LIBRARY_HANDLE handle;
    PluginInfo info;
    std::map<std::string, void*> symbols;
    
    ModuleInfo() : handle(nullptr) {}
};

// ============================================
// DYNAMIC MODULE LOADER CLASS
// ============================================

class DynamicModuleLoader {
private:
    std::map<std::string, ModuleInfo> loadedModules;
    
    std::string getLastError() {
#ifdef _WIN32
        DWORD error = GetLastError();
        char buffer[256];
        FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, NULL, error, 0, buffer, sizeof(buffer), NULL);
        return std::string(buffer);
#else
        const char* error = dlerror();
        return error ? std::string(error) : "Unknown error";
#endif
    }
    
public:
    ~DynamicModuleLoader() {
        unloadAll();
    }
    
    bool loadModule(const std::string& moduleName, const std::string& path) {
        std::cout << "📚 Loading module: " << moduleName << std::endl;
        std::cout << "📁 Path: " << path << std::endl;
        
        LIBRARY_HANDLE handle = LOAD_LIBRARY(path.c_str());
        
        if (!handle) {
            std::cerr << "❌ Failed to load module: " << getLastError() << std::endl;
            return false;
        }
        
        ModuleInfo module;
        module.path = path;
        module.handle = handle;
        
        // Try to get plugin info
        GetPluginInfoFunc getInfo = (GetPluginInfoFunc)GET_SYMBOL(handle, "getPluginInfo");
        if (getInfo) {
            module.info = getInfo();
        } else {
            module.info.name = moduleName;
            module.info.version = "Unknown";
            module.info.author = "Unknown";
            module.info.description = "No description available";
        }
        
        // Try to call init function
        InitPluginFunc initFunc = (InitPluginFunc)GET_SYMBOL(handle, "initPlugin");
        if (initFunc) {
            std::cout << "🔧 Initializing plugin..." << std::endl;
            initFunc();
        }
        
        loadedModules[moduleName] = module;
        
        std::cout << "✅ Module loaded successfully!" << std::endl;
        module.info.print();
        
        return true;
    }
    
    void* getSymbol(const std::string& moduleName, const std::string& symbolName) {
        auto it = loadedModules.find(moduleName);
        
        if (it == loadedModules.end()) {
            std::cerr << "❌ Module not loaded: " << moduleName << std::endl;
            return nullptr;
        }
        
        // Check cache
        auto symIt = it->second.symbols.find(symbolName);
        if (symIt != it->second.symbols.end()) {
            return symIt->second;
        }
        
        // Load symbol
        void* symbol = GET_SYMBOL(it->second.handle, symbolName.c_str());
        
        if (!symbol) {
            std::cerr << "❌ Symbol not found: " << symbolName << std::endl;
            std::cerr << "   Error: " << getLastError() << std::endl;
            return nullptr;
        }
        
        // Cache symbol
        it->second.symbols[symbolName] = symbol;
        
        std::cout << "✅ Symbol loaded: " << symbolName << std::endl;
        return symbol;
    }
    
    template<typename FuncType>
    FuncType getFunction(const std::string& moduleName, const std::string& functionName) {
        void* symbol = getSymbol(moduleName, functionName);
        return reinterpret_cast<FuncType>(symbol);
    }
    
    bool unloadModule(const std::string& moduleName) {
        auto it = loadedModules.find(moduleName);
        
        if (it == loadedModules.end()) {
            std::cerr << "❌ Module not loaded: " << moduleName << std::endl;
            return false;
        }
        
        std::cout << "🗑️  Unloading module: " << moduleName << std::endl;
        
        // Call cleanup function if available
        CleanupPluginFunc cleanupFunc = (CleanupPluginFunc)GET_SYMBOL(it->second.handle, "cleanupPlugin");
        if (cleanupFunc) {
            std::cout << "🧹 Cleaning up plugin..." << std::endl;
            cleanupFunc();
        }
        
        CLOSE_LIBRARY(it->second.handle);
        loadedModules.erase(it);
        
        std::cout << "✅ Module unloaded" << std::endl;
        return true;
    }
    
    void unloadAll() {
        std::cout << "🗑️  Unloading all modules..." << std::endl;
        
        for (auto& pair : loadedModules) {
            CleanupPluginFunc cleanupFunc = (CleanupPluginFunc)GET_SYMBOL(pair.second.handle, "cleanupPlugin");
            if (cleanupFunc) {
                cleanupFunc();
            }
            CLOSE_LIBRARY(pair.second.handle);
        }
        
        loadedModules.clear();
        std::cout << "✅ All modules unloaded" << std::endl;
    }
    
    void listModules() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    LOADED MODULES                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (loadedModules.empty()) {
            std::cout << "No modules loaded." << std::endl;
            return;
        }
        
        for (const auto& pair : loadedModules) {
            std::cout << "📦 " << pair.first << std::endl;
            std::cout << "   Version: " << pair.second.info.version << std::endl;
            std::cout << "   Path: " << pair.second.path << std::endl;
            std::cout << "   Symbols cached: " << pair.second.symbols.size() << std::endl;
            std::cout << std::endl;
        }
    }
    
    bool isModuleLoaded(const std::string& moduleName) const {
        return loadedModules.find(moduleName) != loadedModules.end();
    }
};

// ============================================
// CREATE EXAMPLE PLUGIN
// ============================================

void createExamplePlugin() {
    std::cout << "📝 Creating example plugin..." << std::endl;
    
    std::ofstream file("example_plugin.cpp");
    
    file << R"(
#include <iostream>
#include <cstring>

// Plugin interface
struct PluginInfo {
    const char* name;
    const char* version;
    const char* author;
    const char* description;
};

// Export functions
extern "C" {
    PluginInfo getPluginInfo() {
        PluginInfo info;
        info.name = "Example Plugin";
        info.version = "1.0.0";
        info.author = "Plugin Developer";
        info.description = "A simple example plugin for demonstration";
        return info;
    }
    
    void initPlugin() {
        std::cout << "🔧 Example Plugin: Initializing..." << std::endl;
    }
    
    void cleanupPlugin() {
        std::cout << "🧹 Example Plugin: Cleaning up..." << std::endl;
    }
    
    int add(int a, int b) {
        return a + b;
    }
    
    int multiply(int a, int b) {
        return a * b;
    }
    
    const char* processString(const char* input) {
        static char buffer[256];
        snprintf(buffer, sizeof(buffer), "Processed: %s", input);
        return buffer;
    }
    
    void printMessage(const char* message) {
        std::cout << "📢 Plugin says: " << message << std::endl;
    }
}
)";
    
    file.close();
    
    std::cout << "✅ Example plugin created: example_plugin.cpp" << std::endl;
    std::cout << "\n📝 Compile with:" << std::endl;
    
#ifdef _WIN32
    std::cout << "  g++ -shared -o example_plugin.dll example_plugin.cpp" << std::endl;
#else
    std::cout << "  g++ -shared -fPIC -o example_plugin.so example_plugin.cpp" << std::endl;
#endif
}

// ============================================
// INTERACTIVE LOADER
// ============================================

class InteractiveLoader {
private:
    DynamicModuleLoader loader;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║       DYNAMIC MODULE LOADER MENU               ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Load module" << std::endl;
        std::cout << "  2. Unload module" << std::endl;
        std::cout << "  3. List loaded modules" << std::endl;
        std::cout << "  4. Execute function" << std::endl;
        std::cout << "  5. Create example plugin" << std::endl;
        std::cout << "  6. Exit" << std::endl;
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
                    std::cout << "\n📝 Enter module name: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    std::cout << "📁 Enter module path: ";
                    std::string path;
                    std::getline(std::cin, path);
                    
                    loader.loadModule(name, path);
                    break;
                }
                
                case 2: {
                    std::cout << "\n📝 Enter module name to unload: ";
                    std::string name;
                    std::getline(std::cin, name);
                    
                    loader.unloadModule(name);
                    break;
                }
                
                case 3:
                    loader.listModules();
                    break;
                
                case 4: {
                    std::cout << "\n📝 Enter module name: ";
                    std::string moduleName;
                    std::getline(std::cin, moduleName);
                    
                    std::cout << "🔧 Enter function name: ";
                    std::string funcName;
                    std::getline(std::cin, funcName);
                    
                    std::cout << "\nSelect function type:" << std::endl;
                    std::cout << "  1. int func(int, int)" << std::endl;
                    std::cout << "  2. const char* func(const char*)" << std::endl;
                    std::cout << "  3. void func(const char*)" << std::endl;
                    std::cout << "Choice: ";
                    
                    int funcType;
                    std::cin >> funcType;
                    std::cin.ignore();
                    
                    if (funcType == 1) {
                        ExecuteFunc func = loader.getFunction<ExecuteFunc>(moduleName, funcName);
                        if (func) {
                            std::cout << "Enter first number: ";
                            int a;
                            std::cin >> a;
                            std::cout << "Enter second number: ";
                            int b;
                            std::cin >> b;
                            std::cin.ignore();
                            
                            int result = func(a, b);
                            std::cout << "✅ Result: " << result << std::endl;
                        }
                    } else if (funcType == 2) {
                        ProcessStringFunc func = loader.getFunction<ProcessStringFunc>(moduleName, funcName);
                        if (func) {
                            std::cout << "Enter string: ";
                            std::string input;
                            std::getline(std::cin, input);
                            
                            const char* result = func(input.c_str());
                            std::cout << "✅ Result: " << result << std::endl;
                        }
                    } else if (funcType == 3) {
                        typedef void (*VoidFunc)(const char*);
                        VoidFunc func = loader.getFunction<VoidFunc>(moduleName, funcName);
                        if (func) {
                            std::cout << "Enter message: ";
                            std::string message;
                            std::getline(std::cin, message);
                            
                            func(message.c_str());
                        }
                    }
                    break;
                }
                
                case 5:
                    createExamplePlugin();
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
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║        DYNAMIC MODULE LOADER                   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    InteractiveLoader loader;
    loader.run();
    
    return 0;
}