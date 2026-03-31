#include <iostream>
#include <string>
#include <cstring>
#include <vector>
#include <memory>
#include <stdexcept>
#include <iomanip>

// ============================================================================
// SAFE BUFFER CLASS - PREVENTS BUFFER OVERFLOWS
// ============================================================================

class SafeBuffer {
private:
    char* buffer_;
    size_t capacity_;
    size_t size_;
    bool readOnly_;
    
    void checkBounds(size_t index) const {
        if (index >= size_) {
            throw std::out_of_range("Buffer index out of range");
        }
    }
    
    void checkCapacity(size_t required) const {
        if (required > capacity_) {
            throw std::overflow_error("Buffer capacity exceeded");
        }
    }
    
    void checkWriteAccess() const {
        if (readOnly_) {
            throw std::runtime_error("Buffer is read-only");
        }
    }
    
public:
    SafeBuffer(size_t capacity = 256)
        : buffer_(nullptr), capacity_(capacity), size_(0), readOnly_(false) {
        if (capacity == 0) {
            throw std::invalid_argument("Capacity must be greater than 0");
        }
        
        buffer_ = new char[capacity_];
        std::memset(buffer_, 0, capacity_);
    }
    
    ~SafeBuffer() {
        if (buffer_) {
            // Securely clear sensitive data
            std::memset(buffer_, 0, capacity_);
            delete[] buffer_;
        }
    }
    
    // Copy constructor
    SafeBuffer(const SafeBuffer& other)
        : buffer_(nullptr), capacity_(other.capacity_), 
          size_(other.size_), readOnly_(false) {
        buffer_ = new char[capacity_];
        std::memcpy(buffer_, other.buffer_, size_);
    }
    
    // Move constructor
    SafeBuffer(SafeBuffer&& other) noexcept
        : buffer_(other.buffer_), capacity_(other.capacity_),
          size_(other.size_), readOnly_(other.readOnly_) {
        other.buffer_ = nullptr;
        other.capacity_ = 0;
        other.size_ = 0;
    }
    
    // Safe write with bounds checking
    size_t write(const char* data, size_t length) {
        checkWriteAccess();
        
        if (!data) {
            throw std::invalid_argument("Null data pointer");
        }
        
        size_t writeSize = std::min(length, capacity_ - 1);
        
        if (writeSize < length) {
            std::cerr << "Warning: Data truncated from " << length 
                     << " to " << writeSize << " bytes" << std::endl;
        }
        
        std::memcpy(buffer_, data, writeSize);
        buffer_[writeSize] = '\0';
        size_ = writeSize;
        
        return writeSize;
    }
    
    // Safe append with bounds checking
    size_t append(const char* data, size_t length) {
        checkWriteAccess();
        
        if (!data) {
            throw std::invalid_argument("Null data pointer");
        }
        
        size_t available = capacity_ - size_ - 1;
        size_t appendSize = std::min(length, available);
        
        if (appendSize < length) {
            std::cerr << "Warning: Append truncated from " << length 
                     << " to " << appendSize << " bytes" << std::endl;
        }
        
        std::memcpy(buffer_ + size_, data, appendSize);
        size_ += appendSize;
        buffer_[size_] = '\0';
        
        return appendSize;
    }
    
    // Safe string copy
    size_t copyString(const std::string& str) {
        return write(str.c_str(), str.length());
    }
    
    // Safe concatenation
    size_t appendString(const std::string& str) {
        return append(str.c_str(), str.length());
    }
    
    // Safe character access
    char& at(size_t index) {
        checkWriteAccess();
        checkBounds(index);
        return buffer_[index];
    }
    
    const char& at(size_t index) const {
        checkBounds(index);
        return buffer_[index];
    }
    
    // Safe read
    size_t read(char* dest, size_t maxLength) const {
        if (!dest) {
            throw std::invalid_argument("Null destination pointer");
        }
        
        size_t readSize = std::min(size_, maxLength - 1);
        std::memcpy(dest, buffer_, readSize);
        dest[readSize] = '\0';
        
        return readSize;
    }
    
    // Clear buffer securely
    void clear() {
        checkWriteAccess();
        std::memset(buffer_, 0, capacity_);
        size_ = 0;
    }
    
    // Getters
    const char* data() const { return buffer_; }
    size_t size() const { return size_; }
    size_t capacity() const { return capacity_; }
    size_t available() const { return capacity_ - size_ - 1; }
    
