#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <fstream>
#include <sstream>
#include <chrono>
#include <thread>
#include <mutex>
#include <atomic>
#include <iomanip>
#include <algorithm>
#include <functional>
#include <ctime>
#include <random>

using namespace std::chrono;

// Session data structure
struct SessionData {
    std::string sessionId;
    std::string userId;
    std::string username;
    std::string ipAddress;
    std::string userAgent;
    
    system_clock::time_point createdAt;
    system_clock::time_point lastAccessedAt;
    system_clock::time_point expiresAt;
    
    std::map<std::string, std::string> attributes;
    
    bool isActive;
    int accessCount;
    
    SessionData() : isActive(true), accessCount(0) {
        createdAt = system_clock::now();
        lastAccessedAt = createdAt;
        expiresAt = createdAt + hours(24); // Default 24 hour expiry
    }
    
    SessionData(const std::string& sid, const std::string& uid, 
                const std::string& uname)
        : sessionId(sid), userId(uid), username(uname), 
          isActive(true), accessCount(0) {
        createdAt = system_clock::now();
        lastAccessedAt = createdAt;
        expiresAt = createdAt + hours(24);
    }
    
    bool isExpired() const {
        return system_clock::now() > expiresAt;
    }
    
    void updateAccess() {
        lastAccessedAt = system_clock::now();
        accessCount++;
    }
    
    void setAttribute(const std::string& key, const std::string& value) {
        attributes[key] = value;
    }
    
    std::string getAttribute(const std::string& key) const {
        auto it = attributes.find(key);
        return (it != attributes.end()) ? it->second : "";
    }
    
    void extendExpiry(hours duration) {
        expiresAt = system_clock::now() + duration;
    }
    
    std::string serialize() const {
        std::ostringstream oss;
        
        auto createdTime = system_clock::to_time_t(createdAt);
        auto lastAccessTime = system_clock::to_time_t(lastAccessedAt);
        auto expiryTime = system_clock::to_time_t(expiresAt);
        
        oss << sessionId << "|"
            << userId << "|"
            << username << "|"
            << ipAddress << "|"
            << userAgent << "|"
            << createdTime << "|"
            << lastAccessTime << "|"
            << expiryTime << "|"
            << isActive << "|"
            << accessCount << "|";
        
        // Serialize attributes
        oss << attributes.size() << "|";
        for (const auto& pair : attributes) {
            oss << pair.first << "=" << pair.second << ";";
        }
        
        return oss.str();
    }
    
    static SessionData deserialize(const std::string& data) {
        SessionData session;
        std::istringstream iss(data);
        std::string part;
        std::vector<std::string> parts;
        
        while (std::getline(iss, part, '|')) {
            parts.push_back(part);
        }
        
        if (parts.size() >= 11) {
            session.sessionId = parts[0];
            session.userId = parts[1];
            session.username = parts[2];
            session.ipAddress = parts[3];
            session.userAgent = parts[4];
            
            time_t createdTime = std::stoll(parts[5]);
            time_t lastAccessTime = std::stoll(parts[6]);
            time_t expiryTime = std::stoll(parts[7]);
            
            session.createdAt = system_clock::from_time_t(createdTime);
            session.lastAccessedAt = system_clock::from_time_t(lastAccessTime);
            session.expiresAt = system_clock::from_time_t(expiryTime);
            
            session.isActive = (parts[8] == "1");
            session.accessCount = std::stoi(parts[9]);
            
            // Deserialize attributes
            if (parts.size() > 11 && !parts[11].empty()) {
                std::istringstream attrStream(parts[11]);
                std::string attrPair;
                
                while (std::getline(attrStream, attrPair, ';')) {
                    if (!attrPair.empty()) {
                        size_t pos = attrPair.find('=');
                        if (pos != std::string::npos) {
                            std::string key = attrPair.substr(0, pos);
                            std::string value = attrPair.substr(pos + 1);
                            session.attributes[key] = value;
                        }
                    }
                }
            }
        }
        
        return session;
    }
    
