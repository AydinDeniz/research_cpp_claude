// ============================================
// SECURE LOGIN SYSTEM - COMMAND LINE UTILITY
// ============================================

#include <iostream>
#include <string>
#include <map>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <vector>
#include <algorithm>

#ifdef _WIN32
    #include <conio.h>
    #include <windows.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

// Simple hash function (for demonstration - use proper hashing in production)
class SimpleHash {
public:
    static std::string hash(const std::string& input) {
        unsigned long hash = 5381;
        for (char c : input) {
            hash = ((hash << 5) + hash) + c;
        }
        
        std::ostringstream oss;
        oss << std::hex << std::setfill('0') << std::setw(16) << hash;
        return oss.str();
    }
};

// Cross-platform password input (hidden)
class SecureInput {
public:
    static std::string getPassword(const std::string& prompt) {
        std::cout << prompt;
        std::string password;
        
#ifdef _WIN32
        char ch;
        while ((ch = _getch()) != '\r') {
            if (ch == '\b') {  // Backspace
                if (!password.empty()) {
                    password.pop_back();
                    std::cout << "\b \b";
                }
            } else if (ch >= 32 && ch <= 126) {  // Printable characters
                password += ch;
                std::cout << '*';
            }
        }
#else
        termios oldt;
        tcgetattr(STDIN_FILENO, &oldt);
        termios newt = oldt;
        newt.c_lflag &= ~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);
        
        std::getline(std::cin, password);
        
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
        
        std::cout << std::endl;
        return password;
    }
};

// User structure
struct User {
    std::string username;
    std::string passwordHash;
    std::string fullName;
    std::string email;
    std::string role;
    std::time_t lastLogin;
    int loginAttempts;
    bool isLocked;
    
    User() : lastLogin(0), loginAttempts(0), isLocked(false) {}
};

// User database manager
class UserDatabase {
private:
    std::map<std::string, User> users;
    std::string filename;
    const int MAX_LOGIN_ATTEMPTS = 3;
    
    std::string getCurrentTimestamp() {
        std::time_t now = std::time(nullptr);
        char buffer[80];
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
        return std::string(buffer);
    }
    
public:
    UserDatabase(const std::string& file = "users.dat") : filename(file) {
        loadUsers();
    }
    
    ~UserDatabase() {
        saveUsers();
    }
    
    void loadUsers() {
        std::ifstream file(filename);
        if (!file.is_open()) {
            // Create default admin user if file doesn't exist
            createDefaultUsers();
            return;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            std::istringstream iss(line);
            User user;
            
            std::getline(iss, user.username, '|');
            std::getline(iss, user.passwordHash, '|');
            std::getline(iss, user.fullName, '|');
            std::getline(iss, user.email, '|');
            std::getline(iss, user.role, '|');
            
            std::string lastLoginStr, attemptsStr, lockedStr;
            std::getline(iss, lastLoginStr, '|');
            std::getline(iss, attemptsStr, '|');
            std::getline(iss, lockedStr, '|');
            
            user.lastLogin = std::stol(lastLoginStr);
            user.loginAttempts = std::stoi(attemptsStr);
            user.isLocked = (lockedStr == "1");
            
            users[user.username] = user;
        }
        
        file.close();
    }
    
    void saveUsers() {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Could not save user database" << std::endl;
            return;
        }
        
        for (const auto& pair : users) {
            const User& user = pair.second;
            file << user.username << "|"
                 << user.passwordHash << "|"
                 << user.fullName << "|"
                 << user.email << "|"
                 << user.role << "|"
                 << user.lastLogin << "|"
                 << user.loginAttempts << "|"
                 << (user.isLocked ? "1" : "0") << "\n";
        }
        
