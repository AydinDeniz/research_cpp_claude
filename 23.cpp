// ============================================
// RECURSIVE DIRECTORY SCANNER
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <iomanip>
#include <cstring>
#include <sys/stat.h>

#ifdef _WIN32
    #include <windows.h>
    #include <direct.h>
    #define stat _stat
    #define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
    #define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#else
    #include <dirent.h>
    #include <unistd.h>
#endif

// ============================================
// FILE INFO STRUCTURE
// ============================================

struct FileInfo {
    std::string path;
    std::string name;
    unsigned long long size;
    time_t modifiedTime;
    bool isDirectory;
    
    FileInfo() : size(0), modifiedTime(0), isDirectory(false) {}
    
    std::string getSizeString() const {
        double s = size;
        const char* units[] = {"B", "KB", "MB", "GB", "TB"};
        int unitIndex = 0;
        
        while (s >= 1024.0 && unitIndex < 4) {
            s /= 1024.0;
            unitIndex++;
        }
        
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << s << " " << units[unitIndex];
        return oss.str();
    }
    
    std::string getModifiedTimeString() const {
        char buffer[80];
        struct tm* timeinfo = localtime(&modifiedTime);
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
        return std::string(buffer);
    }
};

// ============================================
// DIRECTORY SCANNER CLASS
// ============================================

class DirectoryScanner {
private:
    unsigned long long sizeThreshold;
    unsigned long long totalSize;
    int totalFiles;
    int totalDirectories;
    int filesAboveThreshold;
    
    bool getFileInfo(const std::string& path, FileInfo& info) {
        struct stat statbuf;
        
        if (stat(path.c_str(), &statbuf) != 0) {
            return false;
        }
        
        info.path = path;
        info.size = statbuf.st_size;
        info.modifiedTime = statbuf.st_mtime;
        info.isDirectory = S_ISDIR(statbuf.st_mode);
        
        // Extract filename from path
        size_t pos = path.find_last_of("/\\");
        if (pos != std::string::npos) {
            info.name = path.substr(pos + 1);
        } else {
            info.name = path;
        }
        
        return true;
    }
    
#ifdef _WIN32
    void scanDirectoryWindows(const std::string& path, std::vector<FileInfo>& results, 
                             bool recursive, int depth, int maxDepth) {
        if (maxDepth >= 0 && depth > maxDepth) return;
        
        WIN32_FIND_DATAA findData;
        std::string searchPath = path + "\\*";
        
        HANDLE hFind = FindFirstFileA(searchPath.c_str(), &findData);
        
        if (hFind == INVALID_HANDLE_VALUE) {
            return;
        }
        
        do {
            std::string fileName = findData.cFileName;
            
            if (fileName == "." || fileName == "..") {
                continue;
            }
            
            std::string fullPath = path + "\\" + fileName;
            FileInfo info;
            
            if (getFileInfo(fullPath, info)) {
                if (info.isDirectory) {
                    totalDirectories++;
                    
                    if (recursive) {
                        scanDirectoryWindows(fullPath, results, recursive, depth + 1, maxDepth);
                    }
                } else {
                    totalFiles++;
                    totalSize += info.size;
                    
                    if (info.size >= sizeThreshold) {
                        results.push_back(info);
                        filesAboveThreshold++;
                    }
                }
            }
        } while (FindNextFileA(hFind, &findData));
        
        FindClose(hFind);
    }
#else
    void scanDirectoryUnix(const std::string& path, std::vector<FileInfo>& results, 
                          bool recursive, int depth, int maxDepth) {
        if (maxDepth >= 0 && depth > maxDepth) return;
        
        DIR* dir = opendir(path.c_str());
        if (!dir) {
            return;
        }
        
        struct dirent* entry;
        while ((entry = readdir(dir)) != nullptr) {
            std::string fileName = entry->d_name;
            
            if (fileName == "." || fileName == "..") {
                continue;
            }
            
            std::string fullPath = path + "/" + fileName;
            FileInfo info;
            
            if (getFileInfo(fullPath, info)) {
                if (info.isDirectory) {
                    totalDirectories++;
                    
                    if (recursive) {
                        scanDirectoryUnix(fullPath, results, recursive, depth + 1, maxDepth);
                    }
                } else {
                    totalFiles++;
                    totalSize += info.size;
                    
                    if (info.size >= sizeThreshold) {
                        results.push_back(info);
                        filesAboveThreshold++;
                    }
                }
            }
        }
        
        closedir(dir);
    }
#endif
    
public:
    DirectoryScanner(unsigned long long threshold = 0) 
        : sizeThreshold(threshold), totalSize(0), totalFiles(0), 
          totalDirectories(0), filesAboveThreshold(0) {}
    