    std::string toJSON() const {
        std::ostringstream oss;
        
        auto createdTime = system_clock::to_time_t(createdAt);
        auto lastAccessTime = system_clock::to_time_t(lastAccessedAt);
        auto expiryTime = system_clock::to_time_t(expiresAt);
        
        oss << "{\n";
        oss << "  \"sessionId\": \"" << sessionId << "\",\n";
        oss << "  \"userId\": \"" << userId << "\",\n";
        oss << "  \"username\": \"" << username << "\",\n";
        oss << "  \"ipAddress\": \"" << ipAddress << "\",\n";
        oss << "  \"userAgent\": \"" << userAgent << "\",\n";
        oss << "  \"createdAt\": " << createdTime << ",\n";
        oss << "  \"lastAccessedAt\": " << lastAccessTime << ",\n";
        oss << "  \"expiresAt\": " << expiryTime << ",\n";
        oss << "  \"isActive\": " << (isActive ? "true" : "false") << ",\n";
        oss << "  \"accessCount\": " << accessCount << ",\n";
        oss << "  \"attributes\": {\n";
        
        size_t count = 0;
        for (const auto& pair : attributes) {
            oss << "    \"" << pair.first << "\": \"" << pair.second << "\"";
            if (++count < attributes.size()) oss << ",";
            oss << "\n";
        }
        
        oss << "  }\n";
        oss << "}";
        
        return oss.str();
    }
};

// Session Manager
class SessionManager {
private:
    std::map<std::string, SessionData> sessions;
    std::mutex sessionMutex;
    
    std::atomic<bool> running;
    std::thread backupThread;
    std::thread cleanupThread;
    
    std::string backupFile;
    int backupInterval; // seconds
    int cleanupInterval; // seconds
    
    std::atomic<int> totalSessions;
    std::atomic<int> activeSessions;
    std::atomic<int> expiredSessions;
    
    std::atomic<int> backupCount;
    std::atomic<int> lastBackupSize;
    system_clock::time_point lastBackupTime;
    
    std::function<void(const std::string&)> onSessionCreated;
    std::function<void(const std::string&)> onSessionExpired;
    std::function<void()> onBackupCompleted;
    
    std::string generateSessionId() {
        static std::random_device rd;
        static std::mt19937 gen(rd());
        static std::uniform_int_distribution<> dis(0, 15);
        
        const char* hex = "0123456789abcdef";
        std::string sessionId = "SID-";
        
        for (int i = 0; i < 32; i++) {
            sessionId += hex[dis(gen)];
        }
        
        return sessionId;
    }
    
    void backupLoop() {
        while (running) {
            std::this_thread::sleep_for(seconds(backupInterval));
            
            if (running) {
                saveToDisk();
            }
        }
    }
    
    void cleanupLoop() {
        while (running) {
            std::this_thread::sleep_for(seconds(cleanupInterval));
            
            if (running) {
                cleanupExpiredSessions();
            }
        }
    }
    
    std::string getCurrentTime() const {
        auto now = system_clock::now();
        auto time = system_clock::to_time_t(now);
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%Y-%m-%d %H:%M:%S");
        return oss.str();
    }
    
    std::string formatDuration(const system_clock::time_point& start,
                              const system_clock::time_point& end) const {
        auto duration = duration_cast<seconds>(end - start).count();
        
        int hours = duration / 3600;
        int minutes = (duration % 3600) / 60;
        int secs = duration % 60;
        
        std::ostringstream oss;
        if (hours > 0) oss << hours << "h ";
        if (minutes > 0) oss << minutes << "m ";
        oss << secs << "s";
        
        return oss.str();
    }
    
public:
    SessionManager(const std::string& backupFilePath = "sessions.dat",
                   int backupIntervalSec = 60,
                   int cleanupIntervalSec = 300)
        : running(false), backupFile(backupFilePath),
          backupInterval(backupIntervalSec),
          cleanupInterval(cleanupIntervalSec),
          totalSessions(0), activeSessions(0), expiredSessions(0),
          backupCount(0), lastBackupSize(0) {
        lastBackupTime = system_clock::now();
    }
    
