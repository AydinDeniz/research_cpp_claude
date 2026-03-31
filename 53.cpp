// ============================================
// SECURE PASSWORD MANAGER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <ctime>

// ============================================
// SIMPLE ENCRYPTION (XOR-based)
// For production, use proper libraries like OpenSSL
// ============================================

class SimpleCrypto {
public:
    static std::vector<unsigned char> deriveKey(const std::string& password) {
        std::vector<unsigned char> key(32);
        
        unsigned long hash = 5381;
        for (char c : password) {
            hash = ((hash << 5) + hash) + c;
        }
        
        for (size_t i = 0; i < 32; i++) {
            key[i] = (hash >> (i % 32)) ^ (i * 37);
            hash = ((hash << 5) + hash) + key[i];
        }
        
        return key;
    }
    
    static std::string encrypt(const std::string& plaintext, const std::vector<unsigned char>& key) {
        std::vector<unsigned char> encrypted;
        
        for (size_t i = 0; i < plaintext.length(); i++) {
            encrypted.push_back(plaintext[i] ^ key[i % key.size()]);
        }
        
        return base64Encode(encrypted);
    }
    
    static std::string decrypt(const std::string& ciphertext, const std::vector<unsigned char>& key) {
        std::vector<unsigned char> encrypted = base64Decode(ciphertext);
        std::string plaintext;
        
        for (size_t i = 0; i < encrypted.size(); i++) {
            plaintext += (encrypted[i] ^ key[i % key.size()]);
        }
        
        return plaintext;
    }
    
private:
    static std::string base64Encode(const std::vector<unsigned char>& data) {
        const char* base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string result;
        
        int val = 0;
        int valb = -6;
        
        for (unsigned char c : data) {
            val = (val << 8) + c;
            valb += 8;
            while (valb >= 0) {
                result.push_back(base64_chars[(val >> valb) & 0x3F]);
                valb -= 6;
            }
        }
        
        if (valb > -6) {
            result.push_back(base64_chars[((val << 8) >> (valb + 8)) & 0x3F]);
        }
        
        while (result.size() % 4) {
            result.push_back('=');
        }
        
        return result;
    }
    
    static std::vector<unsigned char> base64Decode(const std::string& encoded) {
        const char* base64_chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::vector<unsigned char> result;
        
        int val = 0;
        int valb = -8;
        
        for (char c : encoded) {
            if (c == '=') break;
            
            const char* pos = strchr(base64_chars, c);
            if (!pos) continue;
            
            val = (val << 6) + (pos - base64_chars);
            valb += 6;
            
            if (valb >= 0) {
                result.push_back((val >> valb) & 0xFF);
                valb -= 8;
            }
        }
        
        return result;
    }
};

// ============================================
// PASSWORD ENTRY
// ============================================

struct PasswordEntry {
    std::string service;
    std::string username;
    std::string password;
    std::string notes;
    std::string createdDate;
    std::string modifiedDate;
    
    PasswordEntry() {
        time_t now = time(nullptr);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        createdDate = buffer;
        modifiedDate = buffer;
    }
    
    void updateModifiedDate() {
        time_t now = time(nullptr);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        modifiedDate = buffer;
    }
    
    void print(bool showPassword = false) const {
        std::cout << "\n📋 Password Entry:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        std::cout << "  Service: " << service << std::endl;
        std::cout << "  Username: " << username << std::endl;
        
        if (showPassword) {
            std::cout << "  Password: " << password << std::endl;
        } else {
            std::cout << "  Password: " << std::string(password.length(), '*') << std::endl;
        }
        
        if (!notes.empty()) {
            std::cout << "  Notes: " << notes << std::endl;
        }
        
        std::cout << "  Created: " << createdDate << std::endl;
        std::cout << "  Modified: " << modifiedDate << std::endl;
        std::cout << std::string(60, '─') << std::endl;
    }
    
    std::string serialize(const std::vector<unsigned char>& key) const {
        std::ostringstream oss;
        
        oss << service << "|"
            << username << "|"
            << SimpleCrypto::encrypt(password, key) << "|"
            << notes << "|"
            << createdDate << "|"
            << modifiedDate;
        
        return oss.str();
    }
    
    static PasswordEntry deserialize(const std::string& data, const std::vector<unsigned char>& key) {
        PasswordEntry entry;
        std::istringstream iss(data);
        
        std::getline(iss, entry.service, '|');
        std::getline(iss, entry.username, '|');
        
        std::string encryptedPassword;
        std::getline(iss, encryptedPassword, '|');
        entry.password = SimpleCrypto::decrypt(encryptedPassword, key);
        
        std::getline(iss, entry.notes, '|');
        std::getline(iss, entry.createdDate, '|');
        std::getline(iss, entry.modifiedDate, '|');
        
        return entry;
    }
};

// ============================================
// PASSWORD MANAGER CLASS
// ============================================

class PasswordManager {
private:
    std::map<std::string, PasswordEntry> passwords;
    std::vector<unsigned char> masterKey;
    std::string vaultFile;
    bool isUnlocked;
    
