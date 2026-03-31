#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <functional>
#include <algorithm>
#include <iomanip>
#include <sstream>
#include <cstring>

#ifdef _WIN32
    #include <windows.h>
    #define PLUGIN_EXT ".dll"
    #define EXPORT_API __declspec(dllexport)
    typedef HMODULE LibraryHandle;
#else
    #include <dlfcn.h>
    #define PLUGIN_EXT ".so"
    #define EXPORT_API __attribute__((visibility("default")))
    typedef void* LibraryHandle;
#endif

#include <dirent.h>
#include <sys/stat.h>

// ============================================================================
// PLUGIN INTERFACE
// ============================================================================

// Base interface for all plugins
class IPlugin {
public:
    virtual ~IPlugin() = default;
    
    virtual std::string getName() const = 0;
    virtual std::string getVersion() const = 0;
    virtual std::string getDescription() const = 0;
    virtual std::string getAuthor() const = 0;
};

// Algorithm plugin interface
class IAlgorithmPlugin : public IPlugin {
public:
    virtual ~IAlgorithmPlugin() = default;
    
    // Execute algorithm with input data
    virtual std::string execute(const std::string& input) = 0;
    
    // Get algorithm category
    virtual std::string getCategory() const = 0;
    
    // Get expected input format
    virtual std::string getInputFormat() const = 0;
    
    // Get output format
    virtual std::string getOutputFormat() const = 0;
};

// Data processor plugin interface
class IDataProcessor : public IPlugin {
public:
    virtual ~IDataProcessor() = default;
    
    virtual std::vector<int> process(const std::vector<int>& data) = 0;
    virtual std::string getProcessorType() const = 0;
};

// Plugin factory function types
typedef IAlgorithmPlugin* (*CreateAlgorithmPluginFunc)();
typedef void (*DestroyAlgorithmPluginFunc)(IAlgorithmPlugin*);
typedef IDataProcessor* (*CreateDataProcessorFunc)();
typedef void (*DestroyDataProcessorFunc)(IDataProcessor*);

// ============================================================================
// PLUGIN METADATA
// ============================================================================

struct PluginMetadata {
    std::string name;
    std::string version;
    std::string description;
    std::string author;
    std::string category;
    std::string type;
    std::string filePath;
    
    void print() const {
        std::cout << "  Name: " << name << std::endl;
        std::cout << "  Version: " << version << std::endl;
        std::cout << "  Author: " << author << std::endl;
        std::cout << "  Type: " << type << std::endl;
        std::cout << "  Category: " << category << std::endl;
        std::cout << "  Description: " << description << std::endl;
        std::cout << "  File: " << filePath << std::endl;
    }
};

// ============================================================================
// PLUGIN LOADER
// ============================================================================

class PluginLoader {
private:
    struct LoadedPlugin {
        LibraryHandle handle;
        std::unique_ptr<IPlugin> instance;
        PluginMetadata metadata;
        
        CreateAlgorithmPluginFunc createAlgorithm;
        DestroyAlgorithmPluginFunc destroyAlgorithm;
        CreateDataProcessorFunc createProcessor;
        DestroyDataProcessorFunc destroyProcessor;
        
        LoadedPlugin() : handle(nullptr), createAlgorithm(nullptr),
                        destroyAlgorithm(nullptr), createProcessor(nullptr),
                        destroyProcessor(nullptr) {}
    };
    
    std::map<std::string, LoadedPlugin> loadedPlugins;
    std::vector<std::string> searchPaths;
    
    LibraryHandle loadLibrary(const std::string& path) {
#ifdef _WIN32
        return LoadLibraryA(path.c_str());
#else
        return dlopen(path.c_str(), RTLD_LAZY);
#endif
    }
    
    void* getSymbol(LibraryHandle handle, const std::string& symbol) {
#ifdef _WIN32
        return (void*)GetProcAddress(handle, symbol.c_str());
#else
        return dlsym(handle, symbol.c_str());
#endif
    }
    
    void closeLibrary(LibraryHandle handle) {
        if (handle) {
#ifdef _WIN32
            FreeLibrary(handle);
#else
            dlclose(handle);
#endif
        }
    }
    
