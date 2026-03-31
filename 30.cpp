// ============================================
// FILE READER WITH USER INPUT
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <sys/stat.h>

#ifdef _WIN32
    #include <windows.h>
#else
    #include <unistd.h>
#endif

// ============================================
// FILE UTILITIES
// ============================================

class FileUtilities {
public:
    // Check if file exists
    static bool fileExists(const std::string& filename) {
        struct stat buffer;
        return (stat(filename.c_str(), &buffer) == 0);
    }
    
    // Get file size
    static long getFileSize(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            return -1;
        }
        return file.tellg();
    }
    
    // Get file extension
    static std::string getFileExtension(const std::string& filename) {
        size_t pos = filename.find_last_of('.');
        if (pos != std::string::npos) {
            return filename.substr(pos + 1);
        }
        return "";
    }
    
    // Format file size
    static std::string formatFileSize(long bytes) {
        const char* units[] = {"B", "KB", "MB", "GB"};
        int unitIndex = 0;
        double size = bytes;
        
        while (size >= 1024.0 && unitIndex < 3) {
            size /= 1024.0;
            unitIndex++;
        }
        
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << size << " " << units[unitIndex];
        return oss.str();
    }
    
    // Check if file is binary
    static bool isBinaryFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            return false;
        }
        
        char buffer[512];
        file.read(buffer, sizeof(buffer));
        std::streamsize bytesRead = file.gcount();
        
        // Check for null bytes (common in binary files)
        for (std::streamsize i = 0; i < bytesRead; i++) {
            if (buffer[i] == '\0') {
                return true;
            }
        }
        
        return false;
    }
};

// ============================================
// FILE READER CLASS
// ============================================

class FileReader {
private:
    std::string filename;
    std::vector<std::string> lines;
    long fileSize;
    
    void printHeader() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    FILE CONTENTS                               ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    }
    
    void printFileInfo() {
        std::cout << "\n📄 File: " << filename << std::endl;
        std::cout << "📊 Size: " << FileUtilities::formatFileSize(fileSize) 
                  << " (" << fileSize << " bytes)" << std::endl;
        std::cout << "📝 Lines: " << lines.size() << std::endl;
        std::cout << "🏷️  Type: " << FileUtilities::getFileExtension(filename) << std::endl;
        std::cout << std::endl;
    }
    
