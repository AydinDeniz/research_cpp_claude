// ============================================
// FILE INTEGRITY CHECKER WITH SHA-512
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cstring>

#ifdef USE_OPENSSL
#include <openssl/sha.h>
#else
// Simple SHA-512 implementation for demo
#include <cstdint>
#endif

// ============================================
// SHA-512 HASH CLASS
// ============================================

class SHA512Hash {
public:
#ifdef USE_OPENSSL
    static std::string hashFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filename);
        }
        
        SHA512_CTX ctx;
        SHA512_Init(&ctx);
        
        char buffer[8192];
        while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
            SHA512_Update(&ctx, buffer, file.gcount());
        }
        
        file.close();
        
        unsigned char hash[SHA512_DIGEST_LENGTH];
        SHA512_Final(hash, &ctx);
        
        return bytesToHex(hash, SHA512_DIGEST_LENGTH);
    }
    
    static std::string hashString(const std::string& data) {
        unsigned char hash[SHA512_DIGEST_LENGTH];
        SHA512((unsigned char*)data.c_str(), data.length(), hash);
        return bytesToHex(hash, SHA512_DIGEST_LENGTH);
    }
#else
    // Simple hash for demo (NOT cryptographically secure)
    static std::string hashFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filename);
        }
        
        uint64_t hash1 = 0xcbf29ce484222325ULL;
        uint64_t hash2 = 0x9e3779b97f4a7c15ULL;
        
        char buffer[8192];
        while (file.read(buffer, sizeof(buffer)) || file.gcount() > 0) {
            for (std::streamsize i = 0; i < file.gcount(); i++) {
                hash1 = (hash1 ^ buffer[i]) * 0x100000001b3ULL;
                hash2 = (hash2 + buffer[i]) * 0x9e3779b97f4a7c15ULL;
            }
        }
        
        file.close();
        
        std::ostringstream oss;
        oss << std::hex << std::setfill('0') 
            << std::setw(16) << hash1 
            << std::setw(16) << hash2;
        
        return oss.str();
    }
    
    static std::string hashString(const std::string& data) {
        uint64_t hash1 = 0xcbf29ce484222325ULL;
        uint64_t hash2 = 0x9e3779b97f4a7c15ULL;
        
        for (char c : data) {
            hash1 = (hash1 ^ c) * 0x100000001b3ULL;
            hash2 = (hash2 + c) * 0x9e3779b97f4a7c15ULL;
        }
        
        std::ostringstream oss;
        oss << std::hex << std::setfill('0') 
            << std::setw(16) << hash1 
            << std::setw(16) << hash2;
        
        return oss.str();
    }
#endif
    
private:
    static std::string bytesToHex(const unsigned char* bytes, size_t length) {
        std::ostringstream oss;
        oss << std::hex << std::setfill('0');
        
        for (size_t i = 0; i < length; i++) {
            oss << std::setw(2) << (int)bytes[i];
        }
        
        return oss.str();
    }
};

// ============================================
// FILE RECORD
// ============================================

struct FileRecord {
    std::string filename;
    std::string hash;
    size_t fileSize;
    std::string timestamp;
    
    FileRecord() : fileSize(0) {}
    
    void print() const {
        std::cout << "\n📄 File: " << filename << std::endl;
        std::cout << "   Hash: " << hash << std::endl;
        std::cout << "   Size: " << fileSize << " bytes" << std::endl;
        std::cout << "   Timestamp: " << timestamp << std::endl;
    }
    
    std::string serialize() const {
        std::ostringstream oss;
        oss << filename << "|" << hash << "|" << fileSize << "|" << timestamp;
        return oss.str();
    }
    
    static FileRecord deserialize(const std::string& data) {
        FileRecord record;
        std::istringstream iss(data);
        
        std::getline(iss, record.filename, '|');
        std::getline(iss, record.hash, '|');
        
        std::string sizeStr;
        std::getline(iss, sizeStr, '|');
        record.fileSize = std::stoull(sizeStr);
        
        std::getline(iss, record.timestamp, '|');
        
        return record;
    }
};

// ============================================
// FILE INTEGRITY CHECKER CLASS
// ============================================

class FileIntegrityChecker {
private:
    std::map<std::string, FileRecord> baseline;
    std::string baselineFile;
    
    std::string getCurrentTimestamp() {
        time_t now = time(nullptr);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        return std::string(buffer);
    }
    
    size_t getFileSize(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            return 0;
        }
        
        size_t size = file.tellg();
        file.close();
        
        return size;
    }
    