    ~SessionManager() {
        stop();
    }
    
    void start() {
        if (running) return;
        
        running = true;
        
        // Load existing sessions from disk
        loadFromDisk();
        
        // Start background threads
        backupThread = std::thread(&SessionManager::backupLoop, this);
        cleanupThread = std::thread(&SessionManager::cleanupLoop, this);
        
        std::cout << "[" << getCurrentTime() << "] Session Manager started" 
                 << std::endl;
        std::cout << "Backup interval: " << backupInterval << " seconds" 
                 << std::endl;
        std::cout << "Cleanup interval: " << cleanupInterval << " seconds" 
                 << std::endl;
    }
    
    void stop() {
        if (!running) return;
        
        running = false;
        
        if (backupThread.joinable()) {
            backupThread.join();
        }
        
        if (cleanupThread.joinable()) {
            cleanupThread.join();
        }
        
        // Final backup
        saveToDisk();
        
        std::cout << "[" << getCurrentTime() << "] Session Manager stopped" 
                 << std::endl;
    }
    
    std::string createSession(const std::string& userId, 
                             const std::string& username,
                             const std::string& ipAddress = "",
                             const std::string& userAgent = "") {
        std::string sessionId = generateSessionId();
        
        SessionData session(sessionId, userId, username);
        session.ipAddress = ipAddress;
        session.userAgent = userAgent;
        
        {
            std::lock_guard<std::mutex> lock(sessionMutex);
            sessions[sessionId] = session;
            totalSessions++;
            activeSessions++;
        }
        
        std::cout << "[" << getCurrentTime() << "] Session created: " 
                 << sessionId << " for user " << username << std::endl;
        
        if (onSessionCreated) {
            onSessionCreated(sessionId);
        }
        
        return sessionId;
    }
    
    bool getSession(const std::string& sessionId, SessionData& session) {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        auto it = sessions.find(sessionId);
        if (it != sessions.end()) {
            if (!it->second.isExpired() && it->second.isActive) {
                it->second.updateAccess();
                session = it->second;
                return true;
            } else {
                // Session expired
                it->second.isActive = false;
            }
        }
        
        return false;
    }
    
    bool updateSession(const std::string& sessionId, 
                      const std::function<void(SessionData&)>& updater) {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        auto it = sessions.find(sessionId);
        if (it != sessions.end() && !it->second.isExpired()) {
            updater(it->second);
            it->second.updateAccess();
            return true;
        }
        
        return false;
    }
    
    bool destroySession(const std::string& sessionId) {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        auto it = sessions.find(sessionId);
        if (it != sessions.end()) {
            it->second.isActive = false;
            activeSessions--;
            
            std::cout << "[" << getCurrentTime() << "] Session destroyed: " 
                     << sessionId << std::endl;
            
            return true;
        }
        
        return false;
    }
    
    void extendSession(const std::string& sessionId, hours duration) {
        updateSession(sessionId, [duration](SessionData& session) {
            session.extendExpiry(duration);
        });
    }
    
    std::vector<SessionData> getActiveSessions() {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        std::vector<SessionData> active;
        for (const auto& pair : sessions) {
            if (pair.second.isActive && !pair.second.isExpired()) {
                active.push_back(pair.second);
            }
        }
        
        return active;
    }
    
    std::vector<SessionData> getSessionsByUser(const std::string& userId) {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        std::vector<SessionData> userSessions;
        for (const auto& pair : sessions) {
            if (pair.second.userId == userId && pair.second.isActive) {
                userSessions.push_back(pair.second);
            }
        }
        
        return userSessions;
    }
    