    std::string getLastError() {
#ifdef _WIN32
        DWORD error = GetLastError();
        char buffer[256];
        FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM, nullptr, error,
                      0, buffer, sizeof(buffer), nullptr);
        return std::string(buffer);
#else
        const char* error = dlerror();
        return error ? std::string(error) : "Unknown error";
#endif
    }
    
    bool fileExists(const std::string& path) {
        struct stat buffer;
        return (stat(path.c_str(), &buffer) == 0);
    }
    
    std::vector<std::string> listFiles(const std::string& directory,
                                       const std::string& extension) {
        std::vector<std::string> files;
        
        DIR* dir = opendir(directory.c_str());
        if (!dir) return files;
        
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string filename = entry->d_name;
            if (filename.length() > extension.length() &&
                filename.substr(filename.length() - extension.length()) == extension) {
                files.push_back(directory + "/" + filename);
            }
        }
        
        closedir(dir);
        return files;
    }
    
public:
    PluginLoader() {
        searchPaths.push_back("./plugins");
        searchPaths.push_back(".");
    }
    
    ~PluginLoader() {
        unloadAll();
    }
    
    void addSearchPath(const std::string& path) {
        searchPaths.push_back(path);
    }
    
    bool loadPlugin(const std::string& pluginPath) {
        if (!fileExists(pluginPath)) {
            std::cerr << "Error: Plugin file not found: " << pluginPath << std::endl;
            return false;
        }
        
        LibraryHandle handle = loadLibrary(pluginPath);
        if (!handle) {
            std::cerr << "Error loading plugin: " << getLastError() << std::endl;
            return false;
        }
        
        LoadedPlugin plugin;
        plugin.handle = handle;
        plugin.metadata.filePath = pluginPath;
        
        // Try to load as algorithm plugin
        plugin.createAlgorithm = (CreateAlgorithmPluginFunc)getSymbol(
            handle, "createAlgorithmPlugin");
        plugin.destroyAlgorithm = (DestroyAlgorithmPluginFunc)getSymbol(
            handle, "destroyAlgorithmPlugin");
        
        if (plugin.createAlgorithm && plugin.destroyAlgorithm) {
            IAlgorithmPlugin* instance = plugin.createAlgorithm();
            if (instance) {
                plugin.instance.reset(instance);
                plugin.metadata.name = instance->getName();
                plugin.metadata.version = instance->getVersion();
                plugin.metadata.description = instance->getDescription();
                plugin.metadata.author = instance->getAuthor();
                plugin.metadata.category = instance->getCategory();
                plugin.metadata.type = "Algorithm";
                
                loadedPlugins[plugin.metadata.name] = std::move(plugin);
                
                std::cout << "Loaded algorithm plugin: " << plugin.metadata.name 
                         << " v" << plugin.metadata.version << std::endl;
                return true;
            }
        }
        
        // Try to load as data processor plugin
        plugin.createProcessor = (CreateDataProcessorFunc)getSymbol(
            handle, "createDataProcessor");
        plugin.destroyProcessor = (DestroyDataProcessorFunc)getSymbol(
            handle, "destroyDataProcessor");
        
        if (plugin.createProcessor && plugin.destroyProcessor) {
            IDataProcessor* instance = plugin.createProcessor();
            if (instance) {
                plugin.instance.reset(instance);
                plugin.metadata.name = instance->getName();
                plugin.metadata.version = instance->getVersion();
                plugin.metadata.description = instance->getDescription();
                plugin.metadata.author = instance->getAuthor();
                plugin.metadata.category = instance->getProcessorType();
                plugin.metadata.type = "DataProcessor";
                
                loadedPlugins[plugin.metadata.name] = std::move(plugin);
                
                std::cout << "Loaded data processor plugin: " << plugin.metadata.name 
                         << " v" << plugin.metadata.version << std::endl;
                return true;
            }
        }
        
        closeLibrary(handle);
        std::cerr << "Error: Invalid plugin format" << std::endl;
        return false;
    }
    
    void loadAllFromDirectory(const std::string& directory) {
        std::cout << "Scanning directory: " << directory << std::endl;
        
        auto files = listFiles(directory, PLUGIN_EXT);
        
        std::cout << "Found " << files.size() << " plugin file(s)" << std::endl;
        
        for (const auto& file : files) {
            loadPlugin(file);
        }
    }
    
    void discoverAndLoadPlugins() {
        for (const auto& path : searchPaths) {
            loadAllFromDirectory(path);
        }
    }
    
    bool unloadPlugin(const std::string& name) {
        auto it = loadedPlugins.find(name);
        if (it == loadedPlugins.end()) {
            std::cerr << "Error: Plugin not found: " << name << std::endl;
            return false;
        }
        
        LoadedPlugin& plugin = it->second;
        
        // Destroy instance
        if (plugin.instance) {
            if (plugin.destroyAlgorithm) {
                plugin.destroyAlgorithm(
                    dynamic_cast<IAlgorithmPlugin*>(plugin.instance.get()));
            } else if (plugin.destroyProcessor) {
                plugin.destroyProcessor(
                    dynamic_cast<IDataProcessor*>(plugin.instance.get()));
            }
            plugin.instance.release();
        }
        
        // Close library
        closeLibrary(plugin.handle);
        
        loadedPlugins.erase(it);
        
        std::cout << "Unloaded plugin: " << name << std::endl;
        return true;
    }
    
    void unloadAll() {
        std::vector<std::string> names;
        for (const auto& pair : loadedPlugins) {
            names.push_back(pair.first);
        }
        
        for (const auto& name : names) {
            unloadPlugin(name);
        }
    }
    
    IAlgorithmPlugin* getAlgorithmPlugin(const std::string& name) {
        auto it = loadedPlugins.find(name);
        if (it != loadedPlugins.end() && it->second.metadata.type == "Algorithm") {
            return dynamic_cast<IAlgorithmPlugin*>(it->second.instance.get());
        }
        return nullptr;
    }
    
    IDataProcessor* getDataProcessor(const std::string& name) {
        auto it = loadedPlugins.find(name);
        if (it != loadedPlugins.end() && it->second.metadata.type == "DataProcessor") {
            return dynamic_cast<IDataProcessor*>(it->second.instance.get());
        }
        return nullptr;
    }
    
    std::vector<PluginMetadata> getLoadedPlugins() const {
        std::vector<PluginMetadata> plugins;
        for (const auto& pair : loadedPlugins) {
            plugins.push_back(pair.second.metadata);
        }
        return plugins;
    }
    
    std::vector<std::string> getPluginsByType(const std::string& type) const {
        std::vector<std::string> names;
        for (const auto& pair : loadedPlugins) {
            if (pair.second.metadata.type == type) {
                names.push_back(pair.first);
            }
        }
        return names;
    }
    
    std::vector<std::string> getPluginsByCategory(const std::string& category) const {
        std::vector<std::string> names;
        for (const auto& pair : loadedPlugins) {
            if (pair.second.metadata.category == category) {
                names.push_back(pair.first);
            }
        }
        return names;
    }
    
    void printLoadedPlugins() const {
        std::cout << "\n=== Loaded Plugins ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        if (loadedPlugins.empty()) {
            std::cout << "No plugins loaded" << std::endl;
        } else {
            for (const auto& pair : loadedPlugins) {
                std::cout << "\n[" << pair.first << "]" << std::endl;
                pair.second.metadata.print();
            }
        }
        
        std::cout << std::string(80, '-') << std::endl;
        std::cout << "Total: " << loadedPlugins.size() << " plugin(s)" << std::endl;
        std::cout << std::endl;
    }
    
    size_t getPluginCount() const {
        return loadedPlugins.size();
    }
};