    // Make buffer read-only
    void makeReadOnly() { readOnly_ = true; }
    bool isReadOnly() const { return readOnly_; }
    
    // Convert to string
    std::string toString() const {
        return std::string(buffer_, size_);
    }
    
    // Print buffer info
    void printInfo() const {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║         SAFE BUFFER INFO               ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Capacity:  " << std::left << std::setw(28) << capacity_ << "║" << std::endl;
        std::cout << "║ Size:      " << std::left << std::setw(28) << size_ << "║" << std::endl;
        std::cout << "║ Available: " << std::left << std::setw(28) << available() << "║" << std::endl;
        std::cout << "║ Read-Only: " << std::left << std::setw(28) << (readOnly_ ? "Yes" : "No") << "║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
    }
};

// ============================================================================
// UNSAFE VS SAFE BUFFER COMPARISON
// ============================================================================

class BufferOverflowDemo {
public:
    // UNSAFE: Classic buffer overflow vulnerability
    static void unsafeBufferExample() {
        std::cout << "\n=== UNSAFE BUFFER EXAMPLE (DO NOT USE) ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        char buffer[10];  // Small buffer
        
        std::cout << "\nBuffer size: 10 bytes" << std::endl;
        std::cout << "Attempting to copy 20 characters..." << std::endl;
        
        // DANGEROUS: No bounds checking!
        const char* data = "This is a very long string that will overflow";
        
        std::cout << "Using strcpy (UNSAFE):" << std::endl;
        // strcpy(buffer, data);  // BUFFER OVERFLOW! (commented for safety)
        std::cout << "✗ This would cause buffer overflow!" << std::endl;
        
        std::cout << "\nUsing strncpy (SAFER but still risky):" << std::endl;
        strncpy(buffer, data, sizeof(buffer) - 1);
        buffer[sizeof(buffer) - 1] = '\0';
        std::cout << "✓ Result: " << buffer << std::endl;
        std::cout << "  (Data truncated to fit buffer)" << std::endl;
    }
    
    // SAFE: Using SafeBuffer class
    static void safeBufferExample() {
        std::cout << "\n\n=== SAFE BUFFER EXAMPLE ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        try {
            SafeBuffer buffer(10);
            
            std::cout << "\nBuffer capacity: 10 bytes" << std::endl;
            std::cout << "Attempting to write 20 characters..." << std::endl;
            
            const char* data = "This is a very long string";
            size_t written = buffer.write(data, strlen(data));
            
            std::cout << "✓ Safely written: " << written << " bytes" << std::endl;
            std::cout << "  Result: " << buffer.data() << std::endl;
            
            buffer.printInfo();
            
            // Demonstrate append
            std::cout << "\nAttempting to append more data..." << std::endl;
            size_t appended = buffer.append("!!!", 3);
            std::cout << "✓ Appended: " << appended << " bytes" << std::endl;
            std::cout << "  Result: " << buffer.data() << std::endl;
            
            buffer.printInfo();
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }
    
    // Demonstrate bounds checking
    static void boundsCheckingExample() {
        std::cout << "\n\n=== BOUNDS CHECKING EXAMPLE ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        try {
            SafeBuffer buffer(20);
            buffer.copyString("Hello World");
            
            std::cout << "\nBuffer content: " << buffer.data() << std::endl;
            
            // Safe access
            std::cout << "\nAccessing valid index (5): ";
            std::cout << buffer.at(5) << std::endl;
            
            // Out of bounds access
            std::cout << "\nAttempting to access invalid index (100)..." << std::endl;
            try {
                char c = buffer.at(100);
                std::cout << c << std::endl;
            } catch (const std::out_of_range& e) {
                std::cout << "✓ Exception caught: " << e.what() << std::endl;
            }
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }
    
    // Demonstrate read-only protection
    static void readOnlyExample() {
        std::cout << "\n\n=== READ-ONLY PROTECTION EXAMPLE ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        try {
            SafeBuffer buffer(50);
            buffer.copyString("Sensitive data");
            
            std::cout << "\nBuffer content: " << buffer.data() << std::endl;
            
            // Make read-only
            buffer.makeReadOnly();
            std::cout << "Buffer is now read-only" << std::endl;
            
            // Attempt to modify
            std::cout << "\nAttempting to modify read-only buffer..." << std::endl;
            try {
                buffer.copyString("New data");
            } catch (const std::runtime_error& e) {
                std::cout << "✓ Exception caught: " << e.what() << std::endl;
            }
            
            // Can still read
            std::cout << "\nReading is still allowed: " << buffer.data() << std::endl;
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
    }
    
