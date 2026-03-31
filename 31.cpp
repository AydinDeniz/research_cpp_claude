// ============================================
// CONSOLE-BASED LOGIN SYSTEM
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <algorithm>

#ifdef _WIN32
    #include <conio.h>
    #include <windows.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

// ============================================
// UTILITY FUNCTIONS
// ============================================

class SecurityUtils {
public:
    // Simple hash function (for demonstration - use proper hashing in production)
    static std::string simpleHash(const std::string& password) {
        unsigned long hash = 5381;
        
        for (char c : password) {
            hash = ((hash << 5) + hash) + c;
        }
        
        std::ostringstream oss;
        oss << std::hex << hash;
        return oss.str();
    }
    
    // Get password input without echo
    static std::string getPasswordInput() {
        std::string password;
        
#ifdef _WIN32
        char ch;
        while ((ch = _getch()) != '\r') {
            if (ch == '\b') {
                if (!password.empty()) {
                    password.pop_back();
                    std::cout << "\b \b";
                }
            } else {
                password += ch;
                std::cout << '*';
            }
        }
        std::cout << std::endl;
#else
        struct termios oldt, newt;
        tcgetattr(STDIN_FILENO, &oldt);
        newt = oldt;
        newt.c_lflag &= ~ECHO;
        tcsetattr(STDIN_FILENO, TCSANOW, &newt);
        
        std::getline(std::cin, password);
        
        tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
        std::cout << std::endl;
#endif
        
        return password;
    }
    
    // Validate password strength
    static bool isStrongPassword(const std::string& password) {
        if (password.length() < 6) return false;
        
        bool hasUpper = false, hasLower = false, hasDigit = false;
        
        for (char c : password) {
            if (isupper(c)) hasUpper = true;
            if (islower(c)) hasLower = true;
            if (isdigit(c)) hasDigit = true;
        }
        
        return hasUpper && hasLower && hasDigit;
    }
    
    // Validate username
    static bool isValidUsername(const std::string& username) {
        if (username.length() < 3 || username.length() > 20) return false;
        
        for (char c : username) {
            if (!isalnum(c) && c != '_') return false;
        }
        
        return true;
    }
};

// ============================================
// USER STRUCTURE
// ============================================

struct User {
    std::string username;
    std::string passwordHash;
    std::string email;
    std::string registrationDate;
    std::string lastLogin;
    int loginAttempts;
    bool isLocked;
    
    User() : loginAttempts(0), isLocked(false) {}
};

// ============================================
// USER DATABASE CLASS
// ============================================

class UserDatabase {
private:
    std::string filename;
    std::map<std::string, User> users;
    
    std::string getCurrentDateTime() {
        time_t now = time(0);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        return std::string(buffer);
    }
    
public:
    UserDatabase(const std::string& file) : filename(file) {
        loadUsers();
    }
    
    ~UserDatabase() {
        saveUsers();
    }
    
    // Load users from file
    bool loadUsers() {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cout << "📝 Creating new user database..." << std::endl;
            return false;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            std::istringstream iss(line);
            User user;
            
            std::getline(iss, user.username, '|');
            std::getline(iss, user.passwordHash, '|');
            std::getline(iss, user.email, '|');
            std::getline(iss, user.registrationDate, '|');
            std::getline(iss, user.lastLogin, '|');
            
            std::string attempts, locked;
            std::getline(iss, attempts, '|');
            std::getline(iss, locked, '|');
            
            user.loginAttempts = std::stoi(attempts);
            user.isLocked = (locked == "1");
            
            users[user.username] = user;
        }
        
