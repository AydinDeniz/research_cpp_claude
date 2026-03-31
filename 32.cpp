// ============================================
// STRING REVERSAL WITH CHARACTER BUFFER
// ============================================

#include <iostream>
#include <cstring>
#include <algorithm>
#include <cctype>

// ============================================
// STRING REVERSAL FUNCTIONS
// ============================================

class StringReverser {
public:
    // Method 1: In-place reversal using two pointers
    static void reverseInPlace(char* str) {
        if (!str || *str == '\0') return;
        
        char* start = str;
        char* end = str + strlen(str) - 1;
        
        while (start < end) {
            // Swap characters
            char temp = *start;
            *start = *end;
            *end = temp;
            
            start++;
            end--;
        }
    }
    
    // Method 2: Reversal using a temporary buffer
    static void reverseWithBuffer(const char* source, char* destination) {
        if (!source || !destination) return;
        
        int length = strlen(source);
        
        for (int i = 0; i < length; i++) {
            destination[i] = source[length - 1 - i];
        }
        
        destination[length] = '\0';
    }
    
    // Method 3: Recursive reversal
    static void reverseRecursive(char* str, int start, int end) {
        if (start >= end) return;
        
        // Swap
        char temp = str[start];
        str[start] = str[end];
        str[end] = temp;
        
        // Recursive call
        reverseRecursive(str, start + 1, end - 1);
    }
    
    // Method 4: Reverse words in a sentence
    static void reverseWords(char* str) {
        if (!str || *str == '\0') return;
        
        // First reverse the entire string
        reverseInPlace(str);
        
        // Then reverse each word
        char* wordStart = str;
        char* temp = str;
        
        while (*temp) {
            temp++;
            
            if (*temp == '\0' || *temp == ' ') {
                // Reverse the word
                char* wordEnd = temp - 1;
                while (wordStart < wordEnd) {
                    char t = *wordStart;
                    *wordStart = *wordEnd;
                    *wordEnd = t;
                    wordStart++;
                    wordEnd--;
                }
                
                wordStart = temp + 1;
            }
        }
    }
    
    // Method 5: Reverse only alphabetic characters
    static void reverseAlphaOnly(char* str) {
        if (!str || *str == '\0') return;
        
        int left = 0;
        int right = strlen(str) - 1;
        
        while (left < right) {
            // Skip non-alphabetic from left
            while (left < right && !isalpha(str[left])) {
                left++;
            }
            
            // Skip non-alphabetic from right
            while (left < right && !isalpha(str[right])) {
                right--;
            }
            
            if (left < right) {
                char temp = str[left];
                str[left] = str[right];
                str[right] = temp;
                left++;
                right--;
            }
        }
    }
    