    // Input validation example
    static void inputValidationExample() {
        std::cout << "\n\n=== INPUT VALIDATION EXAMPLE ===" << std::endl;
        std::cout << std::string(60, '=') << std::endl;
        
        SafeBuffer buffer(100);
        
        std::cout << "\nEnter some text (max 99 characters): ";
        std::string input;
        std::getline(std::cin, input);
        
        // Validate and sanitize input
        std::string sanitized;
        for (char c : input) {
            if (std::isprint(c) || c == ' ') {
                sanitized += c;
            }
        }
        
        size_t written = buffer.copyString(sanitized);
        
        std::cout << "\n✓ Safely stored " << written << " bytes" << std::endl;
        std::cout << "Content: " << buffer.data() << std::endl;
        
        buffer.printInfo();
    }
};

// ============================================================================
// SECURE STRING OPERATIONS
// ============================================================================

class SecureStringOps {
public:
    // Safe string concatenation
    static std::string safeConcatenate(const std::vector<std::string>& strings,
                                      size_t maxLength = 1000) {
        size_t totalLength = 0;
        
        for (const auto& str : strings) {
            totalLength += str.length();
        }
        
        if (totalLength > maxLength) {
            throw std::overflow_error("Concatenated string exceeds maximum length");
        }
        
        std::string result;
        result.reserve(totalLength);
        
        for (const auto& str : strings) {
            result += str;
        }
        
        return result;
    }
    
    // Safe string formatting
    static std::string safeFormat(const char* format, ...) {
        char buffer[1024];
        
        va_list args;
        va_start(args, format);
        
        int written = vsnprintf(buffer, sizeof(buffer), format, args);
        
        va_end(args);
        
        if (written < 0) {
            throw std::runtime_error("Format error");
        }
        
        if (written >= static_cast<int>(sizeof(buffer))) {
            throw std::overflow_error("Formatted string too long");
        }
        
        return std::string(buffer);
    }
    
    // Safe substring extraction
    static std::string safeSubstring(const std::string& str, 
                                    size_t start, size_t length) {
        if (start >= str.length()) {
            throw std::out_of_range("Start index out of range");
        }
        
        size_t actualLength = std::min(length, str.length() - start);
        return str.substr(start, actualLength);
    }
};

// ============================================================================
// MAIN DEMONSTRATION
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║           BUFFER OVERFLOW PREVENTION DEMONSTRATION             ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    while (true) {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Unsafe vs Safe Buffer Comparison   ║" << std::endl;
        std::cout << "║ 2. Bounds Checking Demo                ║" << std::endl;
        std::cout << "║ 3. Read-Only Protection Demo           ║" << std::endl;
        std::cout << "║ 4. Input Validation Demo               ║" << std::endl;
        std::cout << "║ 5. Safe String Operations              ║" << std::endl;
        std::cout << "║ 6. Exit                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 6) break;
        
        switch (choice) {
            case 1:
                BufferOverflowDemo::unsafeBufferExample();
                BufferOverflowDemo::safeBufferExample();
                break;
                
            case 2:
                BufferOverflowDemo::boundsCheckingExample();
                break;
                
            case 3:
                BufferOverflowDemo::readOnlyExample();
                break;
                
            case 4:
                BufferOverflowDemo::inputValidationExample();
                break;
                
            case 5: {
                std::cout << "\n=== SAFE STRING OPERATIONS ===" << std::endl;
                
                try {
                    std::vector<std::string> parts = {"Hello", " ", "World", "!"};
                    std::string result = SecureStringOps::safeConcatenate(parts);
                    std::cout << "Concatenated: " << result << std::endl;
                    
                    std::string formatted = SecureStringOps::safeFormat(
                        "Number: %d, String: %s", 42, "test");
                    std::cout << "Formatted: " << formatted << std::endl;
                    
                    std::string sub = SecureStringOps::safeSubstring(result, 0, 5);
                    std::cout << "Substring: " << sub << std::endl;
                    
                } catch (const std::exception& e) {
                    std::cerr << "Error: " << e.what() << std::endl;
                }
                break;
            }
            
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
    
    std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Program completed successfully!      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    
    return 0;
}