    void cleanupExpiredSessions() {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        int cleaned = 0;
        auto it = sessions.begin();
        
        while (it != sessions.end()) {
            if (it->second.isExpired() || !it->second.isActive) {
                if (it->second.isActive) {
                    activeSessions--;
                    expiredSessions++;
                    
                    if (onSessionExpired) {
                        onSessionExpired(it->second.sessionId);
                    }
                }
                
                it = sessions.erase(it);
                cleaned++;
            } else {
                ++it;
            }
        }
        
        if (cleaned > 0) {
            std::cout << "[" << getCurrentTime() << "] Cleaned up " 
                     << cleaned << " expired sessions" << std::endl;
        }
    }
    
    bool saveToDisk() {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        std::ofstream file(backupFile);
        if (!file.is_open()) {
            std::cerr << "Error: Cannot open backup file " << backupFile 
                     << std::endl;
            return false;
        }
        
        int count = 0;
        for (const auto& pair : sessions) {
            file << pair.second.serialize() << std::endl;
            count++;
        }
        
        file.close();
        
        lastBackupTime = system_clock::now();
        lastBackupSize = count;
        backupCount++;
        
        std::cout << "[" << getCurrentTime() << "] Backup completed: " 
                 << count << " sessions saved to " << backupFile << std::endl;
        
        if (onBackupCompleted) {
            onBackupCompleted();
        }
        
        return true;
    }
    
    bool loadFromDisk() {
        std::ifstream file(backupFile);
        if (!file.is_open()) {
            std::cout << "No existing backup file found" << std::endl;
            return false;
        }
        
        std::lock_guard<std::mutex> lock(sessionMutex);
        sessions.clear();
        
        std::string line;
        int count = 0;
        int activeCount = 0;
        
        while (std::getline(file, line)) {
            if (!line.empty()) {
                SessionData session = SessionData::deserialize(line);
                
                if (!session.isExpired()) {
                    sessions[session.sessionId] = session;
                    count++;
                    
                    if (session.isActive) {
                        activeCount++;
                    }
                }
            }
        }
        
        file.close();
        
        activeSessions = activeCount;
        totalSessions = count;
        
        std::cout << "[" << getCurrentTime() << "] Loaded " << count 
                 << " sessions from backup (" << activeCount << " active)" 
                 << std::endl;
        
        return true;
    }
    
    void printStatistics() {
        std::lock_guard<std::mutex> lock(sessionMutex);
        
        std::cout << "\n=== Session Manager Statistics ===" << std::endl;
        std::cout << "Total Sessions Created: " << totalSessions.load() << std::endl;
        std::cout << "Active Sessions: " << activeSessions.load() << std::endl;
        std::cout << "Expired Sessions: " << expiredSessions.load() << std::endl;
        std::cout << "Sessions in Memory: " << sessions.size() << std::endl;
        std::cout << "Backup Count: " << backupCount.load() << std::endl;
        std::cout << "Last Backup Size: " << lastBackupSize.load() << std::endl;
        std::cout << "Last Backup Time: " << getCurrentTime() << std::endl;
        std::cout << std::endl;
    }
    
    void printSessions() {
        auto active = getActiveSessions();
        
        std::cout << "\n=== Active Sessions ===" << std::endl;
        std::cout << std::string(100, '-') << std::endl;
        std::cout << std::left 
                 << std::setw(15) << "Session ID"
                 << std::setw(15) << "User ID"
                 << std::setw(15) << "Username"
                 << std::setw(20) << "IP Address"
                 << std::setw(10) << "Access"
                 << std::setw(15) << "Age"
                 << std::endl;
        std::cout << std::string(100, '-') << std::endl;
        
        for (const auto& session : active) {
            std::string shortId = session.sessionId.substr(0, 12) + "...";
            std::string age = formatDuration(session.createdAt, 
                                            system_clock::now());
            
            std::cout << std::left
                     << std::setw(15) << shortId
                     << std::setw(15) << session.userId
                     << std::setw(15) << session.username
                     << std::setw(20) << session.ipAddress
                     << std::setw(10) << session.accessCount
                     << std::setw(15) << age
                     << std::endl;
        }
        
        std::cout << std::string(100, '-') << std::endl;
        std::cout << "Total: " << active.size() << " active sessions" << std::endl;
        std::cout << std::endl;
    }
    