    std::string getMasterPasswordHash() {
        std::ifstream file(vaultFile + ".hash");
        if (!file.is_open()) {
            return "";
        }
        
        std::string hash;
        std::getline(file, hash);
        file.close();
        
        return hash;
    }
    
    void saveMasterPasswordHash(const std::string& password) {
        std::vector<unsigned char> key = SimpleCrypto::deriveKey(password);
        std::string hash = SimpleCrypto::base64Encode(key);
        
        std::ofstream file(vaultFile + ".hash");
        file << hash;
        file.close();
    }
    
    bool verifyMasterPassword(const std::string& password) {
        std::string storedHash = getMasterPasswordHash();
        if (storedHash.empty()) {
            return false;
        }
        
        std::vector<unsigned char> key = SimpleCrypto::deriveKey(password);
        std::string hash = SimpleCrypto::base64Encode(key);
        
        return (hash == storedHash);
    }
    
public:
    PasswordManager(const std::string& vault = "password_vault.dat") 
        : vaultFile(vault), isUnlocked(false) {}
    
    bool initialize(const std::string& masterPassword) {
        std::string storedHash = getMasterPasswordHash();
        
        if (storedHash.empty()) {
            // New vault
            std::cout << "🆕 Creating new password vault..." << std::endl;
            saveMasterPasswordHash(masterPassword);
            masterKey = SimpleCrypto::deriveKey(masterPassword);
            isUnlocked = true;
            std::cout << "✅ Vault created and unlocked" << std::endl;
            return true;
        } else {
            // Existing vault
            std::cout << "🔓 Unlocking existing vault..." << std::endl;
            
            if (!verifyMasterPassword(masterPassword)) {
                std::cout << "❌ Incorrect master password" << std::endl;
                return false;
            }
            
            masterKey = SimpleCrypto::deriveKey(masterPassword);
            isUnlocked = true;
            loadVault();
            std::cout << "✅ Vault unlocked" << std::endl;
            return true;
        }
    }
    
    void lock() {
        isUnlocked = false;
        masterKey.clear();
        passwords.clear();
        std::cout << "🔒 Vault locked" << std::endl;
    }
    
    bool addPassword(const PasswordEntry& entry) {
        if (!isUnlocked) {
            std::cout << "❌ Vault is locked" << std::endl;
            return false;
        }
        
        if (passwords.find(entry.service) != passwords.end()) {
            std::cout << "⚠️  Entry already exists for: " << entry.service << std::endl;
            std::cout << "Use update instead?" << std::endl;
            return false;
        }
        
        passwords[entry.service] = entry;
        saveVault();
        
        std::cout << "✅ Password added for: " << entry.service << std::endl;
        return true;
    }
    
    bool updatePassword(const std::string& service, const PasswordEntry& entry) {
        if (!isUnlocked) {
            std::cout << "❌ Vault is locked" << std::endl;
            return false;
        }
        
        auto it = passwords.find(service);
        if (it == passwords.end()) {
            std::cout << "❌ Entry not found: " << service << std::endl;
            return false;
        }
        
        PasswordEntry updated = entry;
        updated.createdDate = it->second.createdDate;
        updated.updateModifiedDate();
        
        passwords[service] = updated;
        saveVault();
        
        std::cout << "✅ Password updated for: " << service << std::endl;
        return true;
    }
    
    PasswordEntry* getPassword(const std::string& service) {
        if (!isUnlocked) {
            std::cout << "❌ Vault is locked" << std::endl;
            return nullptr;
        }
        
        auto it = passwords.find(service);
        if (it == passwords.end()) {
            std::cout << "❌ Entry not found: " << service << std::endl;
            return nullptr;
        }
        
        return &it->second;
    }
    
    bool deletePassword(const std::string& service) {
        if (!isUnlocked) {
            std::cout << "❌ Vault is locked" << std::endl;
            return false;
        }
        
        if (passwords.erase(service) == 0) {
            std::cout << "❌ Entry not found: " << service << std::endl;
            return false;
        }
        
        saveVault();
        std::cout << "🗑️  Password deleted for: " << service << std::endl;
        return true;
    }
    