        file.close();
    }
    
    void createDefaultUsers() {
        // Admin user
        User admin;
        admin.username = "admin";
        admin.passwordHash = SimpleHash::hash("admin123");
        admin.fullName = "System Administrator";
        admin.email = "admin@example.com";
        admin.role = "Administrator";
        users[admin.username] = admin;
        
        // Regular user
        User user;
        user.username = "john";
        user.passwordHash = SimpleHash::hash("password123");
        user.fullName = "John Doe";
        user.email = "john@example.com";
        user.role = "User";
        users[user.username] = user;
        
        saveUsers();
        
        std::cout << "Default users created:" << std::endl;
        std::cout << "  Username: admin, Password: admin123" << std::endl;
        std::cout << "  Username: john, Password: password123" << std::endl;
    }
    
    bool userExists(const std::string& username) {
        return users.find(username) != users.end();
    }
    
    bool validateCredentials(const std::string& username, const std::string& password) {
        if (!userExists(username)) {
            return false;
        }
        
        User& user = users[username];
        
        if (user.isLocked) {
            std::cout << "\n⚠️  Account is locked due to too many failed login attempts." << std::endl;
            std::cout << "Please contact the administrator." << std::endl;
            return false;
        }
        
        std::string hashedPassword = SimpleHash::hash(password);
        
        if (user.passwordHash == hashedPassword) {
            // Successful login
            user.loginAttempts = 0;
            user.lastLogin = std::time(nullptr);
            saveUsers();
            return true;
        } else {
            // Failed login
            user.loginAttempts++;
            
            if (user.loginAttempts >= MAX_LOGIN_ATTEMPTS) {
                user.isLocked = true;
                std::cout << "\n⚠️  Account locked after " << MAX_LOGIN_ATTEMPTS 
                          << " failed attempts!" << std::endl;
            } else {
                std::cout << "\n❌ Invalid credentials. Attempts remaining: " 
                          << (MAX_LOGIN_ATTEMPTS - user.loginAttempts) << std::endl;
            }
            
            saveUsers();
            return false;
        }
    }
    
    User getUser(const std::string& username) {
        return users[username];
    }
    
    bool registerUser(const User& user) {
        if (userExists(user.username)) {
            return false;
        }
        users[user.username] = user;
        saveUsers();
        return true;
    }
    
    void unlockUser(const std::string& username) {
        if (userExists(username)) {
            users[username].isLocked = false;
            users[username].loginAttempts = 0;
            saveUsers();
        }
    }
    
    void listUsers() {
        std::cout << "\n=== Registered Users ===" << std::endl;
        std::cout << std::left << std::setw(15) << "Username" 
                  << std::setw(25) << "Full Name" 
                  << std::setw(20) << "Email"
                  << std::setw(15) << "Role"
                  << "Status" << std::endl;
        std::cout << std::string(90, '-') << std::endl;
        
        for (const auto& pair : users) {
            const User& user = pair.second;
            std::cout << std::left << std::setw(15) << user.username
                      << std::setw(25) << user.fullName
                      << std::setw(20) << user.email
                      << std::setw(15) << user.role
                      << (user.isLocked ? "🔒 Locked" : "✅ Active") << std::endl;
        }
    }
};

// Password strength validator
class PasswordValidator {
public:
    static bool isStrong(const std::string& password, std::vector<std::string>& issues) {
        issues.clear();
        bool isValid = true;
        
        if (password.length() < 8) {
            issues.push_back("Password must be at least 8 characters long");
            isValid = false;
        }
        
        bool hasUpper = false, hasLower = false, hasDigit = false, hasSpecial = false;
        
        for (char c : password) {
            if (std::isupper(c)) hasUpper = true;
            if (std::islower(c)) hasLower = true;
            if (std::isdigit(c)) hasDigit = true;
            if (!std::isalnum(c)) hasSpecial = true;
        }
        
        if (!hasUpper) {
            issues.push_back("Password must contain at least one uppercase letter");
            isValid = false;
        }
        if (!hasLower) {
            issues.push_back("Password must contain at least one lowercase letter");
            isValid = false;
        }
        if (!hasDigit) {
            issues.push_back("Password must contain at least one digit");
            isValid = false;
        }
        if (!hasSpecial) {
            issues.push_back("Password must contain at least one special character");
            isValid = false;
        }
        
        return isValid;
    }
};

// Main login system
class LoginSystem {
private:
    UserDatabase db;
    
    void clearScreen() {
#ifdef _WIN32
        system("cls");
#else
        system("clear");
#endif
    }
    
    void printBanner() {
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║     SECURE LOGIN SYSTEM v1.0           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        std::cout << std::endl;
    }
    