public:
    FileReader(const std::string& fname) : filename(fname), fileSize(0) {}
    
    // Read entire file
    bool readFile() {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Error: Could not open file '" << filename << "'" << std::endl;
            return false;
        }
        
        fileSize = FileUtilities::getFileSize(filename);
        
        std::string line;
        while (std::getline(file, line)) {
            lines.push_back(line);
        }
        
        file.close();
        return true;
    }
    
    // Print entire file
    void printFile(bool showLineNumbers = true) {
        printHeader();
        printFileInfo();
        
        std::cout << std::string(70, '─') << std::endl;
        
        for (size_t i = 0; i < lines.size(); i++) {
            if (showLineNumbers) {
                std::cout << std::setw(4) << std::right << (i + 1) << " │ ";
            }
            std::cout << lines[i] << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "\n✅ End of file" << std::endl;
    }
    
    // Print file with pagination
    void printFilePaginated(int linesPerPage = 20) {
        printHeader();
        printFileInfo();
        
        size_t totalPages = (lines.size() + linesPerPage - 1) / linesPerPage;
        size_t currentPage = 0;
        
        while (currentPage < totalPages) {
            std::cout << "\n" << std::string(70, '─') << std::endl;
            std::cout << "Page " << (currentPage + 1) << " of " << totalPages << std::endl;
            std::cout << std::string(70, '─') << std::endl;
            
            size_t startLine = currentPage * linesPerPage;
            size_t endLine = std::min(startLine + linesPerPage, lines.size());
            
            for (size_t i = startLine; i < endLine; i++) {
                std::cout << std::setw(4) << std::right << (i + 1) << " │ ";
                std::cout << lines[i] << std::endl;
            }
            
            if (currentPage < totalPages - 1) {
                std::cout << "\nPress Enter for next page (or 'q' to quit): ";
                std::string input;
                std::getline(std::cin, input);
                
                if (input == "q" || input == "Q") {
                    break;
                }
            }
            
            currentPage++;
        }
        
        std::cout << "\n✅ End of file" << std::endl;
    }
    
    // Print specific line range
    void printRange(int startLine, int endLine) {
        if (startLine < 1 || endLine > (int)lines.size()) {
            std::cerr << "❌ Invalid line range" << std::endl;
            return;
        }
        
        std::cout << "\n📄 Lines " << startLine << " to " << endLine << ":" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (int i = startLine - 1; i < endLine; i++) {
            std::cout << std::setw(4) << std::right << (i + 1) << " │ ";
            std::cout << lines[i] << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
    }
    
    // Search for text in file
    void search(const std::string& searchText, bool caseSensitive = false) {
        std::cout << "\n🔍 Searching for: \"" << searchText << "\"" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        int matchCount = 0;
        
        for (size_t i = 0; i < lines.size(); i++) {
            std::string line = lines[i];
            std::string search = searchText;
            
            if (!caseSensitive) {
                std::transform(line.begin(), line.end(), line.begin(), ::tolower);
                std::transform(search.begin(), search.end(), search.begin(), ::tolower);
            }
            
            if (line.find(search) != std::string::npos) {
                std::cout << std::setw(4) << std::right << (i + 1) << " │ ";
                std::cout << lines[i] << std::endl;
                matchCount++;
            }
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "Found " << matchCount << " match(es)" << std::endl;
    }
    
    // Get statistics
    void printStatistics() {
        std::cout << "\n📊 File Statistics:" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        size_t totalChars = 0;
        size_t totalWords = 0;
        size_t emptyLines = 0;
        size_t longestLine = 0;
        
        for (const auto& line : lines) {
            totalChars += line.length();
            
            if (line.empty()) {
                emptyLines++;
            }
            
            if (line.length() > longestLine) {
                longestLine = line.length();
            }
            
            // Count words
            std::istringstream iss(line);
            std::string word;
            while (iss >> word) {
                totalWords++;
            }
        }
        
        std::cout << "  Total Lines: " << lines.size() << std::endl;
        std::cout << "  Empty Lines: " << emptyLines << std::endl;
        std::cout << "  Total Characters: " << totalChars << std::endl;
        std::cout << "  Total Words: " << totalWords << std::endl;
        std::cout << "  Longest Line: " << longestLine << " characters" << std::endl;
        std::cout << "  Average Line Length: " << std::fixed << std::setprecision(2)
                  << (lines.empty() ? 0.0 : (double)totalChars / lines.size()) 
                  << " characters" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
    }
    
    const std::vector<std::string>& getLines() const {
        return lines;
    }
};

// ============================================
// INTERACTIVE FILE READER
// ============================================

class InteractiveFileReader {
private:
    void clearScreen() {
#ifdef _WIN32
        system("cls");
#else
        system("clear");
#endif
    }
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║            FILE READER MENU                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. View entire file" << std::endl;
        std::cout << "  2. View file (paginated)" << std::endl;
        std::cout << "  3. View specific line range" << std::endl;
        std::cout << "  4. Search in file" << std::endl;
        std::cout << "  5. Show file statistics" << std::endl;
        std::cout << "  6. Read another file" << std::endl;
        std::cout << "  7. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║        INTERACTIVE FILE READER                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            std::cout << "\n📁 Enter filename (or 'quit' to exit): ";
            std::string filename;
            std::getline(std::cin, filename);
            
            if (filename == "quit" || filename == "exit") {
                std::cout << "\n👋 Goodbye!" << std::endl;
                break;
            }
            
            if (filename.empty()) {
                std::cout << "❌ Please enter a filename" << std::endl;
                continue;
            }
            
            // Check if file exists
            if (!FileUtilities::fileExists(filename)) {
                std::cout << "❌ File not found: " << filename << std::endl;
                continue;
            }
            
            // Check if binary file
            if (FileUtilities::isBinaryFile(filename)) {
                std::cout << "⚠️  Warning: This appears to be a binary file." << std::endl;
                std::cout << "Continue anyway? (y/n): ";
                std::string response;
                std::getline(std::cin, response);
                
                if (response != "y" && response != "Y") {
                    continue;
                }
            }
            
            FileReader reader(filename);
            
            if (!reader.readFile()) {
                continue;
            }
            
            // Interactive menu
            bool continueReading = true;
            
            while (continueReading) {
                printMenu();
                
                std::string choice;
                std::getline(std::cin, choice);
                
                if (choice == "1") {
                    reader.printFile();
                } else if (choice == "2") {
                    reader.printFilePaginated();
                } else if (choice == "3") {
                    std::cout << "Enter start line: ";
                    int start;
                    std::cin >> start;
                    
                    std::cout << "Enter end line: ";
                    int end;
                    std::cin >> end;
                    
                    std::cin.ignore();
                    reader.printRange(start, end);
                } else if (choice == "4") {
                    std::cout << "Enter search text: ";
                    std::string searchText;
                    std::getline(std::cin, searchText);
                    
                    reader.search(searchText);
                } else if (choice == "5") {
                    reader.printStatistics();
                } else if (choice == "6") {
                    continueReading = false;
                } else if (choice == "7") {
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                } else {
                    std::cout << "❌ Invalid choice" << std::endl;
                }
            }
        }
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_simpleFileRead() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Simple File Read                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    // Create a test file
    std::ofstream testFile("demo_file.txt");
    testFile << "Line 1: Hello, World!\n";
    testFile << "Line 2: This is a test file.\n";
    testFile << "Line 3: C++ File Reading Demo\n";
    testFile << "Line 4: End of file.\n";
    testFile.close();
    
    std::cout << "\n📝 Created demo file: demo_file.txt" << std::endl;
    
    FileReader reader("demo_file.txt");
    if (reader.readFile()) {
        reader.printFile();
    }
}

void demo2_fileStatistics() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: File Statistics                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    // Create a larger test file
    std::ofstream testFile("stats_demo.txt");
    testFile << "The quick brown fox jumps over the lazy dog.\n";
    testFile << "C++ is a powerful programming language.\n";
    testFile << "\n";  // Empty line
    testFile << "File reading and processing demonstration.\n";
    testFile << "This file contains multiple lines for testing.\n";
    testFile.close();
    
    FileReader reader("stats_demo.txt");
    if (reader.readFile()) {
        reader.printStatistics();
    }
}

