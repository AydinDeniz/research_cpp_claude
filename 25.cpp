// ============================================
// DIRECTORY WATCHER (FILE SYSTEM MONITOR)
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <chrono>
#include <iomanip>
#include <ctime>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <sys/inotify.h>
    #include <unistd.h>
    #include <limits.h>
    #include <poll.h>
    #include <cstring>
#endif

// ============================================
// FILE EVENT TYPES
// ============================================

enum class FileEventType {
    CREATED,
    DELETED,
    MODIFIED,
    RENAMED_OLD,
    RENAMED_NEW,
    UNKNOWN
};

// ============================================
// FILE EVENT STRUCTURE
// ============================================

struct FileEvent {
    FileEventType type;
    std::string filename;
    std::string oldFilename;  // For rename events
    std::chrono::system_clock::time_point timestamp;
    
    FileEvent(FileEventType t, const std::string& name) 
        : type(t), filename(name), timestamp(std::chrono::system_clock::now()) {}
    
    std::string getTypeString() const {
        switch (type) {
            case FileEventType::CREATED: return "CREATED";
            case FileEventType::DELETED: return "DELETED";
            case FileEventType::MODIFIED: return "MODIFIED";
            case FileEventType::RENAMED_OLD: return "RENAMED_FROM";
            case FileEventType::RENAMED_NEW: return "RENAMED_TO";
            default: return "UNKNOWN";
        }
    }
    
    std::string getTimestamp() const {
        auto time = std::chrono::system_clock::to_time_t(timestamp);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            timestamp.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S")
            << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
    std::string getEmoji() const {
        switch (type) {
            case FileEventType::CREATED: return "➕";
            case FileEventType::DELETED: return "🗑️";
            case FileEventType::MODIFIED: return "✏️";
            case FileEventType::RENAMED_OLD: return "📝";
            case FileEventType::RENAMED_NEW: return "📝";
            default: return "❓";
        }
    }
};

// ============================================
// DIRECTORY WATCHER CLASS (WINDOWS)
// ============================================

#ifdef _WIN32

class DirectoryWatcher {
private:
    std::string watchPath;
    HANDLE dirHandle;
    bool running;
    
    std::vector<FileEvent> events;
    
    FileEventType getEventType(DWORD action) {
        switch (action) {
            case FILE_ACTION_ADDED:
                return FileEventType::CREATED;
            case FILE_ACTION_REMOVED:
                return FileEventType::DELETED;
            case FILE_ACTION_MODIFIED:
                return FileEventType::MODIFIED;
            case FILE_ACTION_RENAMED_OLD_NAME:
                return FileEventType::RENAMED_OLD;
            case FILE_ACTION_RENAMED_NEW_NAME:
                return FileEventType::RENAMED_NEW;
            default:
                return FileEventType::UNKNOWN;
        }
    }
    
public:
    DirectoryWatcher(const std::string& path) 
        : watchPath(path), dirHandle(INVALID_HANDLE_VALUE), running(false) {
        
        dirHandle = CreateFileA(
            watchPath.c_str(),
            FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,
            NULL
        );
        
        if (dirHandle == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Failed to open directory: " + watchPath);
        }
        
        std::cout << "👁️  Watching directory: " << watchPath << std::endl;
    }
    
    ~DirectoryWatcher() {
        stop();
        if (dirHandle != INVALID_HANDLE_VALUE) {
            CloseHandle(dirHandle);
        }
    }
    
    void start() {
        running = true;
        
        char buffer[4096];
        DWORD bytesReturned;
        
        while (running) {
            BOOL result = ReadDirectoryChangesW(
                dirHandle,
                buffer,
                sizeof(buffer),
                FALSE,  // Don't watch subdirectories
                FILE_NOTIFY_CHANGE_FILE_NAME | 
                FILE_NOTIFY_CHANGE_DIR_NAME |
                FILE_NOTIFY_CHANGE_SIZE |
                FILE_NOTIFY_CHANGE_LAST_WRITE,
                &bytesReturned,
                NULL,
                NULL
            );
            
            if (!result) {
                std::cerr << "ReadDirectoryChangesW failed" << std::endl;
                break;
            }
            
            if (bytesReturned == 0) {
                continue;
            }
            
            FILE_NOTIFY_INFORMATION* fni = (FILE_NOTIFY_INFORMATION*)buffer;
            
            while (true) {
                // Convert wide string to regular string
                int nameLength = fni->FileNameLength / sizeof(WCHAR);
                std::wstring wideFilename(fni->FileName, nameLength);
                std::string filename(wideFilename.begin(), wideFilename.end());
                
                FileEventType eventType = getEventType(fni->Action);
                FileEvent event(eventType, filename);
                
                events.push_back(event);
                printEvent(event);
                
                if (fni->NextEntryOffset == 0) {
                    break;
                }
                
                fni = (FILE_NOTIFY_INFORMATION*)((BYTE*)fni + fni->NextEntryOffset);
            }
        }
    }
    
    void stop() {
        running = false;
    }
    
    void printEvent(const FileEvent& event) {
        std::cout << "[" << event.getTimestamp() << "] "
                  << event.getEmoji() << " "
                  << std::setw(15) << std::left << event.getTypeString()
                  << " " << event.filename << std::endl;
    }
    
    const std::vector<FileEvent>& getEvents() const {
        return events;
    }
};

#else

// ============================================
// DIRECTORY WATCHER CLASS (LINUX)
// ============================================

class DirectoryWatcher {
private:
    std::string watchPath;
    int inotifyFd;
    int watchDescriptor;
    bool running;
    
    std::vector<FileEvent> events;
    std::map<int, std::string> renameMap;  // For tracking rename events
    
