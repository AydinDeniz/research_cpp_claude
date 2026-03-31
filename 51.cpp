// ============================================
// RSA ENCRYPTION WITH OPENSSL
// ============================================

#include <iostream>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iomanip>

#ifdef USE_OPENSSL
#include <openssl/rsa.h>
#include <openssl/pem.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/bn.h>
#endif

// ============================================
// RSA CRYPTO CLASS (OpenSSL Version)
// ============================================

#ifdef USE_OPENSSL

class RSACrypto {
private:
    EVP_PKEY* keyPair;
    
    std::string getOpenSSLError() {
        char buffer[256];
        ERR_error_string_n(ERR_get_error(), buffer, sizeof(buffer));
        return std::string(buffer);
    }
    
    std::string base64Encode(const unsigned char* data, size_t length) {
        BIO* bio = BIO_new(BIO_s_mem());
        BIO* b64 = BIO_new(BIO_f_base64());
        bio = BIO_push(b64, bio);
        
        BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
        BIO_write(bio, data, length);
        BIO_flush(bio);
        
        BUF_MEM* bufferPtr;
        BIO_get_mem_ptr(bio, &bufferPtr);
        
        std::string result(bufferPtr->data, bufferPtr->length);
        
        BIO_free_all(bio);
        
        return result;
    }
    
    std::vector<unsigned char> base64Decode(const std::string& encoded) {
        BIO* bio = BIO_new_mem_buf(encoded.c_str(), encoded.length());
        BIO* b64 = BIO_new(BIO_f_base64());
        bio = BIO_push(b64, bio);
        
        BIO_set_flags(bio, BIO_FLAGS_BASE64_NO_NL);
        
        std::vector<unsigned char> result(encoded.length());
        int decodedLength = BIO_read(bio, result.data(), encoded.length());
        
        BIO_free_all(bio);
        
        result.resize(decodedLength);
        return result;
    }
    
public:
    RSACrypto() : keyPair(nullptr) {
        OpenSSL_add_all_algorithms();
        ERR_load_crypto_strings();
    }
    
    ~RSACrypto() {
        if (keyPair) {
            EVP_PKEY_free(keyPair);
        }
        EVP_cleanup();
        ERR_free_strings();
    }
    
    bool generateKeyPair(int keySize = 2048) {
        std::cout << "🔧 Generating RSA key pair (" << keySize << " bits)..." << std::endl;
        
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, NULL);
        
        if (!ctx) {
            std::cerr << "❌ Failed to create context: " << getOpenSSLError() << std::endl;
            return false;
        }
        
        if (EVP_PKEY_keygen_init(ctx) <= 0) {
            std::cerr << "❌ Failed to initialize keygen: " << getOpenSSLError() << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return false;
        }
        
        if (EVP_PKEY_CTX_set_rsa_keygen_bits(ctx, keySize) <= 0) {
            std::cerr << "❌ Failed to set key size: " << getOpenSSLError() << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return false;
        }
        
        if (EVP_PKEY_keygen(ctx, &keyPair) <= 0) {
            std::cerr << "❌ Failed to generate key: " << getOpenSSLError() << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return false;
        }
        
        EVP_PKEY_CTX_free(ctx);
        