    // Print character buffer with details
    static void printBuffer(const char* buffer, const std::string& label) {
        std::cout << "\n" << label << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "String: \"" << buffer << "\"" << std::endl;
        std::cout << "Length: " << strlen(buffer) << " characters" << std::endl;
        
        std::cout << "Bytes:  ";
        for (size_t i = 0; i < strlen(buffer); i++) {
            std::cout << std::hex << (int)(unsigned char)buffer[i] << " ";
        }
        std::cout << std::dec << std::endl;
        
        std::cout << "Chars:  ";
        for (size_t i = 0; i < strlen(buffer); i++) {
            if (isprint(buffer[i])) {
                std::cout << buffer[i] << "  ";
            } else {
                std::cout << ".  ";
            }
        }
        std::cout << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// INTERACTIVE STRING REVERSER
// ============================================

class InteractiveReverser {
private:
    static const int MAX_BUFFER_SIZE = 1024;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║        STRING REVERSAL MENU                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Reverse entire string (in-place)" << std::endl;
        std::cout << "  2. Reverse with buffer copy" << std::endl;
        std::cout << "  3. Reverse recursively" << std::endl;
        std::cout << "  4. Reverse words in sentence" << std::endl;
        std::cout << "  5. Reverse alphabetic characters only" << std::endl;
        std::cout << "  6. Enter new string" << std::endl;
        std::cout << "  7. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║     STRING REVERSAL WITH CHARACTER BUFFER      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        char buffer[MAX_BUFFER_SIZE];
        bool hasString = false;
        
        while (true) {
            if (!hasString) {
                std::cout << "\n📝 Enter a string (max " << MAX_BUFFER_SIZE - 1 
                          << " characters): ";
                std::cin.getline(buffer, MAX_BUFFER_SIZE);
                
                if (strlen(buffer) == 0) {
                    std::cout << "❌ Empty string. Please try again." << std::endl;
                    continue;
                }
                
                hasString = true;
                StringReverser::printBuffer(buffer, "Original String");
            }
            
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore(); // Clear newline
            
            if (choice == 7) {
                std::cout << "\n👋 Goodbye!" << std::endl;
                break;
            } else if (choice == 6) {
                hasString = false;
                continue;
            }
            
            // Make a working copy
            char workingCopy[MAX_BUFFER_SIZE];
            strcpy(workingCopy, buffer);
            
            switch (choice) {
                case 1: {
                    std::cout << "\n🔄 Reversing in-place..." << std::endl;
                    StringReverser::reverseInPlace(workingCopy);
                    StringReverser::printBuffer(workingCopy, "Reversed String");
                    break;
                }
                
                case 2: {
                    std::cout << "\n🔄 Reversing with buffer..." << std::endl;
                    char reversed[MAX_BUFFER_SIZE];
                    StringReverser::reverseWithBuffer(buffer, reversed);
                    StringReverser::printBuffer(reversed, "Reversed String");
                    break;
                }
                
                case 3: {
                    std::cout << "\n🔄 Reversing recursively..." << std::endl;
                    StringReverser::reverseRecursive(workingCopy, 0, strlen(workingCopy) - 1);
                    StringReverser::printBuffer(workingCopy, "Reversed String");
                    break;
                }
                
                case 4: {
                    std::cout << "\n🔄 Reversing words..." << std::endl;
                    StringReverser::reverseWords(workingCopy);
                    StringReverser::printBuffer(workingCopy, "Words Reversed");
                    break;
                }
                
                case 5: {
                    std::cout << "\n🔄 Reversing alphabetic characters only..." << std::endl;
                    StringReverser::reverseAlphaOnly(workingCopy);
                    StringReverser::printBuffer(workingCopy, "Alpha Reversed");
                    break;
                }
                
                default:
                    std::cout << "❌ Invalid choice. Please try again." << std::endl;
            }
        }
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicReversal() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic String Reversal                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    char str1[] = "Hello, World!";
    StringReverser::printBuffer(str1, "Original");
    
    StringReverser::reverseInPlace(str1);
    StringReverser::printBuffer(str1, "Reversed");
}

void demo2_bufferCopy() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Reversal with Buffer Copy            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    const char source[] = "C++ Programming";
    char destination[100];
    
    StringReverser::printBuffer(source, "Source");
    
    StringReverser::reverseWithBuffer(source, destination);
    StringReverser::printBuffer(destination, "Destination (Reversed)");
}

void demo3_wordReversal() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Word Reversal in Sentence            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    char sentence[] = "The quick brown fox";
    StringReverser::printBuffer(sentence, "Original Sentence");
    
    StringReverser::reverseWords(sentence);
    StringReverser::printBuffer(sentence, "Words Reversed");
}

void demo4_alphaOnly() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Alphabetic Characters Only           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    char str[] = "a1b2c3d4e5";
    StringReverser::printBuffer(str, "Original");
    
    StringReverser::reverseAlphaOnly(str);
    StringReverser::printBuffer(str, "Alpha Reversed (numbers stay in place)");
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║     STRING REVERSAL WITH CHARACTER BUFFER      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nChoose mode:" << std::endl;
    std::cout << "  1. Interactive mode" << std::endl;
    std::cout << "  2. Run demos" << std::endl;
    std::cout << "\nEnter choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        InteractiveReverser reverser;
        reverser.run();
    } else {
        demo1_basicReversal();
        demo2_bufferCopy();
        demo3_wordReversal();
        demo4_alphaOnly();
        
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    }
    
    std::cout << "\n";
    return 0;
}