// ============================================================================
// EXAMPLE PLUGIN IMPLEMENTATIONS (to be compiled as shared libraries)
// ============================================================================

// Plugin 1: String Reverser
class StringReverserPlugin : public IAlgorithmPlugin {
public:
    std::string getName() const override {
        return "StringReverser";
    }
    
    std::string getVersion() const override {
        return "1.0.0";
    }
    
    std::string getDescription() const override {
        return "Reverses the input string";
    }
    
    std::string getAuthor() const override {
        return "Plugin Developer";
    }
    
    std::string getCategory() const override {
        return "String Manipulation";
    }
    
    std::string getInputFormat() const override {
        return "Plain text string";
    }
    
    std::string getOutputFormat() const override {
        return "Reversed string";
    }
    
    std::string execute(const std::string& input) override {
        std::string result = input;
        std::reverse(result.begin(), result.end());
        return result;
    }
};

extern "C" {
    EXPORT_API IAlgorithmPlugin* createAlgorithmPlugin() {
        return new StringReverserPlugin();
    }
    
    EXPORT_API void destroyAlgorithmPlugin(IAlgorithmPlugin* plugin) {
        delete plugin;
    }
}

// Plugin 2: ROT13 Cipher
class ROT13Plugin : public IAlgorithmPlugin {
public:
    std::string getName() const override {
        return "ROT13";
    }
    
    std::string getVersion() const override {
        return "1.0.0";
    }
    
    std::string getDescription() const override {
        return "Applies ROT13 cipher to the input";
    }
    
    std::string getAuthor() const override {
        return "Crypto Team";
    }
    
    std::string getCategory() const override {
        return "Encryption";
    }
    
    std::string getInputFormat() const override {
        return "Plain text";
    }
    