        file.close();
        std::cout << "✅ Loaded " << users.size() << " user(s)" << std::endl;
        return true;
    }
    
    // Save users to file
    bool saveUsers() {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to save user database" << std::endl;
            return false;
        }
        
        file << "# User Database File" << std::endl;
        file << "# Format: username|passwordHash|email|regDate|lastLogin|attempts|locked" << std::endl;
        
        for (const auto& pair : users) {
            const User& user = pair.second;
            file << user.username << "|"
                 << user.passwordHash << "|"
                 << user.email << "|"
                 << user.registrationDate << "|"
                 << user.lastLogin << "|"
                 << user.loginAttempts << "|"
                 << (user.isLocked ? "1" : "0") << std::endl;
        }
        
        file.close();
        return true;
    }
    
    // Register new user
    bool registerUser(const std::string& username, const std::string& password, 
                     const std::string& email) {
        if (users.find(username) != users.end()) {
            std::cout << "❌ Username already exists" << std::endl;
            return false;
        }
        
        if (!SecurityUtils::isValidUsername(username)) {
            std::cout << "❌ Invalid username (3-20 alphanumeric characters or underscore)" << std::endl;
            return false;
        }
        
        if (!SecurityUtils::isStrongPassword(password)) {
            std::cout << "❌ Weak password (min 6 chars, must have uppercase, lowercase, and digit)" << std::endl;
            return false;
        }
        
        User user;
        user.username = username;
        user.passwordHash = SecurityUtils::simpleHash(password);
        user.email = email;
        user.registrationDate = getCurrentDateTime();
        user.lastLogin = "Never";
        user.loginAttempts = 0;
        user.isLocked = false;
        
        users[username] = user;
        saveUsers();
        
        std::cout << "✅ User registered successfully!" << std::endl;
        return true;
    }
    
    // Authenticate user
    bool authenticateUser(const std::string& username, const std::string& password) {
        auto it = users.find(username);
        
        if (it == users.end()) {
            std::cout << "❌ User not found" << std::endl;
            return false;
        }
        
        User& user = it->second;
        
        if (user.isLocked) {
            std::cout << "🔒 Account is locked. Please contact administrator." << std::endl;
            return false;
        }
        
        std::string passwordHash = SecurityUtils::simpleHash(password);
        
        if (user.passwordHash != passwordHash) {
            user.loginAttempts++;
            
            if (user.loginAttempts >= 3) {
                user.isLocked = true;
                std::cout << "🔒 Account locked due to too many failed attempts" << std::endl;
            } else {
                std::cout << "❌ Incorrect password (Attempt " << user.loginAttempts << "/3)" << std::endl;
            }
            
            saveUsers();
            return false;
        }
        
        // Successful login
        user.loginAttempts = 0;
        user.lastLogin = getCurrentDateTime();
        saveUsers();
        
        std::cout << "✅ Login successful!" << std::endl;
        return true;
    }
    
    // Change password
    bool changePassword(const std::string& username, const std::string& oldPassword, 
                       const std::string& newPassword) {
        auto it = users.find(username);
        
        if (it == users.end()) {
            return false;
        }
        
        User& user = it->second;
        
        if (user.passwordHash != SecurityUtils::simpleHash(oldPassword)) {
            std::cout << "❌ Incorrect old password" << std::endl;
            return false;
        }
        
        if (!SecurityUtils::isStrongPassword(newPassword)) {
            std::cout << "❌ New password is too weak" << std::endl;
            return false;
        }
        
        user.passwordHash = SecurityUtils::simpleHash(newPassword);
        saveUsers();
        
        std::cout << "✅ Password changed successfully!" << std::endl;
        return true;
    }
    
    // Display user info
    void displayUserInfo(const std::string& username) {
        auto it = users.find(username);
        
        if (it == users.end()) {
            std::cout << "❌ User not found" << std::endl;
            return;
        }
        
        const User& user = it->second;
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║            USER INFORMATION                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "👤 Username: " << user.username << std::endl;
        std::cout << "📧 Email: " << user.email << std::endl;
        std::cout << "📅 Registered: " << user.registrationDate << std::endl;
        std::cout << "🕒 Last Login: " << user.lastLogin << std::endl;
        std::cout << "🔒 Status: " << (user.isLocked ? "Locked" : "Active") << std::endl;
        std::cout << std::endl;
    }
    
    // List all users (admin function)
    void listAllUsers() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║            ALL REGISTERED USERS                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (users.empty()) {
            std::cout << "No users registered." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(20) << "Username"
                  << std::setw(25) << "Email"
                  << std::setw(20) << "Last Login"
                  << "Status" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        for (const auto& pair : users) {
            const User& user = pair.second;
            std::cout << std::left << std::setw(20) << user.username
                      << std::setw(25) << user.email
                      << std::setw(20) << user.lastLogin
                      << (user.isLocked ? "🔒 Locked" : "✅ Active") << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
        std::cout << "Total users: " << users.size() << std::endl;
    }
    
    bool userExists(const std::string& username) {
        return users.find(username) != users.end();
    }
};

