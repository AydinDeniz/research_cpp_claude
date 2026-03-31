// ============================================
// FILE ENCRYPTION/DECRYPTION TOOL
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstring>
#include <ctime>
#include <iomanip>
#include <sstream>

// Simple XOR-based encryption (for demonstration)
// In production, use proper libraries like OpenSSL

// ============================================
// ENCRYPTION UTILITIES
// ============================================

class EncryptionUtils {
public:
    // Generate key from password using simple hash
    static std::vector<unsigned char> generateKey(const std::string& password, size_t keyLength = 32) {
        std::vector<unsigned char> key(keyLength);
        
        unsigned long hash = 5381;
        for (char c : password) {
            hash = ((hash << 5) + hash) + c;
        }
        
        // Fill key with derived values
        for (size_t i = 0; i < keyLength; i++) {
            key[i] = (hash >> (i % 32)) ^ (i * 37);
            hash = ((hash << 5) + hash) + key[i];
        }
        
        return key;
    }
    
    // XOR encryption/decryption
    static std::vector<unsigned char> xorCrypt(const std::vector<unsigned char>& data, 
                                               const std::vector<unsigned char>& key) {
        std::vector<unsigned char> result(data.size());
        
        for (size_t i = 0; i < data.size(); i++) {
            result[i] = data[i] ^ key[i % key.size()];
        }
        
        return result;
    }
    
    // Add salt to data
    static std::vector<unsigned char> addSalt(const std::vector<unsigned char>& data) {
        std::vector<unsigned char> result;
        
        // Add 16-byte salt at the beginning
        srand(time(nullptr));
        for (int i = 0; i < 16; i++) {
            result.push_back(rand() % 256);
        }
        
        // Add original data
        result.insert(result.end(), data.begin(), data.end());
        
        return result;
    }
    
    // Remove salt from data
    static std::vector<unsigned char> removeSalt(const std::vector<unsigned char>& data) {
        if (data.size() < 16) {
            return data;
        }
        
        return std::vector<unsigned char>(data.begin() + 16, data.end());
    }
    
    // Calculate checksum
    static unsigned int calculateChecksum(const std::vector<unsigned char>& data) {
        unsigned int checksum = 0;
        for (unsigned char byte : data) {
            checksum = ((checksum << 5) + checksum) + byte;
        }
        return checksum;
    }
};

// ============================================
// FILE ENCRYPTOR CLASS
// ============================================

class FileEncryptor {
private:
    std::string password;
    std::vector<unsigned char> key;
    
    std::vector<unsigned char> readFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary | std::ios::ate);
        
        if (!file.is_open()) {
            throw std::runtime_error("Cannot open file: " + filename);
        }
        
        size_t fileSize = file.tellg();
        file.seekg(0, std::ios::beg);
        
        std::vector<unsigned char> data(fileSize);
        file.read(reinterpret_cast<char*>(data.data()), fileSize);
        file.close();
        
        return data;
    }
    
    void writeFile(const std::string& filename, const std::vector<unsigned char>& data) {
        std::ofstream file(filename, std::ios::binary);
        
        if (!file.is_open()) {
            throw std::runtime_error("Cannot create file: " + filename);
        }
        
        file.write(reinterpret_cast<const char*>(data.data()), data.size());
        file.close();
    }
    