    std::string getOutputFormat() const override {
        return "ROT13 encoded text";
    }
    
    std::string execute(const std::string& input) override {
        std::string result = input;
        for (char& c : result) {
            if (c >= 'a' && c <= 'z') {
                c = 'a' + (c - 'a' + 13) % 26;
            } else if (c >= 'A' && c <= 'Z') {
                c = 'A' + (c - 'A' + 13) % 26;
            }
        }
        return result;
    }
};

// Plugin 3: Bubble Sort Processor
class BubbleSortPlugin : public IDataProcessor {
public:
    std::string getName() const override {
        return "BubbleSort";
    }
    
    std::string getVersion() const override {
        return "1.0.0";
    }
    
    std::string getDescription() const override {
        return "Sorts data using bubble sort algorithm";
    }
    
    std::string getAuthor() const override {
        return "Algorithm Team";
    }
    
    std::string getProcessorType() const override {
        return "Sorting";
    }
    
    std::vector<int> process(const std::vector<int>& data) override {
        std::vector<int> result = data;
        
        for (size_t i = 0; i < result.size(); i++) {
            for (size_t j = 0; j < result.size() - i - 1; j++) {
                if (result[j] > result[j + 1]) {
                    std::swap(result[j], result[j + 1]);
                }
            }
        }
        
        return result;
    }
};

extern "C" {
    EXPORT_API IDataProcessor* createDataProcessor() {
        return new BubbleSortPlugin();
    }
    
    EXPORT_API void destroyDataProcessor(IDataProcessor* processor) {
        delete processor;
    }
}

// ============================================================================
// PLUGIN MANAGER WITH EXECUTION ENGINE
// ============================================================================

class PluginManager {
private:
    PluginLoader loader;
    
    std::map<std::string, std::vector<std::string>> executionHistory;
    
public:
    PluginManager() {}
    
    void initialize() {
        std::cout << "Initializing Plugin Manager..." << std::endl;
        loader.discoverAndLoadPlugins();
        std::cout << "Loaded " << loader.getPluginCount() << " plugin(s)" << std::endl;
    }
    
    bool executeAlgorithm(const std::string& pluginName, 
                         const std::string& input,
                         std::string& output) {
        IAlgorithmPlugin* plugin = loader.getAlgorithmPlugin(pluginName);
        if (!plugin) {
            std::cerr << "Error: Algorithm plugin not found: " << pluginName 
                     << std::endl;
            return false;
        }
        
        std::cout << "\nExecuting: " << pluginName << std::endl;
        std::cout << "Input: " << input << std::endl;
        
        try {
            output = plugin->execute(input);
            
            std::cout << "Output: " << output << std::endl;
            
            executionHistory[pluginName].push_back(
                "Input: " + input + " -> Output: " + output);
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "Error executing plugin: " << e.what() << std::endl;
            return false;
        }
    }
    
    bool processData(const std::string& processorName,
                    const std::vector<int>& input,
                    std::vector<int>& output) {
        IDataProcessor* processor = loader.getDataProcessor(processorName);
        if (!processor) {
            std::cerr << "Error: Data processor not found: " << processorName 
                     << std::endl;
            return false;
        }
        
        std::cout << "\nProcessing with: " << processorName << std::endl;
        std::cout << "Input: ";
        for (int val : input) std::cout << val << " ";
        std::cout << std::endl;
        
        try {
            output = processor->process(input);
            
            std::cout << "Output: ";
            for (int val : output) std::cout << val << " ";
            std::cout << std::endl;
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "Error processing data: " << e.what() << std::endl;
            return false;
        }
    }
    
    void listPlugins() const {
        loader.printLoadedPlugins();
    }
    
    void listByCategory(const std::string& category) const {
        auto plugins = loader.getPluginsByCategory(category);
        
        std::cout << "\nPlugins in category '" << category << "':" << std::endl;
        for (const auto& name : plugins) {
            std::cout << "  - " << name << std::endl;
        }
        std::cout << std::endl;
    }
    
    void printExecutionHistory() const {
        std::cout << "\n=== Execution History ===" << std::endl;
        
        for (const auto& pair : executionHistory) {
            std::cout << "\n[" << pair.first << "]" << std::endl;
            for (const auto& entry : pair.second) {
                std::cout << "  " << entry << std::endl;
            }
        }
        
        std::cout << std::endl;
    }
    
    PluginLoader& getLoader() {
        return loader;
    }
};

// ============================================================================
// DEMONSTRATION AND INTERACTIVE MODE
// ============================================================================