        std::cout << "✅ RSA key pair generated successfully!" << std::endl;
        return true;
    }
    
    bool savePublicKey(const std::string& filename) {
        if (!keyPair) {
            std::cerr << "❌ No key pair generated" << std::endl;
            return false;
        }
        
        FILE* file = fopen(filename.c_str(), "wb");
        if (!file) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        if (!PEM_write_PUBKEY(file, keyPair)) {
            std::cerr << "❌ Failed to write public key: " << getOpenSSLError() << std::endl;
            fclose(file);
            return false;
        }
        
        fclose(file);
        std::cout << "✅ Public key saved to: " << filename << std::endl;
        return true;
    }
    
    bool savePrivateKey(const std::string& filename, const std::string& password = "") {
        if (!keyPair) {
            std::cerr << "❌ No key pair generated" << std::endl;
            return false;
        }
        
        FILE* file = fopen(filename.c_str(), "wb");
        if (!file) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        const EVP_CIPHER* cipher = password.empty() ? NULL : EVP_aes_256_cbc();
        
        if (!PEM_write_PrivateKey(file, keyPair, cipher, 
                                   (unsigned char*)password.c_str(), password.length(), 
                                   NULL, NULL)) {
            std::cerr << "❌ Failed to write private key: " << getOpenSSLError() << std::endl;
            fclose(file);
            return false;
        }
        
        fclose(file);
        std::cout << "✅ Private key saved to: " << filename << std::endl;
        return true;
    }
    
    bool loadPublicKey(const std::string& filename) {
        FILE* file = fopen(filename.c_str(), "rb");
        if (!file) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        keyPair = PEM_read_PUBKEY(file, NULL, NULL, NULL);
        fclose(file);
        
        if (!keyPair) {
            std::cerr << "❌ Failed to read public key: " << getOpenSSLError() << std::endl;
            return false;
        }
        
        std::cout << "✅ Public key loaded from: " << filename << std::endl;
        return true;
    }
    
    bool loadPrivateKey(const std::string& filename, const std::string& password = "") {
        FILE* file = fopen(filename.c_str(), "rb");
        if (!file) {
            std::cerr << "❌ Failed to open file: " << filename << std::endl;
            return false;
        }
        
        keyPair = PEM_read_PrivateKey(file, NULL, NULL, (void*)password.c_str());
        fclose(file);
        
        if (!keyPair) {
            std::cerr << "❌ Failed to read private key: " << getOpenSSLError() << std::endl;
            return false;
        }
        
        std::cout << "✅ Private key loaded from: " << filename << std::endl;
        return true;
    }
    
    std::string encrypt(const std::string& plaintext) {
        if (!keyPair) {
            std::cerr << "❌ No key loaded" << std::endl;
            return "";
        }
        
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(keyPair, NULL);
        
        if (!ctx) {
            std::cerr << "❌ Failed to create context" << std::endl;
            return "";
        }
        
        if (EVP_PKEY_encrypt_init(ctx) <= 0) {
            std::cerr << "❌ Failed to initialize encryption" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        if (EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) <= 0) {
            std::cerr << "❌ Failed to set padding" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        size_t outlen;
        if (EVP_PKEY_encrypt(ctx, NULL, &outlen, 
                            (const unsigned char*)plaintext.c_str(), plaintext.length()) <= 0) {
            std::cerr << "❌ Failed to determine buffer length" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        std::vector<unsigned char> encrypted(outlen);
        
        if (EVP_PKEY_encrypt(ctx, encrypted.data(), &outlen,
                            (const unsigned char*)plaintext.c_str(), plaintext.length()) <= 0) {
            std::cerr << "❌ Encryption failed: " << getOpenSSLError() << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        EVP_PKEY_CTX_free(ctx);
        
        std::cout << "✅ Encryption successful (" << outlen << " bytes)" << std::endl;
        return base64Encode(encrypted.data(), outlen);
    }
    
    std::string decrypt(const std::string& ciphertext) {
        if (!keyPair) {
            std::cerr << "❌ No key loaded" << std::endl;
            return "";
        }
        
        std::vector<unsigned char> encrypted = base64Decode(ciphertext);
        
        EVP_PKEY_CTX* ctx = EVP_PKEY_CTX_new(keyPair, NULL);
        
        if (!ctx) {
            std::cerr << "❌ Failed to create context" << std::endl;
            return "";
        }
        
        if (EVP_PKEY_decrypt_init(ctx) <= 0) {
            std::cerr << "❌ Failed to initialize decryption" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        if (EVP_PKEY_CTX_set_rsa_padding(ctx, RSA_PKCS1_OAEP_PADDING) <= 0) {
            std::cerr << "❌ Failed to set padding" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        size_t outlen;
        if (EVP_PKEY_decrypt(ctx, NULL, &outlen, encrypted.data(), encrypted.size()) <= 0) {
            std::cerr << "❌ Failed to determine buffer length" << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        std::vector<unsigned char> decrypted(outlen);
        
        if (EVP_PKEY_decrypt(ctx, decrypted.data(), &outlen, 
                            encrypted.data(), encrypted.size()) <= 0) {
            std::cerr << "❌ Decryption failed: " << getOpenSSLError() << std::endl;
            EVP_PKEY_CTX_free(ctx);
            return "";
        }
        
        EVP_PKEY_CTX_free(ctx);
        
        std::cout << "✅ Decryption successful" << std::endl;
        return std::string((char*)decrypted.data(), outlen);
    }
    
    void printKeyInfo() {
        if (!keyPair) {
            std::cout << "❌ No key loaded" << std::endl;
            return;
        }
        
        std::cout << "\n🔑 RSA Key Information:" << std::endl;
        std::cout << std::string(60, '─') << std::endl;
        
        int keySize = EVP_PKEY_bits(keyPair);
        std::cout << "  Key size: " << keySize << " bits" << std::endl;
        std::cout << "  Key type: " << EVP_PKEY_type(EVP_PKEY_id(keyPair)) << std::endl;
        
        std::cout << std::string(60, '─') << std::endl;
    }
};

#else

// ============================================
// SIMPLE RSA IMPLEMENTATION (WITHOUT OPENSSL)
// ============================================

class RSACrypto {
public:
    RSACrypto() {
        std::cout << "⚠️  This is a simple RSA demo without OpenSSL" << std::endl;
        std::cout << "📝 For production use, compile with -DUSE_OPENSSL and link OpenSSL" << std::endl;
    }
    
    bool generateKeyPair(int keySize = 2048) {
        std::cout << "🔧 Simulating RSA key generation..." << std::endl;
        std::cout << "✅ Keys generated (demo mode)" << std::endl;
        return true;
    }
    
    bool savePublicKey(const std::string& filename) {
        std::ofstream file(filename);
        file << "-----BEGIN PUBLIC KEY-----\n";
        file << "DEMO_PUBLIC_KEY\n";
        file << "-----END PUBLIC KEY-----\n";
        file.close();
        std::cout << "✅ Demo public key saved" << std::endl;
        return true;
    }
    
    bool savePrivateKey(const std::string& filename, const std::string& password = "") {
        std::ofstream file(filename);
        file << "-----BEGIN PRIVATE KEY-----\n";
        file << "DEMO_PRIVATE_KEY\n";
        file << "-----END PRIVATE KEY-----\n";
        file.close();
        std::cout << "✅ Demo private key saved" << std::endl;
        return true;
    }
    
    bool loadPublicKey(const std::string& filename) {
        std::cout << "✅ Demo public key loaded" << std::endl;
        return true;
    }
    
    bool loadPrivateKey(const std::string& filename, const std::string& password = "") {
        std::cout << "✅ Demo private key loaded" << std::endl;
        return true;
    }
    
    std::string encrypt(const std::string& plaintext) {
        std::cout << "🔒 Encrypting (demo mode)..." << std::endl;
        return "ENCRYPTED_" + plaintext;
    }
    
    std::string decrypt(const std::string& ciphertext) {
        std::cout << "🔓 Decrypting (demo mode)..." << std::endl;
        if (ciphertext.find("ENCRYPTED_") == 0) {
            return ciphertext.substr(10);
        }
        return ciphertext;
    }
    
    void printKeyInfo() {
        std::cout << "\n🔑 Demo RSA Key (not real)" << std::endl;
    }
};

#endif

// ============================================
// INTERACTIVE RSA TOOL
// ============================================

class InteractiveRSATool {
private:
    RSACrypto rsa;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║          RSA ENCRYPTION TOOL                   ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Generate new key pair" << std::endl;
        std::cout << "  2. Load public key" << std::endl;
        std::cout << "  3. Load private key" << std::endl;
        std::cout << "  4. Encrypt message" << std::endl;
        std::cout << "  5. Decrypt message" << std::endl;
        std::cout << "  6. Encrypt file" << std::endl;
        std::cout << "  7. Decrypt file" << std::endl;
        std::cout << "  8. Show key info" << std::endl;
        std::cout << "  9. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    void run() {
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n🔧 Enter key size (1024, 2048, 4096): ";
                    int keySize;
                    std::cin >> keySize;
                    std::cin.ignore();
                    
                    rsa.generateKeyPair(keySize);
                    
                    std::cout << "\n💾 Save keys? (y/n): ";
                    char save;
                    std::cin >> save;
                    std::cin.ignore();
                    
                    if (save == 'y' || save == 'Y') {
                        rsa.savePublicKey("public_key.pem");
                        
                        std::cout << "🔒 Password protect private key? (y/n): ";
                        char protect;
                        std::cin >> protect;
                        std::cin.ignore();
                        
                        if (protect == 'y' || protect == 'Y') {
                            std::cout << "🔑 Enter password: ";
                            std::string password;
                            std::getline(std::cin, password);
                            rsa.savePrivateKey("private_key.pem", password);
                        } else {
                            rsa.savePrivateKey("private_key.pem");
                        }
                    }
                    break;
                }
                
                case 2: {
                    std::cout << "\n📁 Enter public key file: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    rsa.loadPublicKey(filename);
                    break;
                }
                
                case 3: {
                    std::cout << "\n📁 Enter private key file: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    std::cout << "🔑 Enter password (leave empty if none): ";
                    std::string password;
                    std::getline(std::cin, password);
                    
                    rsa.loadPrivateKey(filename, password);
                    break;
                }
                
                case 4: {
                    std::cout << "\n📝 Enter message to encrypt: ";
                    std::string message;
                    std::getline(std::cin, message);
                    
                    std::string encrypted = rsa.encrypt(message);
                    
                    std::cout << "\n🔒 Encrypted message:" << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    std::cout << encrypted << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    
                    std::cout << "\n💾 Save to file? (y/n): ";
                    char save;
                    std::cin >> save;
                    std::cin.ignore();
                    
                    if (save == 'y' || save == 'Y') {
                        std::ofstream file("encrypted.txt");
                        file << encrypted;
                        file.close();
                        std::cout << "✅ Saved to encrypted.txt" << std::endl;
                    }
                    break;
                }
                
                case 5: {
                    std::cout << "\n📝 Enter encrypted message: ";
                    std::string encrypted;
                    std::getline(std::cin, encrypted);
                    
                    std::string decrypted = rsa.decrypt(encrypted);
                    
                    std::cout << "\n🔓 Decrypted message:" << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    std::cout << decrypted << std::endl;
                    std::cout << std::string(60, '─') << std::endl;
                    break;
                }
                
                case 6: {
                    std::cout << "\n📁 Enter file to encrypt: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    std::ifstream file(filename);
                    if (!file.is_open()) {
                        std::cerr << "❌ Cannot open file" << std::endl;
                        break;
                    }
                    
                    std::stringstream buffer;
                    buffer << file.rdbuf();
                    file.close();
                    
                    std::string encrypted = rsa.encrypt(buffer.str());
                    
                    std::ofstream outFile(filename + ".enc");
                    outFile << encrypted;
                    outFile.close();
                    
                    std::cout << "✅ File encrypted: " << filename << ".enc" << std::endl;
                    break;
                }
                
                case 7: {
                    std::cout << "\n📁 Enter encrypted file: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    std::ifstream file(filename);
                    if (!file.is_open()) {
                        std::cerr << "❌ Cannot open file" << std::endl;
                        break;
                    }
                    
                    std::stringstream buffer;
                    buffer << file.rdbuf();
                    file.close();
                    
                    std::string decrypted = rsa.decrypt(buffer.str());
                    
                    std::cout << "📁 Output file name: ";
                    std::string outFilename;
                    std::getline(std::cin, outFilename);
                    
                    std::ofstream outFile(outFilename);
                    outFile << decrypted;
                    outFile.close();
                    
                    std::cout << "✅ File decrypted: " << outFilename << std::endl;
                    break;
                }
                
                case 8:
                    rsa.printKeyInfo();
                    break;
                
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
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          RSA ENCRYPTION TOOL                   ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
#ifdef USE_OPENSSL
    std::cout << "\n✅ Using OpenSSL for real RSA encryption" << std::endl;
#else
    std::cout << "\n⚠️  Demo mode (compile with -DUSE_OPENSSL for real encryption)" << std::endl;
    std::cout << "📝 Compilation: g++ -DUSE_OPENSSL rsa_tool.cpp -o rsa_tool -lssl -lcrypto" << std::endl;
#endif
    
    InteractiveRSATool tool;
    tool.run();
    
    return 0;
}