// ============================================
// LOGIN SYSTEM CLASS
// ============================================

class LoginSystem {
private:
    UserDatabase database;
    std::string currentUser;
    bool isLoggedIn;
    
    void clearScreen() {
#ifdef _WIN32
        system("cls");
#else
        system("clear");
#endif
    }
    
    void printHeader() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║        SECURE LOGIN SYSTEM v1.0                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    }
    
    void printMainMenu() {
        printHeader();
        std::cout << "\n";
        std::cout << "  1. Login" << std::endl;
        std::cout << "  2. Register" << std::endl;
        std::cout << "  3. List all users (Admin)" << std::endl;
        std::cout << "  4. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void printUserMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║  Welcome, " << std::left << std::setw(37) << currentUser << "║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. View profile" << std::endl;
        std::cout << "  2. Change password" << std::endl;
        std::cout << "  3. Logout" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void handleLogin() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                  LOGIN                         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::string username, password;
        
        std::cout << "👤 Username: ";
        std::getline(std::cin, username);
        
        std::cout << "🔑 Password: ";
        password = SecurityUtils::getPasswordInput();
        
        if (database.authenticateUser(username, password)) {
            currentUser = username;
            isLoggedIn = true;
            
            // User session
            while (isLoggedIn) {
                printUserMenu();
                
                int choice;
                std::cin >> choice;
                std::cin.ignore();
                
                switch (choice) {
                    case 1:
                        database.displayUserInfo(currentUser);
                        break;
                    
                    case 2: {
                        std::cout << "\n🔑 Old Password: ";
                        std::string oldPass = SecurityUtils::getPasswordInput();
                        
                        std::cout << "🔑 New Password: ";
                        std::string newPass = SecurityUtils::getPasswordInput();
                        
                        std::cout << "🔑 Confirm New Password: ";
                        std::string confirmPass = SecurityUtils::getPasswordInput();
                        
                        if (newPass != confirmPass) {
                            std::cout << "❌ Passwords don't match" << std::endl;
                        } else {
                            database.changePassword(currentUser, oldPass, newPass);
                        }
                        break;
                    }
                    
                    case 3:
                        isLoggedIn = false;
                        currentUser = "";
                        std::cout << "\n👋 Logged out successfully" << std::endl;
                        break;
                    
                    default:
                        std::cout << "❌ Invalid choice" << std::endl;
                }
            }
        }
    }
    
    void handleRegister() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              REGISTRATION                      ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::string username, password, confirmPassword, email;
        
        std::cout << "👤 Username (3-20 chars, alphanumeric): ";
        std::getline(std::cin, username);
        
        std::cout << "📧 Email: ";
        std::getline(std::cin, email);
        
        std::cout << "🔑 Password (min 6 chars, upper+lower+digit): ";
        password = SecurityUtils::getPasswordInput();
        
        std::cout << "🔑 Confirm Password: ";
        confirmPassword = SecurityUtils::getPasswordInput();
        
        if (password != confirmPassword) {
            std::cout << "❌ Passwords don't match" << std::endl;
            return;
        }
        
        database.registerUser(username, password, email);
    }
    
public:
    LoginSystem(const std::string& dbFile) 
        : database(dbFile), isLoggedIn(false) {}
    
    void run() {
        while (true) {
            printMainMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    handleLogin();
                    break;
                
                case 2:
                    handleRegister();
                    break;
                
                case 3:
                    database.listAllUsers();
                    break;
                
                case 4:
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
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║     CONSOLE-BASED LOGIN SYSTEM                 ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    LoginSystem system("users.db");
    system.run();
    
    return 0;
}