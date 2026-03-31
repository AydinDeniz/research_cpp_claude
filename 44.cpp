// ============================================
// INPUT SANITIZER AND FILE SAVER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <algorithm>
#include <cctype>
#include <vector>
#include <sstream>

// ============================================
// INPUT SANITIZER CLASS
// ============================================

class InputSanitizer {
public:
    // Trim whitespace from both ends
    static std::string trim(const std::string& str) {
        size_t start = str.find_first_not_of(" \t\n\r\f\v");
        if (start == std::string::npos) {
            return "";
        }
        
        size_t end = str.find_last_not_of(" \t\n\r\f\v");
        return str.substr(start, end - start + 1);
    }
    
    // Remove all whitespace
    static std::string removeAllWhitespace(const std::string& str) {
        std::string result;
        for (char c : str) {
            if (!isspace(c)) {
                result += c;
            }
        }
        return result;
    }
    
    // Keep only alphanumeric characters
    static std::string keepAlphanumeric(const std::string& str) {
        std::string result;
        for (char c : str) {
            if (isalnum(c)) {
                result += c;
            }
        }
        return result;
    }
    
    // Keep alphanumeric and specified special characters
    static std::string keepAlphanumericAndSpecial(const std::string& str, 
                                                  const std::string& allowedChars = " .-_") {
        std::string result;
        for (char c : str) {
            if (isalnum(c) || allowedChars.find(c) != std::string::npos) {
                result += c;
            }
        }
        return result;
    }
    
    // Remove HTML tags
    static std::string removeHTMLTags(const std::string& str) {
        std::string result;
        bool inTag = false;
        
        for (char c : str) {
            if (c == '<') {
                inTag = true;
            } else if (c == '>') {
                inTag = false;
            } else if (!inTag) {
                result += c;
            }
        }
        
        return result;
    }
    
    // Escape special characters for SQL
    static std::string escapeSQLString(const std::string& str) {
        std::string result;
        for (char c : str) {
            if (c == '\'') {
                result += "''";
            } else if (c == '\\') {
                result += "\\\\";
            } else {
                result += c;
            }
        }
        return result;
    }
    
    // Convert to lowercase
    static std::string toLowerCase(const std::string& str) {
        std::string result = str;
        std::transform(result.begin(), result.end(), result.begin(), ::tolower);
        return result;
    }
    
    // Convert to uppercase
    static std::string toUpperCase(const std::string& str) {
        std::string result = str;
        std::transform(result.begin(), result.end(), result.begin(), ::toupper);
        return result;
    }
    
    // Capitalize first letter of each word
    static std::string toTitleCase(const std::string& str) {
        std::string result = str;
        bool newWord = true;
        
        for (char& c : result) {
            if (isspace(c)) {
                newWord = true;
            } else if (newWord) {
                c = toupper(c);
                newWord = false;
            } else {
                c = tolower(c);
            }
        }
        
        return result;
    }
    
    // Remove duplicate spaces
    static std::string removeDuplicateSpaces(const std::string& str) {
        std::string result;
        bool lastWasSpace = false;
        
        for (char c : str) {
            if (isspace(c)) {
                if (!lastWasSpace) {
                    result += ' ';
                    lastWasSpace = true;
                }
            } else {
                result += c;
                lastWasSpace = false;
            }
        }
        
        return result;
    }
    
    // Validate email format
    static bool isValidEmail(const std::string& email) {
        size_t atPos = email.find('@');
        if (atPos == std::string::npos || atPos == 0 || atPos == email.length() - 1) {
            return false;
        }
        
        size_t dotPos = email.find('.', atPos);
        if (dotPos == std::string::npos || dotPos == email.length() - 1) {
            return false;
        }
        
        return true;
    }
    
    // Validate phone number (simple check)
    static bool isValidPhone(const std::string& phone) {
        int digitCount = 0;
        for (char c : phone) {
            if (isdigit(c)) {
                digitCount++;
            } else if (c != ' ' && c != '-' && c != '(' && c != ')' && c != '+') {
                return false;
            }
        }
        return digitCount >= 10;
    }
    
