// ============================================
// USER REGISTRATION AND LOGIN SYSTEM
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <algorithm>

#ifdef _WIN32
    #include <conio.h>
#else
    #include <termios.h>
    #include <unistd.h>
#endif

// ============================================
// UTILITY FUNCTIONS
// ============================================

class SecurityUtils {
public:
    // Simple hash function (for demonstration)
    static std::string hashPassword(const std::string& password, const std::string& salt) {
        unsigned long hash = 5381;
        std::string combined = password + salt;
        
        for (char c : combined) {
            hash = ((hash << 5) + hash) + c;
        }
        
        std::ostringstream oss;
        oss << std::hex << hash;
        return oss.str();
    }
    
    // Generate random salt
    static std::string generateSalt() {
        const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
        std::string salt;
        
        srand(time(nullptr));
        for (int i = 0; i < 16; i++) {
            salt += charset[rand() % (sizeof(charset) - 1)];
        }
        
        return salt;
    }
    
    // Get password input without echo
    static std::string getPasswordInput(const std::string& prompt) {
        std::cout << prompt;
        std::string password;
        
#ifdef _WIN32
        char ch;
        while ((ch = _getch()) != '\r') {
            if (ch == '\b') {
                if (!password.empty()) {
                    password.pop_back();
                    std::cout << "\b \b";
                }
            } else if (ch >= 32 && ch <= 126) {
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
    static bool isStrongPassword(const std::string& password, std::vector<std::string>& errors) {
        errors.clear();
        bool isStrong = true;
        
        if (password.length() < 8) {
            errors.push_back("Password must be at least 8 characters");
            isStrong = false;
        }
        
        bool hasUpper = false, hasLower = false, hasDigit = false, hasSpecial = false;
        
        for (char c : password) {
            if (isupper(c)) hasUpper = true;
            if (islower(c)) hasLower = true;
            if (isdigit(c)) hasDigit = true;
            if (!isalnum(c)) hasSpecial = true;
        }
        
        if (!hasUpper) {
            errors.push_back("Password must contain at least one uppercase letter");
            isStrong = false;
        }
        if (!hasLower) {
            errors.push_back("Password must contain at least one lowercase letter");
            isStrong = false;
        }
        if (!hasDigit) {
            errors.push_back("Password must contain at least one digit");
            isStrong = false;
        }
        if (!hasSpecial) {
            errors.push_back("Password must contain at least one special character");
            isStrong = false;
        }
        
        return isStrong;
    }
    
    // Validate username
    static bool isValidUsername(const std::string& username, std::vector<std::string>& errors) {
        errors.clear();
        bool isValid = true;
        
        if (username.length() < 3) {
            errors.push_back("Username must be at least 3 characters");
            isValid = false;
        }
        
        if (username.length() > 20) {
            errors.push_back("Username must be at most 20 characters");
            isValid = false;
        }
        
        for (char c : username) {
            if (!isalnum(c) && c != '_' && c != '-') {
                errors.push_back("Username can only contain letters, numbers, underscore, and hyphen");
                isValid = false;
                break;
            }
        }
        
        return isValid;
    }
};

// ============================================
// USER STRUCTURE
// ============================================

struct User {
    std::string username;
    std::string passwordHash;
    std::string salt;
    std::string email;
    std::string fullName;
    std::string registrationDate;
    std::string lastLogin;
    int loginAttempts;
    bool isLocked;
    
    User() : loginAttempts(0), isLocked(false) {}
    
    std::string serialize() const {
        std::ostringstream oss;
        oss << username << "|"
            << passwordHash << "|"
            << salt << "|"
            << email << "|"
            << fullName << "|"
            << registrationDate << "|"
            << lastLogin << "|"
            << loginAttempts << "|"
            << (isLocked ? "1" : "0");
        return oss.str();
    }
    
    static User deserialize(const std::string& data) {
        User user;
        std::istringstream iss(data);
        std::string field;
        
        std::getline(iss, user.username, '|');
        std::getline(iss, user.passwordHash, '|');
        std::getline(iss, user.salt, '|');
        std::getline(iss, user.email, '|');
        std::getline(iss, user.fullName, '|');
        std::getline(iss, user.registrationDate, '|');
        std::getline(iss, user.lastLogin, '|');
        
        std::getline(iss, field, '|');
        user.loginAttempts = std::stoi(field);
        
        std::getline(iss, field, '|');
        user.isLocked = (field == "1");
        
        return user;
    }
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
    
    bool loadUsers() {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cout << "📝 Creating new user database..." << std::endl;
            return false;
        }
        
        std::string line;
        // Skip header
        std::getline(file, line);
        
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') continue;
            
            User user = User::deserialize(line);
            users[user.username] = user;
        }
        
        file.close();
        std::cout << "✅ Loaded " << users.size() << " user(s)" << std::endl;
        return true;
    }
    
    bool saveUsers() {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Failed to save user database" << std::endl;
            return false;
        }
        
        file << "# User Database File - DO NOT EDIT MANUALLY" << std::endl;
        file << "# Format: username|passwordHash|salt|email|fullName|regDate|lastLogin|attempts|locked" << std::endl;
        
        for (const auto& pair : users) {
            file << pair.second.serialize() << std::endl;
        }
        
        file.close();
        return true;
    }
    