    FileEventType getEventType(uint32_t mask) {
        if (mask & IN_CREATE) {
            return FileEventType::CREATED;
        } else if (mask & IN_DELETE) {
            return FileEventType::DELETED;
        } else if (mask & IN_MODIFY) {
            return FileEventType::MODIFIED;
        } else if (mask & IN_MOVED_FROM) {
            return FileEventType::RENAMED_OLD;
        } else if (mask & IN_MOVED_TO) {
            return FileEventType::RENAMED_NEW;
        }
        return FileEventType::UNKNOWN;
    }
    
public:
    DirectoryWatcher(const std::string& path) 
        : watchPath(path), inotifyFd(-1), watchDescriptor(-1), running(false) {
        
        inotifyFd = inotify_init();
        if (inotifyFd == -1) {
            throw std::runtime_error("Failed to initialize inotify");
        }
        
        watchDescriptor = inotify_add_watch(
            inotifyFd,
            watchPath.c_str(),
            IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO
        );
        
        if (watchDescriptor == -1) {
            close(inotifyFd);
            throw std::runtime_error("Failed to add watch for: " + watchPath);
        }
        
        std::cout << "👁️  Watching directory: " << watchPath << std::endl;
    }
    
    ~DirectoryWatcher() {
        stop();
        if (watchDescriptor != -1) {
            inotify_rm_watch(inotifyFd, watchDescriptor);
        }
        if (inotifyFd != -1) {
            close(inotifyFd);
        }
    }
    
    void start() {
        running = true;
        
        char buffer[4096] __attribute__((aligned(__alignof__(struct inotify_event))));
        
        while (running) {
            struct pollfd pfd = { inotifyFd, POLLIN, 0 };
            int pollResult = poll(&pfd, 1, 1000);  // 1 second timeout
            
            if (pollResult == -1) {
                if (errno == EINTR) continue;
                std::cerr << "Poll error" << std::endl;
                break;
            }
            
            if (pollResult == 0) {
                continue;  // Timeout
            }
            
            ssize_t length = read(inotifyFd, buffer, sizeof(buffer));
            
            if (length == -1 && errno != EAGAIN) {
                std::cerr << "Read error" << std::endl;
                break;
            }
            
            if (length <= 0) {
                continue;
            }
            
            const struct inotify_event* event;
            
            for (char* ptr = buffer; ptr < buffer + length;
                 ptr += sizeof(struct inotify_event) + event->len) {
                
                event = (const struct inotify_event*)ptr;
                
                if (event->len == 0) {
                    continue;
                }
                
                std::string filename = event->name;
                FileEventType eventType = getEventType(event->mask);
                
                FileEvent fileEvent(eventType, filename);
                
                // Handle rename events
                if (eventType == FileEventType::RENAMED_OLD) {
                    renameMap[event->cookie] = filename;
                } else if (eventType == FileEventType::RENAMED_NEW) {
                    auto it = renameMap.find(event->cookie);
                    if (it != renameMap.end()) {
                        fileEvent.oldFilename = it->second;
                        renameMap.erase(it);
                    }
                }
                
                events.push_back(fileEvent);
                printEvent(fileEvent);
            }
        }
    }
    
    void stop() {
        running = false;
    }
    
    void printEvent(const FileEvent& event) {
        std::cout << "[" << event.getTimestamp() << "] "
                  << event.getEmoji() << " "
                  << std::setw(15) << std::left << event.getTypeString()
                  << " " << event.filename;
        
        if (!event.oldFilename.empty()) {
            std::cout << " (from: " << event.oldFilename << ")";
        }
        
        std::cout << std::endl;
    }
    
    const std::vector<FileEvent>& getEvents() const {
        return events;
    }
};

#endif

// ============================================
// EVENT STATISTICS
// ============================================

class EventStatistics {
private:
    const std::vector<FileEvent>& events;
    
public:
    EventStatistics(const std::vector<FileEvent>& evts) : events(evts) {}
    
    void print() const {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           EVENT STATISTICS                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        int created = 0, deleted = 0, modified = 0, renamed = 0;
        
        for (const auto& event : events) {
            switch (event.type) {
                case FileEventType::CREATED: created++; break;
                case FileEventType::DELETED: deleted++; break;
                case FileEventType::MODIFIED: modified++; break;
                case FileEventType::RENAMED_OLD:
                case FileEventType::RENAMED_NEW: renamed++; break;
                default: break;
            }
        }
        
        std::cout << "Total Events: " << events.size() << std::endl;
        std::cout << "  ➕ Created:  " << created << std::endl;
        std::cout << "  🗑️  Deleted:  " << deleted << std::endl;
        std::cout << "  ✏️  Modified: " << modified << std::endl;
        std::cout << "  📝 Renamed:  " << (renamed / 2) << std::endl;
        std::cout << std::endl;
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║        DIRECTORY WATCHER (FILE MONITOR)        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    std::string watchPath = ".";
    
    if (argc > 1) {
        watchPath = argv[1];
    }
    
    std::cout << "📂 Directory to watch: " << watchPath << std::endl;
    std::cout << "⏱️  Monitoring for file events..." << std::endl;
    std::cout << "💡 Create, delete, or modify files to see events" << std::endl;
    std::cout << "🛑 Press Ctrl+C to stop monitoring" << std::endl;
    std::cout << "\n" << std::string(60, '─') << std::endl;
    std::cout << "\n";
    
    try {
        DirectoryWatcher watcher(watchPath);
        
        // Start watching (this blocks)
        watcher.start();
        
        // Print statistics when done
        EventStatistics stats(watcher.getEvents());
        stats.print();
        
    } catch (const std::exception& e) {
        std::cerr << "❌ Error: " << e.what() << std::endl;
        return 1;
    }
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   MONITORING STOPPED                           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}