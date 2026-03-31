// ============================================
// DYNAMIC STRING BUFFER WITH USER INPUT
// ============================================

#include <iostream>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <iomanip>
#include <sstream>

// ============================================
// DYNAMIC STRING BUFFER CLASS
// ============================================

class DynamicStringBuffer {
private:
    char* buffer;
    size_t capacity;
    size_t length;
    
    void resize(size_t newCapacity) {
        char* newBuffer = new char[newCapacity];
        
        if (buffer) {
            memcpy(newBuffer, buffer, length);
            delete[] buffer;
        }
        
        buffer = newBuffer;
        capacity = newCapacity;
        
        std::cout << "🔄 Buffer resized to " << capacity << " bytes" << std::endl;
    }
    
public:
    DynamicStringBuffer(size_t initialCapacity = 16) 
        : buffer(nullptr), capacity(initialCapacity), length(0) {
        buffer = new char[capacity];
        buffer[0] = '\0';
        
        std::cout << "✅ Buffer created with capacity: " << capacity << " bytes" << std::endl;
    }
    
    ~DynamicStringBuffer() {
        if (buffer) {
            delete[] buffer;
            std::cout << "🧹 Buffer destroyed" << std::endl;
        }
    }
    
    // Prevent copying
    DynamicStringBuffer(const DynamicStringBuffer&) = delete;
    DynamicStringBuffer& operator=(const DynamicStringBuffer&) = delete;
    
    // Move constructor
    DynamicStringBuffer(DynamicStringBuffer&& other) noexcept 
        : buffer(other.buffer), capacity(other.capacity), length(other.length) {
        other.buffer = nullptr;
        other.capacity = 0;
        other.length = 0;
    }
    
    // Append character
    void append(char c) {
        if (length + 1 >= capacity) {
            resize(capacity * 2);
        }
        
        buffer[length++] = c;
        buffer[length] = '\0';
    }
    
    // Append string
    void append(const char* str) {
        size_t strLen = strlen(str);
        
        while (length + strLen >= capacity) {
            resize(capacity * 2);
        }
        
        memcpy(buffer + length, str, strLen);
        length += strLen;
        buffer[length] = '\0';
    }
    
    // Clear buffer
    void clear() {
        length = 0;
        if (buffer) {
            buffer[0] = '\0';
        }
        std::cout << "🧹 Buffer cleared" << std::endl;
    }
    
    // Get C-string
    const char* c_str() const {
        return buffer;
    }
    
    // Get length
    size_t size() const {
        return length;
    }
    
    // Get capacity
    size_t getCapacity() const {
        return capacity;
    }
    
    // Check if empty
    bool empty() const {
        return length == 0;
    }
    