    void printWelcomeMessage(const User& user) {
        clearScreen();
        
        std::cout << "\n";
        std::cout << "╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║          LOGIN SUCCESSFUL! ✅          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << "👤 Welcome back, " << user.fullName << "!" << std::endl;
        std::cout << "\n";
        std::cout << "📧 Email: " << user.email << std::endl;
        std::cout << "🎭 Role: " << user.role << std::endl;
        
        if (user.lastLogin > 0) {
            char buffer[80];
            std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", 
                         std::localtime(&user.lastLogin));
            std::cout << "🕒 Last login: " << buffer << std::endl;
        }
        
        std::cout << "\n";
        std::cout << "════════════════════════════════════════" << std::endl;
        std::cout << "\n";
    }
    
    bool login() {
        std::string username, password;
        
        std::cout << "👤 Username: ";
        std::getline(std::cin, username);
        
        if (username.empty()) {
            std::cout << "❌ Username cannot be empty!" << std::endl;
            return false;
        }
        
        password = SecureInput::getPassword("🔒 Password: ");
        
        if (password.empty()) {
            std::cout << "❌ Password cannot be empty!" << std::endl;
            return false;
        }
        
        std::cout << "\n🔄 Authenticating..." << std::endl;
        
        if (db.validateCredentials(username, password)) {
            User user = db.getUser(username);
            printWelcomeMessage(user);
            return true;
        }
        
        return false;
    }
    
    void registerNewUser() {
        clearScreen();
        printBanner();
        
        std::cout << "=== User Registration ===" << std::endl;
        std::cout << std::endl;
        
        User newUser;
        
        std::cout << "Username: ";
        std::getline(std::cin, newUser.username);
        
        if (db.userExists(newUser.username)) {
            std::cout << "❌ Username already exists!" << std::endl;
            return;
        }
        
        std::cout << "Full Name: ";
        std::getline(std::cin, newUser.fullName);
        
        std::cout << "Email: ";
        std::getline(std::cin, newUser.email);
        
        std::string password, confirmPassword;
        bool passwordValid = false;
        
        while (!passwordValid) {
            password = SecureInput::getPassword("Password: ");
            confirmPassword = SecureInput::getPassword("Confirm Password: ");
            
            if (password != confirmPassword) {
                std::cout << "❌ Passwords do not match!" << std::endl;
                continue;
            }
            
            std::vector<std::string> issues;
            if (!PasswordValidator::isStrong(password, issues)) {
                std::cout << "\n❌ Password is not strong enough:" << std::endl;
                for (const auto& issue : issues) {
                    std::cout << "  - " << issue << std::endl;
                }
                std::cout << std::endl;
                continue;
            }
            
            passwordValid = true;
        }
        
        newUser.passwordHash = SimpleHash::hash(password);
        newUser.role = "User";
        
        if (db.registerUser(newUser)) {
            std::cout << "\n✅ Registration successful!" << std::endl;
            std::cout << "You can now log in with your credentials." << std::endl;
        } else {
            std::cout << "\n❌ Registration failed!" << std::endl;
        }
    }
    
public:
    void run() {
        clearScreen();
        
        while (true) {
            printBanner();
            
            std::cout << "1. Login" << std::endl;
            std::cout << "2. Register New User" << std::endl;
            std::cout << "3. List Users (Admin)" << std::endl;
            std::cout << "4. Exit" << std::endl;
            std::cout << "\nChoice: ";
            
            std::string choice;
            std::getline(std::cin, choice);
            
            if (choice == "1") {
                clearScreen();
                printBanner();
                std::cout << "=== Login ===" << std::endl;
                std::cout << std::endl;
                
                if (login()) {
                    std::cout << "\nPress Enter to continue...";
                    std::cin.get();
                }
                
                clearScreen();
            } else if (choice == "2") {
                registerNewUser();
                std::cout << "\nPress Enter to continue...";
                std::cin.get();
                clearScreen();
            } else if (choice == "3") {
                clearScreen();
                printBanner();
                db.listUsers();
                std::cout << "\nPress Enter to continue...";
                std::cin.get();
                clearScreen();
            } else if (choice == "4") {
                std::cout << "\n👋 Goodbye!" << std::endl;
                break;
            } else {
                std::cout << "\n❌ Invalid choice!" << std::endl;
                std::cout << "Press Enter to continue...";
                std::cin.get();
                clearScreen();
            }
        }
    }
};

int main() {
    LoginSystem system;
    system.run();
    
    return 0;
}