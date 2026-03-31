#include <iostream>
#include <string>
#include <vector>
#include <memory>

#ifdef _WIN32
    #include <windows.h>
    #define LIBRARY_HANDLE HMODULE
    #define LOAD_LIBRARY(path) LoadLibraryA(path)
    #define GET_FUNCTION(handle, name) GetProcAddress(handle, name)
    #define CLOSE_LIBRARY(handle) FreeLibrary(handle)
    #define LIBRARY_EXT ".dll"
#else
    #include <dlfcn.h>
    #define LIBRARY_HANDLE void*
    #define LOAD_LIBRARY(path) dlopen(path, RTLD_LAZY)
    #define GET_FUNCTION(handle, name) dlsym(handle, name)
    #define CLOSE_LIBRARY(handle) dlclose(handle)
    #define LIBRARY_EXT ".so"
#endif

typedef void (*PluginInitFunc)();
typedef void (*PluginExecuteFunc)();
typedef void (*PluginCleanupFunc)();

class Plugin {
private:
    LIBRARY_HANDLE handle;
    std::string name;
    PluginInitFunc initFunc;
    PluginExecuteFunc executeFunc;
    PluginCleanupFunc cleanupFunc;

public:
    Plugin(const std::string& path) : handle(nullptr), initFunc(nullptr), executeFunc(nullptr), cleanupFunc(nullptr) {
        handle = LOAD_LIBRARY(path.c_str());
        if (!handle) {
            throw std::runtime_error("Failed to load plugin: " + path);
        }

        name = path;

        initFunc = (PluginInitFunc)GET_FUNCTION(handle, "plugin_init");
        executeFunc = (PluginExecuteFunc)GET_FUNCTION(handle, "plugin_execute");
        cleanupFunc = (PluginCleanupFunc)GET_FUNCTION(handle, "plugin_cleanup");
    }

    ~Plugin() {
        if (handle) {
            CLOSE_LIBRARY(handle);
        }
    }

    void init() {
        if (initFunc) {
            initFunc();
        }
    }

    void execute() {
        if (executeFunc) {
            executeFunc();
        }
    }

    void cleanup() {
        if (cleanupFunc) {
            cleanupFunc();
        }
    }

    std::string getName() const {
        return name;
    }
};

class PluginManager {
private:
    std::vector<std::unique_ptr<Plugin>> plugins;

public:
    void loadPlugin(const std::string& path) {
        try {
            auto plugin = std::make_unique<Plugin>(path);
            plugin->init();
            plugins.push_back(std::move(plugin));
            std::cout << "Loaded plugin: " << path << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "Error loading plugin: " << e.what() << std::endl;
        }
    }

    void executeAll() {
        for (auto& plugin : plugins) {
            plugin->execute();
        }
    }

    void cleanup() {
        for (auto& plugin : plugins) {
            plugin->cleanup();
        }
        plugins.clear();
    }

    ~PluginManager() {
        cleanup();
    }
};

int main() {
    PluginManager manager;

    manager.loadPlugin("plugin1" LIBRARY_EXT);
    manager.loadPlugin("plugin2" LIBRARY_EXT);

    std::cout << "\nExecuting all plugins:\n";
    manager.executeAll();

    std::cout << "\nCleaning up plugins...\n";
    manager.cleanup();

    return 0;
}
#ifdef _WIN32
    #define EXPORT __declspec(dllexport)
#else
    #define EXPORT
#endif

#include <iostream>

extern "C" {
    EXPORT void plugin_init() {
        std::cout << "Plugin 1 initialized" << std::endl;
    }

    EXPORT void plugin_execute() {
        std::cout << "Plugin 1 executing..." << std::endl;
    }

    EXPORT void plugin_cleanup() {
        std::cout << "Plugin 1 cleanup" << std::endl;
    }
}
#ifdef _WIN32
    #define EXPORT __declspec(dllexport)
#else
    #define EXPORT
#endif

#include <iostream>

extern "C" {
    EXPORT void plugin_init() {
        std::cout << "Plugin 2 initialized" << std::endl;
    }

    EXPORT void plugin_execute() {
        std::cout << "Plugin 2 executing..." << std::endl;
    }

    EXPORT void plugin_cleanup() {
        std::cout << "Plugin 2 cleanup" << std::endl;
    }
}