public:
    FileIntegrityChecker(const std::string& baselineFilename = "integrity_baseline.dat")
        : baselineFile(baselineFilename) {
        loadBaseline();
    }
    
    ~FileIntegrityChecker() {
        saveBaseline();
    }
    
    FileRecord computeHash(const std::string& filename) {
        std::cout << "🔍 Computing hash for: " << filename << std::endl;
        
        FileRecord record;
        record.filename = filename;
        
        try {
            record.hash = SHA512Hash::hashFile(filename);
            record.fileSize = getFileSize(filename);
            record.timestamp = getCurrentTimestamp();
            
            std::cout << "✅ Hash computed: " << record.hash.substr(0, 16) << "..." << std::endl;
        } catch (const std::exception& e) {
            std::cerr << "❌ Error: " << e.what() << std::endl;
        }
        
        return record;
    }
    
    void addToBaseline(const std::string& filename) {
        FileRecord record = computeHash(filename);
        
        if (!record.hash.empty()) {
            baseline[filename] = record;
            std::cout << "✅ Added to baseline: " << filename << std::endl;
        }
    }
    
    void addDirectoryToBaseline(const std::string& directory) {
        std::cout << "📁 Scanning directory: " << directory << std::endl;
        
#ifdef _WIN32
        std::string command = "dir /b /a-d \"" + directory + "\\*.*\"";
#else
        std::string command = "ls -1 \"" + directory + "\"";
#endif
        
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) {
            std::cerr << "❌ Failed to scan directory" << std::endl;
            return;
        }
        
        char buffer[256];
        int count = 0;
        
        while (fgets(buffer, sizeof(buffer), pipe)) {
            std::string filename = buffer;
            
            // Remove newline
            if (!filename.empty() && filename[filename.length() - 1] == '\n') {
                filename = filename.substr(0, filename.length() - 1);
            }
            
            if (!filename.empty()) {
                std::string fullPath = directory + "/" + filename;
                addToBaseline(fullPath);
                count++;
            }
        }
        
        pclose(pipe);
        
        std::cout << "✅ Added " << count << " file(s) to baseline" << std::endl;
    }
    
    bool verifyFile(const std::string& filename) {
        auto it = baseline.find(filename);
        
        if (it == baseline.end()) {
            std::cout << "⚠️  File not in baseline: " << filename << std::endl;
            return false;
        }
        
        std::cout << "🔍 Verifying: " << filename << std::endl;
        
        FileRecord current = computeHash(filename);
        const FileRecord& stored = it->second;
        
        if (current.hash == stored.hash) {
            std::cout << "✅ VERIFIED - File integrity intact" << std::endl;
            return true;
        } else {
            std::cout << "❌ MODIFIED - File has been changed!" << std::endl;
            std::cout << "   Original hash: " << stored.hash.substr(0, 32) << "..." << std::endl;
            std::cout << "   Current hash:  " << current.hash.substr(0, 32) << "..." << std::endl;
            std::cout << "   Original size: " << stored.fileSize << " bytes" << std::endl;
            std::cout << "   Current size:  " << current.fileSize << " bytes" << std::endl;
            return false;
        }
    }
    
    void verifyAll() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              VERIFYING ALL FILES                               ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        int verified = 0;
        int modified = 0;
        int missing = 0;
        
        for (const auto& pair : baseline) {
            const std::string& filename = pair.first;
            
            std::ifstream test(filename);
            if (!test.is_open()) {
                std::cout << "❌ MISSING: " << filename << std::endl;
                missing++;
                continue;
            }
            test.close();
            
            if (verifyFile(filename)) {
                verified++;
            } else {
                modified++;
            }
            
            std::cout << std::endl;
        }
        
        std::cout << "\n📊 Summary:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  ✅ Verified: " << verified << std::endl;
        std::cout << "  ❌ Modified: " << modified << std::endl;
        std::cout << "  🗑️  Missing: " << missing << std::endl;
        std::cout << "  📁 Total: " << baseline.size() << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
    
    void listBaseline() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    BASELINE FILES                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (baseline.empty()) {
            std::cout << "No files in baseline." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(40) << "Filename"
                  << std::setw(15) << "Size"
                  << std::setw(20) << "Timestamp" << std::endl;
        std::cout << std::string(75, '─') << std::endl;
        
        for (const auto& pair : baseline) {
            const FileRecord& record = pair.second;
            std::cout << std::left << std::setw(40) << record.filename
                      << std::setw(15) << (std::to_string(record.fileSize) + " B")
                      << std::setw(20) << record.timestamp << std::endl;
        }
        
        std::cout << std::string(75, '─') << std::endl;
        std::cout << "Total files: " << baseline.size() << std::endl;
    }
    
    void removeFromBaseline(const std::string& filename) {
        if (baseline.erase(filename) > 0) {
            std::cout << "🗑️  Removed from baseline: " << filename << std::endl;
        } else {
            std::cout << "❌ File not in baseline: " << filename << std::endl;
        }
    }
    
    void saveBaseline() {
        std::ofstream file(baselineFile);
        if (!file.is_open()) {
            std::cerr << "❌ Failed to save baseline" << std::endl;
            return;
        }
        
        file << "# File Integrity Baseline" << std::endl;
        file << "# Format: filename|hash|size|timestamp" << std::endl;
        
        for (const auto& pair : baseline) {
            file << pair.second.serialize() << std::endl;
        }
        
        file.close();
    }
    
    void loadBaseline() {
        std::ifstream file(baselineFile);
        if (!file.is_open()) {
            std::cout << "📝 No existing baseline found" << std::endl;
            return;
        }
        
        std::string line;
        
        // Skip header
        std::getline(file, line);
        std::getline(file, line);
        
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            FileRecord record = FileRecord::deserialize(line);
            baseline[record.filename] = record;
        }
        
        file.close();
        
        std::cout << "✅ Loaded " << baseline.size() << " file(s) from baseline" << std::endl;
    }
    
    void exportReport(const std::string& reportFile) {
        std::ofstream file(reportFile);
        if (!file.is_open()) {
            std::cerr << "❌ Failed to create report" << std::endl;
            return;
        }
        
        file << "FILE INTEGRITY REPORT" << std::endl;
        file << "Generated: " << getCurrentTimestamp() << std::endl;
        file << std::string(80, '=') << std::endl;
        file << std::endl;
        
        for (const auto& pair : baseline) {
            const FileRecord& record = pair.second;
            
            file << "File: " << record.filename << std::endl;
            file << "Hash: " << record.hash << std::endl;
            file << "Size: " << record.fileSize << " bytes" << std::endl;
            file << "Timestamp: " << record.timestamp << std::endl;
            file << std::string(80, '-') << std::endl;
        }
        
        file.close();
        
        std::cout << "✅ Report exported to: " << reportFile << std::endl;
    }
};