    // Get sanitization statistics
    static void printStatistics(const std::string& original, const std::string& sanitized) {
        std::cout << "\n📊 Sanitization Statistics:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Original length: " << original.length() << " characters" << std::endl;
        std::cout << "  Sanitized length: " << sanitized.length() << " characters" << std::endl;
        std::cout << "  Characters removed: " << (original.length() - sanitized.length()) << std::endl;
        
        int alphaCount = 0, digitCount = 0, spaceCount = 0, specialCount = 0;
        for (char c : sanitized) {
            if (isalpha(c)) alphaCount++;
            else if (isdigit(c)) digitCount++;
            else if (isspace(c)) spaceCount++;
            else specialCount++;
        }
        
        std::cout << "  Letters: " << alphaCount << std::endl;
        std::cout << "  Digits: " << digitCount << std::endl;
        std::cout << "  Spaces: " << spaceCount << std::endl;
        std::cout << "  Special chars: " << specialCount << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// FILE MANAGER CLASS
// ============================================

class FileManager {
public:
    static bool saveToFile(const std::string& filename, const std::string& content) {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        file << content;
        file.close();
        
        std::cout << "✅ Saved to file: " << filename << std::endl;
        std::cout << "📊 File size: " << content.length() << " bytes" << std::endl;
        
        return true;
    }
    
    static bool appendToFile(const std::string& filename, const std::string& content) {
        std::ofstream file(filename, std::ios::app);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        file << content << std::endl;
        file.close();
        
        std::cout << "✅ Appended to file: " << filename << std::endl;
        
        return true;
    }
    
    static std::string readFromFile(const std::string& filename) {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return "";
        }
        
        std::ostringstream content;
        content << file.rdbuf();
        file.close();
        
        return content.str();
    }
};

// ============================================
// INTERACTIVE SANITIZER
// ============================================

class InteractiveSanitizer {
private:
    std::vector<std::pair<std::string, std::string>> history;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║       INPUT SANITIZER & FILE SAVER             ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Sanitize input (remove non-alphanumeric)" << std::endl;
        std::cout << "  2. Sanitize with allowed special chars" << std::endl;
        std::cout << "  3. Remove HTML tags" << std::endl;
        std::cout << "  4. Trim whitespace only" << std::endl;
        std::cout << "  5. Full sanitization (trim + alphanumeric)" << std::endl;
        std::cout << "  6. Custom sanitization" << std::endl;
        std::cout << "  7. View history" << std::endl;
        std::cout << "  8. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void handleBasicSanitization() {
        std::cout << "\n📝 Enter text to sanitize:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = InputSanitizer::trim(input);
        sanitized = InputSanitizer::keepAlphanumeric(sanitized);
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void handleSanitizationWithSpecialChars() {
        std::cout << "\n📝 Enter text to sanitize:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Enter allowed special characters (e.g., .-_ ): ";
        std::string allowedChars;
        std::getline(std::cin, allowedChars);
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = InputSanitizer::trim(input);
        sanitized = InputSanitizer::keepAlphanumericAndSpecial(sanitized, allowedChars);
        sanitized = InputSanitizer::removeDuplicateSpaces(sanitized);
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void handleHTMLRemoval() {
        std::cout << "\n📝 Enter HTML text:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = InputSanitizer::removeHTMLTags(input);
        sanitized = InputSanitizer::trim(sanitized);
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void handleTrimOnly() {
        std::cout << "\n📝 Enter text to trim:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = InputSanitizer::trim(input);
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void handleFullSanitization() {
        std::cout << "\n📝 Enter text to sanitize:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = InputSanitizer::trim(input);
        sanitized = InputSanitizer::removeDuplicateSpaces(sanitized);
        sanitized = InputSanitizer::keepAlphanumeric(sanitized);
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void handleCustomSanitization() {
        std::cout << "\n📝 Enter text to sanitize:" << std::endl;
        std::cout << ">> ";
        
        std::string input;
        std::getline(std::cin, input);
        
        std::cout << "\n🔧 Select operations:" << std::endl;
        std::cout << "  1. Trim whitespace? (y/n): ";
        char trimChoice;
        std::cin >> trimChoice;
        
        std::cout << "  2. Remove duplicate spaces? (y/n): ";
        char dupChoice;
        std::cin >> dupChoice;
        
        std::cout << "  3. Convert case? (l=lower, u=upper, t=title, n=none): ";
        char caseChoice;
        std::cin >> caseChoice;
        
        std::cout << "  4. Keep only alphanumeric? (y/n): ";
        char alphaChoice;
        std::cin >> alphaChoice;
        
        std::cin.ignore();
        
        std::cout << "\n🔧 Processing..." << std::endl;
        
        std::string sanitized = input;
        
        if (trimChoice == 'y' || trimChoice == 'Y') {
            sanitized = InputSanitizer::trim(sanitized);
        }
        
        if (dupChoice == 'y' || dupChoice == 'Y') {
            sanitized = InputSanitizer::removeDuplicateSpaces(sanitized);
        }
        
        if (caseChoice == 'l' || caseChoice == 'L') {
            sanitized = InputSanitizer::toLowerCase(sanitized);
        } else if (caseChoice == 'u' || caseChoice == 'U') {
            sanitized = InputSanitizer::toUpperCase(sanitized);
        } else if (caseChoice == 't' || caseChoice == 'T') {
            sanitized = InputSanitizer::toTitleCase(sanitized);
        }
        
        if (alphaChoice == 'y' || alphaChoice == 'Y') {
            sanitized = InputSanitizer::keepAlphanumeric(sanitized);
        }
        
        displayResults(input, sanitized);
        
        if (promptSave()) {
            saveResult(sanitized);
        }
        
        history.push_back({input, sanitized});
    }
    
    void displayResults(const std::string& original, const std::string& sanitized) {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    RESULTS                                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📥 Original:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << original << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "\n";
        std::cout << "📤 Sanitized:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << sanitized << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        InputSanitizer::printStatistics(original, sanitized);
    }
    
    bool promptSave() {
        std::cout << "\n💾 Save to file? (y/n): ";
        char choice;
        std::cin >> choice;
        std::cin.ignore();
        return (choice == 'y' || choice == 'Y');
    }
    
    void saveResult(const std::string& content) {
        std::cout << "📁 Enter filename (default: sanitized_output.txt): ";
        std::string filename;
        std::getline(std::cin, filename);
        
        if (filename.empty()) {
            filename = "sanitized_output.txt";
        }
        
        std::cout << "\n📝 Save mode:" << std::endl;
        std::cout << "  1. Overwrite" << std::endl;
        std::cout << "  2. Append" << std::endl;
        std::cout << "Choice: ";
        
        int mode;
        std::cin >> mode;
        std::cin.ignore();
        
        if (mode == 2) {
            FileManager::appendToFile(filename, content);
        } else {
            FileManager::saveToFile(filename, content);
        }
    }
    
    void viewHistory() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    SANITIZATION HISTORY                        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (history.empty()) {
            std::cout << "No history available." << std::endl;
            return;
        }
        
        for (size_t i = 0; i < history.size(); i++) {
            std::cout << "[" << (i + 1) << "]" << std::endl;
            std::cout << "  Original:  " << history[i].first.substr(0, 50);
            if (history[i].first.length() > 50) std::cout << "...";
            std::cout << std::endl;
            std::cout << "  Sanitized: " << history[i].second.substr(0, 50);
            if (history[i].second.length() > 50) std::cout << "...";
            std::cout << std::endl << std::endl;
        }
        
        std::cout << "Total entries: " << history.size() << std::endl;
    }
    
public:
    void run() {
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    handleBasicSanitization();
                    break;
                
                case 2:
                    handleSanitizationWithSpecialChars();
                    break;
                
                case 3:
                    handleHTMLRemoval();
                    break;
                
                case 4:
                    handleTrimOnly();
                    break;
                
                case 5:
                    handleFullSanitization();
                    break;
                
                case 6:
                    handleCustomSanitization();
                    break;
                
                case 7:
                    viewHistory();
                    break;
                
                case 8:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice" << std::endl;
            }
        }
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void runDemos() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          SANITIZATION DEMOS                    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    // Demo 1: Basic sanitization
    std::cout << "\n" << std::string(70, '═') << std::endl;
    std::cout << "DEMO 1: Basic Alphanumeric Sanitization" << std::endl;
    std::cout << std::string(70, '═') << std::endl;
    
    std::string test1 = "  Hello, World! 123 @#$%  ";
    std::string result1 = InputSanitizer::trim(test1);
    result1 = InputSanitizer::keepAlphanumeric(result1);
    
    std::cout << "Original:  \"" << test1 << "\"" << std::endl;
    std::cout << "Sanitized: \"" << result1 << "\"" << std::endl;
    
    // Demo 2: HTML removal
    std::cout << "\n" << std::string(70, '═') << std::endl;
    std::cout << "DEMO 2: HTML Tag Removal" << std::endl;
    std::cout << std::string(70, '═') << std::endl;
    
    std::string test2 = "<p>This is <strong>bold</strong> text</p>";
    std::string result2 = InputSanitizer::removeHTMLTags(test2);
    
    std::cout << "Original:  \"" << test2 << "\"" << std::endl;
    std::cout << "Sanitized: \"" << result2 << "\"" << std::endl;
    
    // Demo 3: Case conversion
    std::cout << "\n" << std::string(70, '═') << std::endl;
    std::cout << "DEMO 3: Case Conversion" << std::endl;
    std::cout << std::string(70, '═') << std::endl;
    
    std::string test3 = "hello world from c++";
    
    std::cout << "Original:   \"" << test3 << "\"" << std::endl;
    std::cout << "Lowercase:  \"" << InputSanitizer::toLowerCase(test3) << "\"" << std::endl;
    std::cout << "Uppercase:  \"" << InputSanitizer::toUpperCase(test3) << "\"" << std::endl;
    std::cout << "Title Case: \"" << InputSanitizer::toTitleCase(test3) << "\"" << std::endl;
    
    // Demo 4: Email validation
    std::cout << "\n" << std::string(70, '═') << std::endl;
    std::cout << "DEMO 4: Email Validation" << std::endl;
    std::cout << std::string(70, '═') << std::endl;
    
    std::vector<std::string> emails = {
        "user@example.com",
        "invalid.email",
        "another@test.co.uk",
        "@invalid.com"
    };
    
    for (const auto& email : emails) {
        std::cout << email << " : " 
                  << (InputSanitizer::isValidEmail(email) ? "✅ Valid" : "❌ Invalid") 
                  << std::endl;
    }
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║    INPUT SANITIZER & FILE SAVER                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nSelect mode:" << std::endl;
    std::cout << "  1. Interactive mode" << std::endl;
    std::cout << "  2. Run demos" << std::endl;
    std::cout << "\nChoice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        InteractiveSanitizer sanitizer;
        sanitizer.run();
    } else {
        runDemos();
    }
    
    std::cout << "\n";
    return 0;
}