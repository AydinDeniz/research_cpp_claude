// ============================================
// ENHANCED FILE READER WITH FEATURES
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <iomanip>

class FileReader {
private:
    std::string filename;
    int totalLines;
    int totalCharacters;
    int totalWords;
    
    void displayWithLineNumbers(std::ifstream& file) {
        std::string line;
        int lineNumber = 1;
        
        while (std::getline(file, line)) {
            std::cout << std::setw(4) << lineNumber << " | " << line << std::endl;
            lineNumber++;
            totalLines++;
            totalCharacters += line.length();
            
            // Count words
            bool inWord = false;
            for (char c : line) {
                if (std::isspace(c)) {
                    inWord = false;
                } else if (!inWord) {
                    totalWords++;
                    inWord = true;
                }
            }
        }
    }
    
    void displayPlain(std::ifstream& file) {
        std::string line;
        
        while (std::getline(file, line)) {
            std::cout << line << std::endl;
            totalLines++;
            totalCharacters += line.length();
            
            // Count words
            bool inWord = false;
            for (char c : line) {
                if (std::isspace(c)) {
                    inWord = false;
                } else if (!inWord) {
                    totalWords++;
                    inWord = true;
                }
            }
        }
    }
    
    void displayStatistics() {
        std::cout << "\n" << std::string(60, '─') << std::endl;
        std::cout << "📊 FILE STATISTICS:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  📄 Filename: " << filename << std::endl;
        std::cout << "  📏 Total lines: " << totalLines << std::endl;
        std::cout << "  🔤 Total characters: " << totalCharacters << std::endl;
        std::cout << "  📝 Total words: " << totalWords << std::endl;
        
        if (totalLines > 0) {
            std::cout << "  📊 Average characters per line: " 
                      << (totalCharacters / totalLines) << std::endl;
        }
        
        std::cout << std::string(60, '─') << std::endl;
    }
    
public:
    FileReader() : totalLines(0), totalCharacters(0), totalWords(0) {}
    
    bool readFile(const std::string& fname, bool showLineNumbers = false) {
        filename = fname;
        totalLines = 0;
        totalCharacters = 0;
        totalWords = 0;
        
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "\n❌ Error: Could not open file '" << filename << "'" << std::endl;
            std::cerr << "   Possible reasons:" << std::endl;
            std::cerr << "   • File does not exist" << std::endl;
            std::cerr << "   • Incorrect file path" << std::endl;
            std::cerr << "   • No read permissions" << std::endl;
            return false;
        }
        
        std::cout << "\n✅ File opened successfully!" << std::endl;
        std::cout << "\n" << std::string(60, '─') << std::endl;
        std::cout << "FILE CONTENTS:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        if (showLineNumbers) {
            displayWithLineNumbers(file);
        } else {
            displayPlain(file);
        }
        
        file.close();
        
        displayStatistics();
        
        return true;
    }
};

void printMenu() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          FILE READER PROGRAM                   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
}

int main() {
    printMenu();
    
    FileReader reader;
    
    while (true) {
        std::string filename;
        std::cout << "\n📁 Enter filename (or 'quit' to exit): ";
        std::getline(std::cin, filename);
        
        if (filename == "quit" || filename == "exit") {
            std::cout << "\n👋 Goodbye!" << std::endl;
            break;
        }
        
        if (filename.empty()) {
            std::cout << "⚠️  Please enter a valid filename." << std::endl;
            continue;
        }
        
        std::cout << "\n🔢 Show line numbers? (y/n): ";
        char choice;
        std::cin >> choice;
        std::cin.ignore(); // Clear newline from buffer
        
        bool showLineNumbers = (choice == 'y' || choice == 'Y');
        
        reader.readFile(filename, showLineNumbers);
        
        std::cout << "\n" << std::string(60, '═') << std::endl;
    }
    
    return 0;
}