    bool registerUser(const User& user) {
        if (users.find(user.username) != users.end()) {
            std::cout << "❌ Username already exists" << std::endl;
            return false;
        }
        
        users[user.username] = user;
        saveUsers();
        
        std::cout << "✅ User registered successfully!" << std::endl;
        return true;
    }
    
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
        
        std::string passwordHash = SecurityUtils::hashPassword(password, user.salt);
        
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
        
        return true;
    }
    
    User* getUser(const std::string& username) {
        auto it = users.find(username);
        return (it != users.end()) ? &it->second : nullptr;
    }
    
    bool changePassword(const std::string& username, const std::string& oldPassword, 
                       const std::string& newPassword) {
        auto it = users.find(username);
        
        if (it == users.end()) {
            return false;
        }
        
        User& user = it->second;
        
        std::string oldHash = SecurityUtils::hashPassword(oldPassword, user.salt);
        if (user.passwordHash != oldHash) {
            std::cout << "❌ Incorrect old password" << std::endl;
            return false;
        }
        
        std::vector<std::string> errors;
        if (!SecurityUtils::isStrongPassword(newPassword, errors)) {
            std::cout << "❌ New password does not meet requirements:" << std::endl;
            for (const auto& error : errors) {
                std::cout << "  • " << error << std::endl;
            }
            return false;
        }
        
        user.salt = SecurityUtils::generateSalt();
        user.passwordHash = SecurityUtils::hashPassword(newPassword, user.salt);
        saveUsers();
        
        std::cout << "✅ Password changed successfully!" << std::endl;
        return true;
    }
    
    void displayUserInfo(const std::string& username) {
        User* user = getUser(username);
        
        if (!user) {
            std::cout << "❌ User not found" << std::endl;
            return;
        }
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║            USER PROFILE                        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "👤 Username: " << user->username << std::endl;
        std::cout << "📛 Full Name: " << user->fullName << std::endl;
        std::cout << "📧 Email: " << user->email << std::endl;
        std::cout << "📅 Registered: " << user->registrationDate << std::endl;
        std::cout << "🕒 Last Login: " << user->lastLogin << std::endl;
        std::cout << "🔒 Status: " << (user->isLocked ? "Locked" : "Active") << std::endl;
        std::cout << std::endl;
    }
    
    void listAllUsers() {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    ALL USERS                                   ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (users.empty()) {
            std::cout << "No users registered." << std::endl;
            return;
        }
        
        std::cout << std::left << std::setw(20) << "Username"
                  << std::setw(30) << "Full Name"
                  << std::setw(20) << "Last Login" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        
        for (const auto& pair : users) {
            const User& user = pair.second;
            std::cout << std::left << std::setw(20) << user.username
                      << std::setw(30) << user.fullName
                      << std::setw(20) << user.lastLogin << std::endl;
        }
        
        std::cout << std::string(70, '─') << std::endl;
        std::cout << "Total users: " << users.size() << std::endl;
    }
};