public:
    FileEncryptor(const std::string& pass) : password(pass) {
        key = EncryptionUtils::generateKey(password);
    }
    
    bool encryptFile(const std::string& inputFile, const std::string& outputFile) {
        try {
            std::cout << "🔐 Encrypting file: " << inputFile << std::endl;
            
            // Read file
            std::vector<unsigned char> data = readFile(inputFile);
            std::cout << "📊 File size: " << data.size() << " bytes" << std::endl;
            
            // Calculate checksum
            unsigned int checksum = EncryptionUtils::calculateChecksum(data);
            
            // Add checksum to data
            std::vector<unsigned char> dataWithChecksum;
            dataWithChecksum.push_back((checksum >> 24) & 0xFF);
            dataWithChecksum.push_back((checksum >> 16) & 0xFF);
            dataWithChecksum.push_back((checksum >> 8) & 0xFF);
            dataWithChecksum.push_back(checksum & 0xFF);
            dataWithChecksum.insert(dataWithChecksum.end(), data.begin(), data.end());
            
            // Add salt
            std::vector<unsigned char> saltedData = EncryptionUtils::addSalt(dataWithChecksum);
            
            // Encrypt
            std::vector<unsigned char> encrypted = EncryptionUtils::xorCrypt(saltedData, key);
            
            // Write encrypted file
            writeFile(outputFile, encrypted);
            
            std::cout << "✅ Encryption complete!" << std::endl;
            std::cout << "📁 Output file: " << outputFile << std::endl;
            std::cout << "📊 Encrypted size: " << encrypted.size() << " bytes" << std::endl;
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "❌ Encryption failed: " << e.what() << std::endl;
            return false;
        }
    }
    
    bool decryptFile(const std::string& inputFile, const std::string& outputFile) {
        try {
            std::cout << "🔓 Decrypting file: " << inputFile << std::endl;
            
            // Read encrypted file
            std::vector<unsigned char> encrypted = readFile(inputFile);
            std::cout << "📊 Encrypted size: " << encrypted.size() << " bytes" << std::endl;
            
            // Decrypt
            std::vector<unsigned char> decrypted = EncryptionUtils::xorCrypt(encrypted, key);
            
            // Remove salt
            std::vector<unsigned char> unsalted = EncryptionUtils::removeSalt(decrypted);
            
            // Extract checksum
            if (unsalted.size() < 4) {
                throw std::runtime_error("Invalid encrypted file format");
            }
            
            unsigned int storedChecksum = 
                (unsalted[0] << 24) | (unsalted[1] << 16) | 
                (unsalted[2] << 8) | unsalted[3];
            
            std::vector<unsigned char> data(unsalted.begin() + 4, unsalted.end());
            
            // Verify checksum
            unsigned int calculatedChecksum = EncryptionUtils::calculateChecksum(data);
            
            if (storedChecksum != calculatedChecksum) {
                std::cout << "⚠️  Warning: Checksum mismatch! File may be corrupted or password incorrect." << std::endl;
                std::cout << "   Stored: " << std::hex << storedChecksum << std::endl;
                std::cout << "   Calculated: " << calculatedChecksum << std::dec << std::endl;
                
                std::cout << "\nContinue anyway? (y/n): ";
                char choice;
                std::cin >> choice;
                if (choice != 'y' && choice != 'Y') {
                    return false;
                }
            }
            
            // Write decrypted file
            writeFile(outputFile, data);
            
            std::cout << "✅ Decryption complete!" << std::endl;
            std::cout << "📁 Output file: " << outputFile << std::endl;
            std::cout << "📊 Decrypted size: " << data.size() << " bytes" << std::endl;
            
            return true;
        } catch (const std::exception& e) {
            std::cerr << "❌ Decryption failed: " << e.what() << std::endl;
            return false;
        }
    }
    
    void changePassword(const std::string& newPassword) {
        password = newPassword;
        key = EncryptionUtils::generateKey(password);
        std::cout << "✅ Password updated" << std::endl;
    }
};

// ============================================
// INTERACTIVE ENCRYPTOR
// ============================================

class InteractiveEncryptor {
private:
    FileEncryptor* encryptor;
    
    std::string getPassword(const std::string& prompt) {
        std::cout << prompt;
        std::string password;
        
        // Simple password input (visible)
        // In production, use hidden input
        std::getline(std::cin, password);
        
        return password;
    }
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      FILE ENCRYPTION/DECRYPTION TOOL           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Encrypt file" << std::endl;
        std::cout << "  2. Decrypt file" << std::endl;
        std::cout << "  3. Batch encrypt files" << std::endl;
        std::cout << "  4. Batch decrypt files" << std::endl;
        std::cout << "  5. Change password" << std::endl;
        std::cout << "  6. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    InteractiveEncryptor() : encryptor(nullptr) {}
    