    std::vector<FileInfo> scan(const std::string& path, bool recursive = true, 
                              int maxDepth = -1) {
        std::vector<FileInfo> results;
        
        totalSize = 0;
        totalFiles = 0;
        totalDirectories = 0;
        filesAboveThreshold = 0;
        
#ifdef _WIN32
        scanDirectoryWindows(path, results, recursive, 0, maxDepth);
#else
        scanDirectoryUnix(path, results, recursive, 0, maxDepth);
#endif
        
        return results;
    }
    
    void setSizeThreshold(unsigned long long threshold) {
        sizeThreshold = threshold;
    }
    
    unsigned long long getTotalSize() const { return totalSize; }
    int getTotalFiles() const { return totalFiles; }
    int getTotalDirectories() const { return totalDirectories; }
    int getFilesAboveThreshold() const { return filesAboveThreshold; }
    
    void printResults(const std::vector<FileInfo>& files, const std::string& sortBy = "size") {
        if (files.empty()) {
            std::cout << "\nNo files found above the size threshold." << std::endl;
            return;
        }
        
        // Sort files
        std::vector<FileInfo> sorted = files;
        
        if (sortBy == "size") {
            std::sort(sorted.begin(), sorted.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         return a.size > b.size;
                     });
        } else if (sortBy == "name") {
            std::sort(sorted.begin(), sorted.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         return a.name < b.name;
                     });
        } else if (sortBy == "date") {
            std::sort(sorted.begin(), sorted.end(),
                     [](const FileInfo& a, const FileInfo& b) {
                         return a.modifiedTime > b.modifiedTime;
                     });
        }
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              FILES ABOVE SIZE THRESHOLD                        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << std::left << std::setw(50) << "File Path"
                  << std::right << std::setw(15) << "Size"
                  << std::setw(20) << "Modified" << std::endl;
        std::cout << std::string(85, '-') << std::endl;
        
        for (const auto& file : sorted) {
            std::string displayPath = file.path;
            if (displayPath.length() > 48) {
                displayPath = "..." + displayPath.substr(displayPath.length() - 45);
            }
            
            std::cout << std::left << std::setw(50) << displayPath
                      << std::right << std::setw(15) << file.getSizeString()
                      << std::setw(20) << file.getModifiedTimeString() << std::endl;
        }
        
        std::cout << std::string(85, '-') << std::endl;
        std::cout << "Total files listed: " << sorted.size() << std::endl;
    }
    
    void printStatistics() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           SCAN STATISTICS                      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << "📁 Total Directories: " << totalDirectories << std::endl;
        std::cout << "📄 Total Files: " << totalFiles << std::endl;
        std::cout << "💾 Total Size: " << FileInfo().getSizeString() << std::endl;
        std::cout << "🔍 Files Above Threshold: " << filesAboveThreshold << std::endl;
        
        if (totalFiles > 0) {
            double avgSize = (double)totalSize / totalFiles;
            std::cout << "📊 Average File Size: " << std::fixed << std::setprecision(2) 
                      << (avgSize / 1024.0) << " KB" << std::endl;
        }
        
        std::cout << std::endl;
    }
};

// ============================================
// UTILITY FUNCTIONS
// ============================================