    void listPasswords() const {
        if (!isUnlocked) {
            std::cout << "❌ Vault is locked" << std::endl;
            return;
        }
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    PASSWORD VAULT                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (passwords.empty()) {
            std::cout << "No passwords stored." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(25) << "Service"
                  << std::setw(25) << "Username"
                  << std::setw(20) << "Modified" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (const auto& pair : passwords) {
            const PasswordEntry& entry = pair.second;
            std::cout << std::left << std::setw(25) << entry.service
                      << std::setw(25) << entry.username
                      << std::setw(20) << entry.modifiedDate << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "Total entries: " << passwords.size() << std::endl;
    }
    
    void saveVault() {
        if (!isUnlocked) {
            return;
        }
        
        std::ofstream file(vaultFile);
        if (!file.is_open()) {
            std::cerr << "❌ Failed to save vault" << std::endl;
            return;
        }
        
        file << "# Encrypted Password Vault" << std::endl;
        
        for (const auto& pair : passwords) {
            file << pair.second.serialize(masterKey) << std::endl;
        }
        
        file.close();
    }
    
    void loadVault() {
        std::ifstream file(vaultFile);
        if (!file.is_open()) {
            std::cout << "📝 No existing vault found" << std::endl;
            return;
        }
        
        std::string line;
        
        // Skip header
        std::getline(file, line);
        
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            try {
                PasswordEntry entry = PasswordEntry::deserialize(line, masterKey);
                passwords[entry.service] = entry;
            } catch (...) {
                std::cerr << "⚠️  Failed to decrypt entry (corrupted or wrong password)" << std::endl;
            }
        }
        
        file.close();
        std::cout << "✅ Loaded " << passwords.size() << " password(s)" << std::endl;
    }
    
    std::string generatePassword(int length = 16, bool useSpecial = true) {
        const char* lowercase = "abcdefghijklmnopqrstuvwxyz";
        const char* uppercase = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const char* digits = "0123456789";
        const char* special = "!@#$%^&*()_+-=[]{}|;:,.<>?";
        
        std::string charset = std::string(lowercase) + uppercase + digits;
        if (useSpecial) {
            charset += special;
        }
        
        std::string password;
        srand(time(nullptr) + rand());
        
        for (int i = 0; i < length; i++) {
            password += charset[rand() % charset.length()];
        }
        
        return password;
    }
};

// ============================================
// INTERACTIVE PASSWORD MANAGER
// ============================================

class InteractivePasswordManager {
private:
    PasswordManager manager;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║       SECURE PASSWORD MANAGER                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Add new password" << std::endl;
        std::cout << "  2. Get password" << std::endl;
        std::cout << "  3. Update password" << std::endl;
        std::cout << "  4. Delete password" << std::endl;
        std::cout << "  5. List all passwords" << std::endl;
        std::cout << "  6. Generate random password" << std::endl;
        std::cout << "  7. Lock vault" << std::endl;
        std::cout << "  8. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    std::string getPasswordInput(const std::string& prompt) {
        std::cout << prompt;
        std::string password;
        std::getline(std::cin, password);
        return password;
    }
    
public:
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║       SECURE PASSWORD MANAGER                  ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        std::string masterPassword = getPasswordInput("\n🔑 Enter master password: ");
        
        if (!manager.initialize(masterPassword)) {
            std::cout << "❌ Failed to initialize password manager" << std::endl;
            return;
        }
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    PasswordEntry entry;
                    
                    std::cout << "\n📝 Service name: ";
                    std::getline(std::cin, entry.service);
                    
                    std::cout << "👤 Username: ";
                    std::getline(std::cin, entry.username);
                    
                    std::cout << "🔑 Password: ";
                    std::getline(std::cin, entry.password);
                    
                    std::cout << "📄 Notes (optional): ";
                    std::getline(std::cin, entry.notes);
                    
                    manager.addPassword(entry);
                    break;
                }
                
                case 2: {
                    std::cout << "\n📝 Service name: ";
                    std::string service;
                    std::getline(std::cin, service);
                    
                    PasswordEntry* entry = manager.getPassword(service);
                    if (entry) {
                        entry->print(true);
                    }
                    break;
                }
                
                case 3: {
                    std::cout << "\n📝 Service name: ";
                    std::string service;
                    std::getline(std::cin, service);
                    
                    PasswordEntry entry;
                    entry.service = service;
                    
                    std::cout << "👤 New username: ";
                    std::getline(std::cin, entry.username);
                    
                    std::cout << "🔑 New password: ";
                    std::getline(std::cin, entry.password);
                    
                    std::cout << "📄 New notes (optional): ";
                    std::getline(std::cin, entry.notes);
                    
                    manager.updatePassword(service, entry);
                    break;
                }
                
                case 4: {
                    std::cout << "\n📝 Service name: ";
                    std::string service;
                    std::getline(std::cin, service);
                    
                    manager.deletePassword(service);
                    break;
                }
                
                case 5:
                    manager.listPasswords();
                    break;
                
                case 6: {
                    std::cout << "\n🔧 Password length (default 16): ";
                    std::string input;
                    std::getline(std::cin, input);
                    int length = input.empty() ? 16 : std::stoi(input);
                    
                    std::cout << "Include special characters? (y/n): ";
                    char special;
                    std::cin >> special;
                    std::cin.ignore();
                    
                    std::string password = manager.generatePassword(length, special == 'y' || special == 'Y');
                    
                    std::cout << "\n🔑 Generated password: " << password << std::endl;
                    break;
                }
                
                case 7:
                    manager.lock();
                    std::cout << "\n👋 Vault locked. Goodbye!" << std::endl;
                    return;
                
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
// MAIN FUNCTION
// ============================================

int main() {
    InteractivePasswordManager manager;
    manager.run();
    
    return 0;
}