    ~InteractiveEncryptor() {
        delete encryptor;
    }
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      FILE ENCRYPTION/DECRYPTION TOOL           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::string password = getPassword("🔑 Enter encryption password: ");
        encryptor = new FileEncryptor(password);
        
        std::cout << "✅ Encryptor initialized" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📁 Enter input file path: ";
                    std::string inputFile;
                    std::getline(std::cin, inputFile);
                    
                    std::cout << "📁 Enter output file path (default: input.enc): ";
                    std::string outputFile;
                    std::getline(std::cin, outputFile);
                    
                    if (outputFile.empty()) {
                        outputFile = inputFile + ".enc";
                    }
                    
                    encryptor->encryptFile(inputFile, outputFile);
                    break;
                }
                
                case 2: {
                    std::cout << "\n📁 Enter encrypted file path: ";
                    std::string inputFile;
                    std::getline(std::cin, inputFile);
                    
                    std::cout << "📁 Enter output file path: ";
                    std::string outputFile;
                    std::getline(std::cin, outputFile);
                    
                    encryptor->decryptFile(inputFile, outputFile);
                    break;
                }
                
                case 3: {
                    std::cout << "\n📁 Enter number of files to encrypt: ";
                    int count;
                    std::cin >> count;
                    std::cin.ignore();
                    
                    for (int i = 0; i < count; i++) {
                        std::cout << "\n[" << (i + 1) << "/" << count << "]" << std::endl;
                        std::cout << "📁 Input file: ";
                        std::string inputFile;
                        std::getline(std::cin, inputFile);
                        
                        std::string outputFile = inputFile + ".enc";
                        encryptor->encryptFile(inputFile, outputFile);
                    }
                    break;
                }
                
                case 4: {
                    std::cout << "\n📁 Enter number of files to decrypt: ";
                    int count;
                    std::cin >> count;
                    std::cin.ignore();
                    
                    for (int i = 0; i < count; i++) {
                        std::cout << "\n[" << (i + 1) << "/" << count << "]" << std::endl;
                        std::cout << "📁 Encrypted file: ";
                        std::string inputFile;
                        std::getline(std::cin, inputFile);
                        
                        std::cout << "📁 Output file: ";
                        std::string outputFile;
                        std::getline(std::cin, outputFile);
                        
                        encryptor->decryptFile(inputFile, outputFile);
                    }
                    break;
                }
                
                case 5: {
                    std::string newPassword = getPassword("\n🔑 Enter new password: ");
                    encryptor->changePassword(newPassword);
                    break;
                }
                
                case 6:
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

int main(int argc, char* argv[]) {
    if (argc > 1) {
        // Command-line mode
        std::string mode = argv[1];
        
        if (mode == "encrypt" && argc >= 4) {
            std::string password = argv[2];
            std::string inputFile = argv[3];
            std::string outputFile = (argc >= 5) ? argv[4] : (inputFile + ".enc");
            
            FileEncryptor encryptor(password);
            encryptor.encryptFile(inputFile, outputFile);
        } else if (mode == "decrypt" && argc >= 5) {
            std::string password = argv[2];
            std::string inputFile = argv[3];
            std::string outputFile = argv[4];
            
            FileEncryptor encryptor(password);
            encryptor.decryptFile(inputFile, outputFile);
        } else {
            std::cout << "Usage:" << std::endl;
            std::cout << "  Encrypt: " << argv[0] << " encrypt <password> <input> [output]" << std::endl;
            std::cout << "  Decrypt: " << argv[0] << " decrypt <password> <input> <output>" << std::endl;
        }
    } else {
        // Interactive mode
        InteractiveEncryptor encryptor;
        encryptor.run();
    }
    
    return 0;
}