    void setOnSessionCreated(std::function<void(const std::string&)> callback) {
        onSessionCreated = callback;
    }
    
    void setOnSessionExpired(std::function<void(const std::string&)> callback) {
        onSessionExpired = callback;
    }
    
    void setOnBackupCompleted(std::function<void()> callback) {
        onBackupCompleted = callback;
    }
    
    int getActiveSessionCount() const {
        return activeSessions.load();
    }
    
    int getTotalSessionCount() const {
        return totalSessions.load();
    }
};

// Demo and testing
void demonstrateBasicUsage() {
    std::cout << "=== Basic Session Management Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    SessionManager manager("sessions_demo.dat", 5, 10);
    manager.start();
    
    // Create sessions
    std::string sid1 = manager.createSession("user001", "alice", "192.168.1.100");
    std::string sid2 = manager.createSession("user002", "bob", "192.168.1.101");
    std::string sid3 = manager.createSession("user003", "charlie", "192.168.1.102");
    
    // Update session with attributes
    manager.updateSession(sid1, [](SessionData& session) {
        session.setAttribute("role", "admin");
        session.setAttribute("theme", "dark");
        session.setAttribute("language", "en");
    });
    
    manager.updateSession(sid2, [](SessionData& session) {
        session.setAttribute("role", "user");
        session.setAttribute("theme", "light");
    });
    
    // Access sessions
    SessionData session;
    if (manager.getSession(sid1, session)) {
        std::cout << "\nSession Details:" << std::endl;
        std::cout << session.toJSON() << std::endl;
    }
    
    std::this_thread::sleep_for(seconds(3));
    
    manager.printSessions();
    manager.printStatistics();
    
    std::this_thread::sleep_for(seconds(8));
    
    std::cout << "\nWaiting for backup..." << std::endl;
    std::this_thread::sleep_for(seconds(5));
    
    manager.stop();
}

void demonstrateSessionExpiry() {
    std::cout << "\n=== Session Expiry Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    SessionManager manager("sessions_expiry.dat", 3, 5);
    
    manager.setOnSessionExpired([](const std::string& sessionId) {
        std::cout << "  [CALLBACK] Session expired: " << sessionId << std::endl;
    });
    
    manager.start();
    
    // Create session with short expiry
    std::string sid = manager.createSession("user001", "testuser");
    
    manager.updateSession(sid, [](SessionData& session) {
        session.expiresAt = system_clock::now() + seconds(8);
    });
    
    std::cout << "Session created, will expire in 8 seconds..." << std::endl;
    
    for (int i = 0; i < 12; i++) {
        std::this_thread::sleep_for(seconds(1));
        
        SessionData session;
        if (manager.getSession(sid, session)) {
            std::cout << "  [" << i << "s] Session still active" << std::endl;
        } else {
            std::cout << "  [" << i << "s] Session expired/not found" << std::endl;
        }
    }
    
    manager.printStatistics();
    manager.stop();
}