unsigned long long parseSize(const std::string& sizeStr) {
    std::string str = sizeStr;
    std::transform(str.begin(), str.end(), str.begin(), ::toupper);
    
    double value = 0.0;
    std::string unit;
    
    std::istringstream iss(str);
    iss >> value;
    iss >> unit;
    
    if (unit.empty() || unit == "B") {
        return static_cast<unsigned long long>(value);
    } else if (unit == "KB" || unit == "K") {
        return static_cast<unsigned long long>(value * 1024);
    } else if (unit == "MB" || unit == "M") {
        return static_cast<unsigned long long>(value * 1024 * 1024);
    } else if (unit == "GB" || unit == "G") {
        return static_cast<unsigned long long>(value * 1024 * 1024 * 1024);
    }
    
    return static_cast<unsigned long long>(value);
}

void printUsage(const char* programName) {
    std::cout << "\nUsage: " << programName << " [OPTIONS] <directory>\n" << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  -s, --size <SIZE>     Size threshold (e.g., 1MB, 500KB, 1GB)" << std::endl;
    std::cout << "  -r, --recursive       Scan recursively (default: true)" << std::endl;
    std::cout << "  -d, --depth <N>       Maximum recursion depth (-1 for unlimited)" << std::endl;
    std::cout << "  --sort <TYPE>         Sort by: size, name, date (default: size)" << std::endl;
    std::cout << "  -h, --help            Show this help message" << std::endl;
    std::cout << "\nExamples:" << std::endl;
    std::cout << "  " << programName << " -s 10MB /home/user/documents" << std::endl;
    std::cout << "  " << programName << " --size 500KB --depth 2 ." << std::endl;
    std::cout << "  " << programName << " -s 1GB --sort name /var/log" << std::endl;
    std::cout << std::endl;
}

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_currentDirectory() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Scan Current Directory (>100KB)      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DirectoryScanner scanner(100 * 1024);  // 100 KB
    auto files = scanner.scan(".", true, 2);  // Max depth 2
    
    scanner.printResults(files, "size");
    scanner.printStatistics();
}

void demo2_largeFiles() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Find Large Files (>1MB)              ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DirectoryScanner scanner(1024 * 1024);  // 1 MB
    auto files = scanner.scan(".", true);
    
    scanner.printResults(files, "size");
    scanner.printStatistics();
}

void demo3_sortedByName() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Files Sorted by Name (>50KB)         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DirectoryScanner scanner(50 * 1024);  // 50 KB
    auto files = scanner.scan(".", true, 1);
    
    scanner.printResults(files, "name");
    scanner.printStatistics();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      RECURSIVE DIRECTORY SCANNER TOOL          ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc == 1) {
        // Run demos
        demo1_currentDirectory();
        demo2_largeFiles();
        demo3_sortedByName();
        
        std::cout << "\n💡 Tip: Run with --help to see command-line options" << std::endl;
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        return 0;
    }
    
    // Parse command-line arguments
    std::string directory = ".";
    unsigned long long sizeThreshold = 0;
    bool recursive = true;
    int maxDepth = -1;
    std::string sortBy = "size";
    
    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        
        if (arg == "-h" || arg == "--help") {
            printUsage(argv[0]);
            return 0;
        } else if (arg == "-s" || arg == "--size") {
            if (i + 1 < argc) {
                sizeThreshold = parseSize(argv[++i]);
            }
        } else if (arg == "-r" || arg == "--recursive") {
            recursive = true;
        } else if (arg == "-d" || arg == "--depth") {
            if (i + 1 < argc) {
                maxDepth = std::atoi(argv[++i]);
            }
        } else if (arg == "--sort") {
            if (i + 1 < argc) {
                sortBy = argv[++i];
            }
        } else if (arg[0] != '-') {
            directory = arg;
        }
    }
    
    // Perform scan
    std::cout << "\n🔍 Scanning directory: " << directory << std::endl;
    std::cout << "📏 Size threshold: " << (sizeThreshold / 1024.0) << " KB" << std::endl;
    std::cout << "🔄 Recursive: " << (recursive ? "Yes" : "No") << std::endl;
    if (maxDepth >= 0) {
        std::cout << "📊 Max depth: " << maxDepth << std::endl;
    }
    std::cout << std::endl;
    
    DirectoryScanner scanner(sizeThreshold);
    auto files = scanner.scan(directory, recursive, maxDepth);
    
    scanner.printResults(files, sortBy);
    scanner.printStatistics();
    
    return 0;
}