// ============================================
// AUTHENTICATION SYSTEM
// ============================================

class AuthenticationSystem {
private:
    UserDatabase database;
    std::string currentUser;
    bool isLoggedIn;
    
    void printMainMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║     USER REGISTRATION & LOGIN SYSTEM           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Register new account" << std::endl;
        std::cout << "  2. Login" << std::endl;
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
        std::cout << "  3. Update profile" << std::endl;
        std::cout << "  4. Logout" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
    void handleRegistration() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              NEW USER REGISTRATION             ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        User newUser;
        std::vector<std::string> errors;
        
        // Username
        do {
            std::cout << "👤 Username: ";
            std::getline(std::cin, newUser.username);
            
            if (!SecurityUtils::isValidUsername(newUser.username, errors)) {
                for (const auto& error : errors) {
                    std::cout << "  ❌ " << error << std::endl;
                }
            }
        } while (!errors.empty());
        
        // Full name
        std::cout << "📛 Full Name: ";
        std::getline(std::cin, newUser.fullName);
        
        // Email
        std::cout << "📧 Email: ";
        std::getline(std::cin, newUser.email);
        
        // Password
        std::string password, confirmPassword;
        do {
            password = SecurityUtils::getPasswordInput("🔑 Password: ");
            
            if (!SecurityUtils::isStrongPassword(password, errors)) {
                std::cout << "\n❌ Password does not meet requirements:" << std::endl;
                for (const auto& error : errors) {
                    std::cout << "  • " << error << std::endl;
                }
                std::cout << std::endl;
            }
        } while (!errors.empty());
        
        confirmPassword = SecurityUtils::getPasswordInput("🔑 Confirm Password: ");
        
        if (password != confirmPassword) {
            std::cout << "\n❌ Passwords do not match" << std::endl;
            return;
        }
        
        // Create user
        newUser.salt = SecurityUtils::generateSalt();
        newUser.passwordHash = SecurityUtils::hashPassword(password, newUser.salt);
        newUser.registrationDate = getCurrentDateTime();
        newUser.lastLogin = "Never";
        newUser.loginAttempts = 0;
        newUser.isLocked = false;
        
        database.registerUser(newUser);
    }
    
    void handleLogin() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    LOGIN                       ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::string username, password;
        
        std::cout << "👤 Username: ";
        std::getline(std::cin, username);
        
        password = SecurityUtils::getPasswordInput("🔑 Password: ");
        
        if (database.authenticateUser(username, password)) {
            currentUser = username;
            isLoggedIn = true;
            
            std::cout << "\n✅ Login successful!" << std::endl;
            std::cout << "🎉 Welcome back, " << currentUser << "!" << std::endl;
            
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
                        std::string oldPass = SecurityUtils::getPasswordInput("\n🔑 Old Password: ");
                        std::string newPass = SecurityUtils::getPasswordInput("🔑 New Password: ");
                        std::string confirmPass = SecurityUtils::getPasswordInput("🔑 Confirm New Password: ");
                        
                        if (newPass != confirmPass) {
                            std::cout << "\n❌ Passwords don't match" << std::endl;
                        } else {
                            database.changePassword(currentUser, oldPass, newPass);
                        }
                        break;
                    }
                    
                    case 3:
                        std::cout << "\n⚠️  Profile update feature coming soon!" << std::endl;
                        break;
                    
                    case 4:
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
    
    std::string getCurrentDateTime() {
        time_t now = time(0);
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", localtime(&now));
        return std::string(buffer);
    }
    
public:
    AuthenticationSystem(const std::string& dbFile) 
        : database(dbFile), isLoggedIn(false) {}
    
    void run() {
        while (true) {
            printMainMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1:
                    handleRegistration();
                    break;
                
                case 2:
                    handleLogin();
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
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   USER REGISTRATION & LOGIN SYSTEM             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    AuthenticationSystem system("users.txt");
    system.run();
    
    return 0;
}