// ============================================
// INTERACTIVE CHECKER
// ============================================

class InteractiveIntegrityChecker {
private:
    FileIntegrityChecker checker;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      FILE INTEGRITY CHECKER                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Add file to baseline" << std::endl;
        std::cout << "  2. Add directory to baseline" << std::endl;
        std::cout << "  3. Verify single file" << std::endl;
        std::cout << "  4. Verify all files" << std::endl;
        std::cout << "  5. List baseline" << std::endl;
        std::cout << "  6. Remove from baseline" << std::endl;
        std::cout << "  7. Export report" << std::endl;
        std::cout << "  8. Compute hash only" << std::endl;
        std::cout << "  9. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      FILE INTEGRITY CHECKER                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
#ifdef USE_OPENSSL
        std::cout << "\n✅ Using OpenSSL SHA-512" << std::endl;
#else
        std::cout << "\n⚠️  Using demo hash (compile with -DUSE_OPENSSL for real SHA-512)" << std::endl;
#endif
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📁 Enter file path: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    checker.addToBaseline(filename);
                    break;
                }
                
                case 2: {
                    std::cout << "\n📁 Enter directory path: ";
                    std::string directory;
                    std::getline(std::cin, directory);
                    
                    checker.addDirectoryToBaseline(directory);
                    break;
                }
                
                case 3: {
                    std::cout << "\n📁 Enter file path: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    checker.verifyFile(filename);
                    break;
                }
                
                case 4:
                    checker.verifyAll();
                    break;
                
                case 5:
                    checker.listBaseline();
                    break;
                
                case 6: {
                    std::cout << "\n📁 Enter file path: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    checker.removeFromBaseline(filename);
                    break;
                }
                
                case 7: {
                    std::cout << "\n📁 Enter report filename: ";
                    std::string reportFile;
                    std::getline(std::cin, reportFile);
                    
                    checker.exportReport(reportFile);
                    break;
                }
                
                case 8: {
                    std::cout << "\n📁 Enter file path: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    FileRecord record = checker.computeHash(filename);
                    record.print();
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
    InteractiveIntegrityChecker checker;
    checker.run();
    
    return 0;
}