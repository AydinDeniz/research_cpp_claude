// ============================================
// JSON SIGNATURE SYSTEM WITH HMAC-SHA256
// ============================================

#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <ctime>

#ifdef USE_OPENSSL
#include <openssl/hmac.h>
#include <openssl/sha.h>
#else
#include <cstdint>
#endif

// ============================================
// SIMPLE JSON PARSER/BUILDER
// ============================================

class SimpleJSON {
private:
    std::map<std::string, std::string> data;
    
public:
    void set(const std::string& key, const std::string& value) {
        data[key] = value;
    }
    
    std::string get(const std::string& key) const {
        auto it = data.find(key);
        return (it != data.end()) ? it->second : "";
    }
    
    bool has(const std::string& key) const {
        return data.find(key) != data.end();
    }
    
    std::string toString() const {
        std::ostringstream oss;
        oss << "{";
        
        bool first = true;
        for (const auto& pair : data) {
            if (!first) oss << ",";
            oss << "\"" << pair.first << "\":\"" << pair.second << "\"";
            first = false;
        }
        
        oss << "}";
        return oss.str();
    }
    
    void parse(const std::string& json) {
        data.clear();
        
        size_t pos = json.find('{');
        if (pos == std::string::npos) return;
        
        pos++;
        
        while (pos < json.length()) {
            // Skip whitespace
            while (pos < json.length() && isspace(json[pos])) pos++;
            
            if (json[pos] == '}') break;
            
            // Find key
            size_t keyStart = json.find('"', pos);
            if (keyStart == std::string::npos) break;
            keyStart++;
            
            size_t keyEnd = json.find('"', keyStart);
            if (keyEnd == std::string::npos) break;
            
            std::string key = json.substr(keyStart, keyEnd - keyStart);
            
            // Find colon
            pos = json.find(':', keyEnd);
            if (pos == std::string::npos) break;
            pos++;
            
            // Find value
            while (pos < json.length() && isspace(json[pos])) pos++;
            
            size_t valueStart = json.find('"', pos);
            if (valueStart == std::string::npos) break;
            valueStart++;
            
            size_t valueEnd = json.find('"', valueStart);
            if (valueEnd == std::string::npos) break;
            
            std::string value = json.substr(valueStart, valueEnd - valueStart);
            
            data[key] = value;
            
            pos = valueEnd + 1;
            
            // Skip comma
            while (pos < json.length() && (isspace(json[pos]) || json[pos] == ',')) pos++;
        }
    }
    
    void print() const {
        std::cout << toString() << std::endl;
    }
};

// ============================================
// HMAC-SHA256 CLASS
// ============================================