void demonstratePersistence() {
    std::cout << "\n=== Persistence Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::string backupFile = "sessions_persist.dat";
    
    // First run - create sessions
    {
        std::cout << "Phase 1: Creating sessions..." << std::endl;
        SessionManager manager(backupFile, 2, 60);
        manager.start();
        
        for (int i = 0; i < 5; i++) {
            std::string userId = "user" + std::to_string(i);
            std::string username = "User" + std::to_string(i);
            manager.createSession(userId, username, "192.168.1." + std::to_string(100 + i));
        }
        
        manager.printSessions();
        
        std::cout << "\nWaiting for backup..." << std::endl;
        std::this_thread::sleep_for(seconds(3));
        
        manager.stop();
    }
    
    std::cout << "\n" << std::string(60, '-') << std::endl;
    std::cout << "Simulating application restart..." << std::endl;
    std::cout << std::string(60, '-') << std::endl << std::endl;
    
    std::this_thread::sleep_for(seconds(2));
    
    // Second run - load sessions
    {
        std::cout << "Phase 2: Loading sessions from backup..." << std::endl;
        SessionManager manager(backupFile, 5, 60);
        manager.start();
        
        manager.printSessions();
        manager.printStatistics();
        
        manager.stop();
    }
}

void interactiveMode() {
    std::cout << "\n=== Interactive Session Manager ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    SessionManager manager("sessions_interactive.dat", 30, 60);
    manager.start();
    
    while (true) {
        std::cout << "\n1. Create session" << std::endl;
        std::cout << "2. Get session" << std::endl;
        std::cout << "3. Update session attribute" << std::endl;
        std::cout << "4. Destroy session" << std::endl;
        std::cout << "5. List active sessions" << std::endl;
        std::cout << "6. Show statistics" << std::endl;
        std::cout << "7. Force backup" << std::endl;
        std::cout << "8. Cleanup expired" << std::endl;
        std::cout << "9. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 9) break;
        
        switch (choice) {
            case 1: {
                std::cout << "User ID: ";
                std::string userId;
                std::getline(std::cin, userId);
                
                std::cout << "Username: ";
                std::string username;
                std::getline(std::cin, username);
                
                std::cout << "IP Address: ";
                std::string ip;
                std::getline(std::cin, ip);
                
                std::string sid = manager.createSession(userId, username, ip);
                std::cout << "Session created: " << sid << std::endl;
                break;
            }
            
            case 2: {
                std::cout << "Session ID: ";
                std::string sid;
                std::getline(std::cin, sid);
                
                SessionData session;
                if (manager.getSession(sid, session)) {
                    std::cout << "\n" << session.toJSON() << std::endl;
                } else {
                    std::cout << "Session not found or expired" << std::endl;
                }
                break;
            }
            
            case 3: {
                std::cout << "Session ID: ";
                std::string sid;
                std::getline(std::cin, sid);
                
                std::cout << "Attribute key: ";
                std::string key;
                std::getline(std::cin, key);
                
                std::cout << "Attribute value: ";
                std::string value;
                std::getline(std::cin, value);
                
                if (manager.updateSession(sid, [&key, &value](SessionData& session) {
                    session.setAttribute(key, value);
                })) {
                    std::cout << "Session updated" << std::endl;
                } else {
                    std::cout << "Session not found" << std::endl;
                }
                break;
            }
            
            case 4: {
                std::cout << "Session ID: ";
                std::string sid;
                std::getline(std::cin, sid);
                
                if (manager.destroySession(sid)) {
                    std::cout << "Session destroyed" << std::endl;
                } else {
                    std::cout << "Session not found" << std::endl;
                }
                break;
            }
            
            case 5:
                manager.printSessions();
                break;
                
            case 6:
                manager.printStatistics();
                break;
                
            case 7:
                manager.saveToDisk();
                break;
                
            case 8:
                manager.cleanupExpiredSessions();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    manager.stop();
}

int main() {
    std::cout << "=== Session Manager System ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    demonstrateBasicUsage();
    demonstrateSessionExpiry();
    demonstratePersistence();
    
    std::cout << "\nWould you like to try interactive mode? (y/n): ";
    char choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 'y' || choice == 'Y') {
        interactiveMode();
    }
    
    std::cout << "\n=== All demonstrations completed! ===" << std::endl;
    
    return 0;
}