void demonstratePluginSystem() {
    std::cout << "=== Plugin System Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    PluginManager manager;
    manager.initialize();
    
    manager.listPlugins();
    
    // Execute algorithm plugins
    std::string output;
    
    manager.executeAlgorithm("StringReverser", "Hello World", output);
    manager.executeAlgorithm("ROT13", "Hello World", output);
    
    // Execute data processor
    std::vector<int> data = {64, 34, 25, 12, 22, 11, 90};
    std::vector<int> sorted;
    
    manager.processData("BubbleSort", data, sorted);
    
    manager.printExecutionHistory();
}

void interactiveMode() {
    std::cout << "\n=== Interactive Plugin Manager ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    PluginManager manager;
    manager.initialize();
    
    while (true) {
        std::cout << "\n1. List all plugins" << std::endl;
        std::cout << "2. List by category" << std::endl;
        std::cout << "3. Execute algorithm plugin" << std::endl;
        std::cout << "4. Execute data processor" << std::endl;
        std::cout << "5. Load plugin" << std::endl;
        std::cout << "6. Unload plugin" << std::endl;
        std::cout << "7. Show execution history" << std::endl;
        std::cout << "8. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 8) break;
        
        switch (choice) {
            case 1:
                manager.listPlugins();
                break;
                
            case 2: {
                std::cout << "Category: ";
                std::string category;
                std::getline(std::cin, category);
                manager.listByCategory(category);
                break;
            }
            
            case 3: {
                std::cout << "Plugin name: ";
                std::string name;
                std::getline(std::cin, name);
                
                std::cout << "Input: ";
                std::string input;
                std::getline(std::cin, input);
                
                std::string output;
                manager.executeAlgorithm(name, input, output);
                break;
            }
            
            case 4: {
                std::cout << "Processor name: ";
                std::string name;
                std::getline(std::cin, name);
                
                std::cout << "Enter numbers (space-separated): ";
                std::string line;
                std::getline(std::cin, line);
                
                std::vector<int> input;
                std::istringstream iss(line);
                int num;
                while (iss >> num) {
                    input.push_back(num);
                }
                
                std::vector<int> output;
                manager.processData(name, input, output);
                break;
            }
            
            case 5: {
                std::cout << "Plugin path: ";
                std::string path;
                std::getline(std::cin, path);
                
                manager.getLoader().loadPlugin(path);
                break;
            }
            
            case 6: {
                std::cout << "Plugin name: ";
                std::string name;
                std::getline(std::cin, name);
                
                manager.getLoader().unloadPlugin(name);
                break;
            }
            
            case 7:
                manager.printExecutionHistory();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
}

// ============================================================================
// BUILD INSTRUCTIONS GENERATOR
// ============================================================================

void generateBuildInstructions() {
    std::cout << "\n=== Build Instructions for Plugins ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "To build plugins as shared libraries:\n" << std::endl;
    
#ifdef _WIN32
    std::cout << "Windows (MSVC):" << std::endl;
    std::cout << "  cl /LD /EHsc plugin_reverser.cpp /Fe:StringReverser.dll" << std::endl;
    std::cout << "  cl /LD /EHsc plugin_rot13.cpp /Fe:ROT13.dll" << std::endl;
    std::cout << "  cl /LD /EHsc plugin_bubblesort.cpp /Fe:BubbleSort.dll" << std::endl;
    
    std::cout << "\nWindows (MinGW):" << std::endl;
    std::cout << "  g++ -shared -o StringReverser.dll plugin_reverser.cpp" << std::endl;
    std::cout << "  g++ -shared -o ROT13.dll plugin_rot13.cpp" << std::endl;
    std::cout << "  g++ -shared -o BubbleSort.dll plugin_bubblesort.cpp" << std::endl;
#else
    std::cout << "Linux/macOS:" << std::endl;
    std::cout << "  g++ -shared -fPIC -o StringReverser.so plugin_reverser.cpp" << std::endl;
    std::cout << "  g++ -shared -fPIC -o ROT13.so plugin_rot13.cpp" << std::endl;
    std::cout << "  g++ -shared -fPIC -o BubbleSort.so plugin_bubblesort.cpp" << std::endl;
#endif
    
    std::cout << "\nPlace compiled plugins in './plugins' directory" << std::endl;
    std::cout << std::endl;
}

int main(int argc, char* argv[]) {
    std::cout << "=== Dynamic Plugin Loader System ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    generateBuildInstructions();
    
    if (argc > 1 && std::string(argv[1]) == "--demo") {
        demonstratePluginSystem();
    } else {
        interactiveMode();
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}