class HMACSHA256 {
public:
#ifdef USE_OPENSSL
    static std::string compute(const std::string& message, const std::string& key) {
        unsigned char hash[SHA256_DIGEST_LENGTH];
        
        HMAC(EVP_sha256(), key.c_str(), key.length(),
             (unsigned char*)message.c_str(), message.length(),
             hash, nullptr);
        
        return bytesToHex(hash, SHA256_DIGEST_LENGTH);
    }
#else
    // Simple HMAC implementation for demo (NOT cryptographically secure)
    static std::string compute(const std::string& message, const std::string& key) {
        const size_t blockSize = 64;
        std::vector<unsigned char> k(blockSize, 0);
        
        if (key.length() > blockSize) {
            // Hash the key if too long
            uint64_t hash = simpleHash(key);
            memcpy(k.data(), &hash, sizeof(hash));
        } else {
            memcpy(k.data(), key.c_str(), key.length());
        }
        
        // Compute inner and outer padding
        std::vector<unsigned char> ipad(blockSize);
        std::vector<unsigned char> opad(blockSize);
        
        for (size_t i = 0; i < blockSize; i++) {
            ipad[i] = k[i] ^ 0x36;
            opad[i] = k[i] ^ 0x5c;
        }
        
        // Inner hash
        std::string innerData(ipad.begin(), ipad.end());
        innerData += message;
        uint64_t innerHash = simpleHash(innerData);
        
        // Outer hash
        std::string outerData(opad.begin(), opad.end());
        outerData += std::string((char*)&innerHash, sizeof(innerHash));
        uint64_t outerHash = simpleHash(outerData);
        
        std::ostringstream oss;
        oss << std::hex << std::setfill('0') << std::setw(16) << outerHash;
        
        return oss.str();
    }
    
private:
    static uint64_t simpleHash(const std::string& data) {
        uint64_t hash = 0xcbf29ce484222325ULL;
        
        for (char c : data) {
            hash = (hash ^ c) * 0x100000001b3ULL;
        }
        
        return hash;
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
// JSON SIGNATURE SYSTEM
// ============================================

class JSONSignatureSystem {
private:
    std::string secretKey;
    
    std::string getCurrentTimestamp() {
        time_t now = time(nullptr);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        return std::string(buffer);
    }
    
public:
    JSONSignatureSystem(const std::string& key) : secretKey(key) {}
    
    void setKey(const std::string& key) {
        secretKey = key;
    }
    
    std::string signPayload(const SimpleJSON& payload) {
        std::string jsonStr = payload.toString();
        
        std::cout << "📝 Signing payload..." << std::endl;
        std::cout << "   Payload: " << jsonStr << std::endl;
        
        std::string signature = HMACSHA256::compute(jsonStr, secretKey);
        
        std::cout << "✅ Signature: " << signature << std::endl;
        
        return signature;
    }
    
    SimpleJSON createSignedPayload(const SimpleJSON& payload) {
        SimpleJSON signedPayload = payload;
        
        // Add timestamp
        signedPayload.set("timestamp", getCurrentTimestamp());
        
        // Compute signature
        std::string signature = signPayload(signedPayload);
        
        // Add signature
        signedPayload.set("signature", signature);
        
        return signedPayload;
    }
    
    bool verifyPayload(const SimpleJSON& signedPayload) {
        std::cout << "🔍 Verifying payload..." << std::endl;
        
        if (!signedPayload.has("signature")) {
            std::cout << "❌ No signature found" << std::endl;
            return false;
        }
        
        std::string providedSignature = signedPayload.get("signature");
        
        // Create payload without signature
        SimpleJSON payloadWithoutSig = signedPayload;
        SimpleJSON temp;
        
        // Rebuild without signature
        std::string json = signedPayload.toString();
        temp.parse(json);
        
        // Manually remove signature for verification
        std::string jsonStr = signedPayload.toString();
        size_t sigPos = jsonStr.find("\"signature\":");
        if (sigPos != std::string::npos) {
            size_t sigEnd = jsonStr.find(",", sigPos);
            if (sigEnd == std::string::npos) {
                sigEnd = jsonStr.find("}", sigPos);
                jsonStr = jsonStr.substr(0, sigPos - 1) + jsonStr.substr(sigEnd);
            } else {
                jsonStr = jsonStr.substr(0, sigPos) + jsonStr.substr(sigEnd + 1);
            }
        }
        
        std::string computedSignature = HMACSHA256::compute(jsonStr, secretKey);
        
        std::cout << "   Provided:  " << providedSignature << std::endl;
        std::cout << "   Computed:  " << computedSignature << std::endl;
        
        if (providedSignature == computedSignature) {
            std::cout << "✅ Signature valid!" << std::endl;
            return true;
        } else {
            std::cout << "❌ Signature invalid!" << std::endl;
            return false;
        }
    }
    
    void demonstrateAttack(SimpleJSON& signedPayload) {
        std::cout << "\n⚠️  Demonstrating tampering attack..." << std::endl;
        
        // Tamper with data
        signedPayload.set("amount", "999999");
        
        std::cout << "🔧 Modified payload: " << signedPayload.toString() << std::endl;
        
        // Try to verify
        verifyPayload(signedPayload);
    }
};

// ============================================
// INTERACTIVE SIGNATURE SYSTEM
// ============================================

class InteractiveSignatureSystem {
private:
    JSONSignatureSystem* system;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      JSON SIGNATURE SYSTEM                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Create and sign payload" << std::endl;
        std::cout << "  2. Verify signed payload" << std::endl;
        std::cout << "  3. Demonstrate tampering attack" << std::endl;
        std::cout << "  4. Change secret key" << std::endl;
        std::cout << "  5. Run demo scenarios" << std::endl;
        std::cout << "  6. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void runDemoScenarios() {
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO 1: Valid Transaction" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        SimpleJSON transaction;
        transaction.set("type", "payment");
        transaction.set("from", "Alice");
        transaction.set("to", "Bob");
        transaction.set("amount", "100.00");
        
        std::cout << "\n📄 Original payload:" << std::endl;
        transaction.print();
        
        SimpleJSON signed = system->createSignedPayload(transaction);
        
        std::cout << "\n📄 Signed payload:" << std::endl;
        signed.print();
        
        std::cout << "\n🔍 Verification:" << std::endl;
        system->verifyPayload(signed);
        
        // Demo 2: Tampering
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO 2: Tampered Transaction" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        SimpleJSON tampered = signed;
        tampered.set("amount", "999999.00");
        
        std::cout << "\n📄 Tampered payload:" << std::endl;
        tampered.print();
        
        std::cout << "\n🔍 Verification:" << std::endl;
        system->verifyPayload(tampered);
        
        // Demo 3: API Request
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO 3: API Request Signing" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        SimpleJSON apiRequest;
        apiRequest.set("method", "GET");
        apiRequest.set("endpoint", "/api/users/123");
        apiRequest.set("user_id", "alice_2024");
        
        std::cout << "\n📄 API Request:" << std::endl;
        apiRequest.print();
        
        SimpleJSON signedRequest = system->createSignedPayload(apiRequest);
        
        std::cout << "\n📄 Signed Request:" << std::endl;
        signedRequest.print();
        
        std::cout << "\n🔍 Verification:" << std::endl;
        system->verifyPayload(signedRequest);
    }
    
public:
    InteractiveSignatureSystem() : system(nullptr) {}
    
    ~InteractiveSignatureSystem() {
        delete system;
    }
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      JSON SIGNATURE SYSTEM                     ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
#ifdef USE_OPENSSL
        std::cout << "\n✅ Using OpenSSL HMAC-SHA256" << std::endl;
#else
        std::cout << "\n⚠️  Using demo HMAC (compile with -DUSE_OPENSSL for real HMAC-SHA256)" << std::endl;
#endif
        
        std::cout << "\n🔑 Enter secret key: ";
        std::string key;
        std::getline(std::cin, key);
        
        system = new JSONSignatureSystem(key);
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    SimpleJSON payload;
                    
                    std::cout << "\n📝 Enter key-value pairs (empty key to finish):" << std::endl;
                    
                    while (true) {
                        std::cout << "Key: ";
                        std::string key;
                        std::getline(std::cin, key);
                        
                        if (key.empty()) break;
                        
                        std::cout << "Value: ";
                        std::string value;
                        std::getline(std::cin, value);
                        
                        payload.set(key, value);
                    }
                    
                    SimpleJSON signed = system->createSignedPayload(payload);
                    
                    std::cout << "\n📄 Signed payload:" << std::endl;
                    signed.print();
                    break;
                }
                
                case 2: {
                    std::cout << "\n📝 Enter JSON payload to verify: ";
                    std::string json;
                    std::getline(std::cin, json);
                    
                    SimpleJSON payload;
                    payload.parse(json);
                    
                    system->verifyPayload(payload);
                    break;
                }
                
                case 3: {
                    SimpleJSON payload;
                    payload.set("user", "alice");
                    payload.set("action", "transfer");
                    payload.set("amount", "100");
                    
                    SimpleJSON signed = system->createSignedPayload(payload);
                    
                    std::cout << "\n📄 Original signed payload:" << std::endl;
                    signed.print();
                    
                    system->demonstrateAttack(signed);
                    break;
                }
                
                case 4: {
                    std::cout << "\n🔑 Enter new secret key: ";
                    std::string newKey;
                    std::getline(std::cin, newKey);
                    
                    system->setKey(newKey);
                    std::cout << "✅ Secret key updated" << std::endl;
                    break;
                }
                
                case 5:
                    runDemoScenarios();
                    break;
                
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

int main() {
    InteractiveSignatureSystem system;
    system.run();
    
    return 0;
}