    // Print buffer info
    void printInfo() const {
        std::cout << "\n📊 Buffer Information:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Length: " << length << " characters" << std::endl;
        std::cout << "  Capacity: " << capacity << " bytes" << std::endl;
        std::cout << "  Usage: " << std::fixed << std::setprecision(1) 
                  << (capacity > 0 ? (double)length / capacity * 100 : 0) << "%" << std::endl;
        std::cout << "  Memory address: " << (void*)buffer << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
    
    // Print buffer content
    void print() const {
        std::cout << "\n📄 Buffer Content:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << buffer << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
    
    // Print with hex dump
    void printHexDump() const {
        std::cout << "\n🔍 Hex Dump:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        for (size_t i = 0; i < length; i += 16) {
            // Address
            std::cout << std::setw(8) << std::setfill('0') << std::hex << i << "  ";
            
            // Hex values
            for (size_t j = 0; j < 16; j++) {
                if (i + j < length) {
                    std::cout << std::setw(2) << std::setfill('0') << std::hex 
                              << (int)(unsigned char)buffer[i + j] << " ";
                } else {
                    std::cout << "   ";
                }
                
                if (j == 7) std::cout << " ";
            }
            
            std::cout << " |";
            
            // ASCII representation
            for (size_t j = 0; j < 16 && i + j < length; j++) {
                char c = buffer[i + j];
                std::cout << (isprint(c) ? c : '.');
            }
            
            std::cout << "|" << std::endl;
        }
        
        std::cout << std::dec << std::setfill(' ');
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// USER INPUT HANDLER
// ============================================

class UserInputHandler {
private:
    std::vector<DynamicStringBuffer*> history;
    
public:
    ~UserInputHandler() {
        clearHistory();
    }
    
    // Read user input with dynamic allocation
    DynamicStringBuffer* readInput(size_t initialCapacity = 16) {
        std::cout << "\n📝 Enter text (press Enter when done):" << std::endl;
        std::cout << ">> ";
        
        DynamicStringBuffer* buffer = new DynamicStringBuffer(initialCapacity);
        
        char c;
        while (std::cin.get(c) && c != '\n') {
            buffer->append(c);
        }
        
        return buffer;
    }
    
    // Read multiline input
    DynamicStringBuffer* readMultilineInput() {
        std::cout << "\n📝 Enter multiline text (type 'END' on a new line to finish):" << std::endl;
        
        DynamicStringBuffer* buffer = new DynamicStringBuffer(64);
        std::string line;
        
        while (std::getline(std::cin, line)) {
            if (line == "END") {
                break;
            }
            
            buffer->append(line.c_str());
            buffer->append("\n");
        }
        
        return buffer;
    }
    
    // Read with character limit
    DynamicStringBuffer* readInputWithLimit(size_t maxChars) {
        std::cout << "\n📝 Enter text (max " << maxChars << " characters):" << std::endl;
        std::cout << ">> ";
        
        DynamicStringBuffer* buffer = new DynamicStringBuffer(16);
        
        char c;
        size_t count = 0;
        
        while (count < maxChars && std::cin.get(c) && c != '\n') {
            buffer->append(c);
            count++;
        }
        
        // Clear remaining input
        if (count == maxChars) {
            std::cin.ignore(10000, '\n');
            std::cout << "\n⚠️  Input truncated at " << maxChars << " characters" << std::endl;
        }
        
        return buffer;
    }
    
    // Add to history
    void addToHistory(DynamicStringBuffer* buffer) {
        history.push_back(buffer);
    }
    
    // Print history
    void printHistory() {
        std::cout << "\n📜 Input History:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        if (history.empty()) {
            std::cout << "  (empty)" << std::endl;
        } else {
            for (size_t i = 0; i < history.size(); i++) {
                std::cout << "  [" << (i + 1) << "] " << history[i]->c_str() << std::endl;
            }
        }
        
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "Total entries: " << history.size() << std::endl;
    }
    
    // Clear history
    void clearHistory() {
        for (auto buffer : history) {
            delete buffer;
        }
        history.clear();
    }
    
    // Get statistics
    void printStatistics() {
        std::cout << "\n📊 Statistics:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        size_t totalChars = 0;
        size_t totalCapacity = 0;
        
        for (const auto& buffer : history) {
            totalChars += buffer->size();
            totalCapacity += buffer->getCapacity();
        }
        
        std::cout << "  Total inputs: " << history.size() << std::endl;
        std::cout << "  Total characters: " << totalChars << std::endl;
        std::cout << "  Total capacity: " << totalCapacity << " bytes" << std::endl;
        
        if (!history.empty()) {
            std::cout << "  Average length: " << (totalChars / history.size()) << " chars" << std::endl;
        }
        
        std::cout << std::string(60, '─') << std::endl;
    }
};

// ============================================
// INTERACTIVE INTERFACE
// ============================================

class InteractiveStringBuffer {
private:
    UserInputHandler handler;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      DYNAMIC STRING BUFFER MENU                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Read single-line input" << std::endl;
        std::cout << "  2. Read multiline input" << std::endl;
        std::cout << "  3. Read with character limit" << std::endl;
        std::cout << "  4. View input history" << std::endl;
        std::cout << "  5. View statistics" << std::endl;
        std::cout << "  6. Clear history" << std::endl;
        std::cout << "  7. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║    DYNAMIC STRING BUFFER DEMONSTRATION         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            DynamicStringBuffer* buffer = nullptr;
            
            switch (choice) {
                case 1:
                    buffer = handler.readInput();
                    buffer->printInfo();
                    buffer->print();
                    handler.addToHistory(buffer);
                    break;
                
                case 2:
                    buffer = handler.readMultilineInput();
                    buffer->printInfo();
                    buffer->print();
                    buffer->printHexDump();
                    handler.addToHistory(buffer);
                    break;
                
                case 3: {
                    std::cout << "Enter character limit: ";
                    size_t limit;
                    std::cin >> limit;
                    std::cin.ignore();
                    
                    buffer = handler.readInputWithLimit(limit);
                    buffer->printInfo();
                    buffer->print();
                    handler.addToHistory(buffer);
                    break;
                }
                
                case 4:
                    handler.printHistory();
                    break;
                
                case 5:
                    handler.printStatistics();
                    break;
                
                case 6:
                    handler.clearHistory();
                    std::cout << "✅ History cleared" << std::endl;
                    break;
                
                case 7:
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

void demo1_basicUsage() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Dynamic Buffer Usage           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DynamicStringBuffer buffer(8);
    
    std::cout << "\nAppending 'Hello'..." << std::endl;
    buffer.append("Hello");
    buffer.printInfo();
    
    std::cout << "\nAppending ' World!'..." << std::endl;
    buffer.append(" World!");
    buffer.printInfo();
    
    buffer.print();
}

void demo2_characterByCharacter() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Character-by-Character Input         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DynamicStringBuffer buffer(4);
    
    const char* text = "Dynamic allocation!";
    
    std::cout << "\nAppending: \"" << text << "\"" << std::endl;
    
    for (const char* p = text; *p; p++) {
        buffer.append(*p);
    }
    
    buffer.printInfo();
    buffer.print();
}

void demo3_memoryGrowth() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Memory Growth Demonstration          ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    DynamicStringBuffer buffer(2);
    
    std::cout << "\nInitial state:" << std::endl;
    buffer.printInfo();
    
    for (int i = 0; i < 100; i++) {
        buffer.append('A');
    }
    
    std::cout << "\nAfter appending 100 'A' characters:" << std::endl;
    buffer.printInfo();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DYNAMIC STRING BUFFER WITH USER INPUT        ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nChoose mode:" << std::endl;
    std::cout << "  1. Interactive mode" << std::endl;
    std::cout << "  2. Run demos" << std::endl;
    std::cout << "\nEnter choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        InteractiveStringBuffer interface;
        interface.run();
    } else {
        demo1_basicUsage();
        demo2_characterByCharacter();
        demo3_memoryGrowth();
        
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    }
    
    std::cout << "\n";
    return 0;
}