void demo3_searchInFile() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Search in File                       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::ofstream testFile("search_demo.txt");
    testFile << "Apple is a fruit.\n";
    testFile << "Banana is yellow.\n";
    testFile << "Apple pie is delicious.\n";
    testFile << "Orange juice is refreshing.\n";
    testFile << "I like apples and oranges.\n";
    testFile.close();
    
    FileReader reader("search_demo.txt");
    if (reader.readFile()) {
        reader.search("apple", false);  // Case-insensitive
    }
}

// ============================================
// MAIN FUNCTION
// ============================================

int main(int argc, char* argv[]) {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           FILE READER PROGRAM                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    if (argc > 1) {
        // Command-line mode
        std::string filename = argv[1];
        
        if (!FileUtilities::fileExists(filename)) {
            std::cerr << "❌ File not found: " << filename << std::endl;
            return 1;
        }
        
        FileReader reader(filename);
        if (reader.readFile()) {
            reader.printFile();
        }
    } else {
        // Interactive mode or demos
        std::cout << "\nChoose mode:" << std::endl;
        std::cout << "  1. Interactive mode" << std::endl;
        std::cout << "  2. Run demos" << std::endl;
        std::cout << "\nEnter choice: ";
        
        std::string choice;
        std::getline(std::cin, choice);
        
        if (choice == "1") {
            InteractiveFileReader interactive;
            interactive.run();
        } else {
            demo1_simpleFileRead();
            demo2_fileStatistics();
            demo3_searchInFile();
            
            std::cout << "\n";
            std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
            std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
            std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        }
    }
    
    std::cout << "\n";
    return 0;
}