#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <regex>
#include <memory>
#include <cctype>

// ============================================================================
// SQL INJECTION PREVENTION SYSTEM
// ============================================================================

class SQLSanitizer {
public:
    // Escape special SQL characters
    static std::string escapeString(const std::string& input) {
        std::string result;
        result.reserve(input.length() * 2);
        
        for (char c : input) {
            switch (c) {
                case '\'':
                    result += "''";  // SQL standard: escape single quote with double quote
                    break;
                case '\\':
                    result += "\\\\";
                    break;
                case '\0':
                    result += "\\0";
                    break;
                case '\n':
                    result += "\\n";
                    break;
                case '\r':
                    result += "\\r";
                    break;
                case '\t':
                    result += "\\t";
                    break;
                case '\b':
                    result += "\\b";
                    break;
                case '"':
                    result += "\\\"";
                    break;
                default:
                    result += c;
                    break;
            }
        }
        
        return result;
    }
    
    // Validate and sanitize integer input
    static bool validateInteger(const std::string& input, int& output) {
        try {
            size_t pos;
            output = std::stoi(input, &pos);
            
            // Ensure entire string was consumed
            return pos == input.length();
        } catch (...) {
            return false;
        }
    }
    
    // Validate email format
    static bool validateEmail(const std::string& email) {
        const std::regex pattern(
            R"(^[a-zA-Z0-9._%+-]+@[a-zA-Z0-9.-]+\.[a-zA-Z]{2,}$)"
        );
        
        return std::regex_match(email, pattern);
    }
    
    // Validate alphanumeric input
    static bool validateAlphanumeric(const std::string& input) {
        return std::all_of(input.begin(), input.end(), 
            [](char c) { return std::isalnum(c) || c == '_'; });
    }
    
    // Detect SQL injection patterns
    static bool containsSQLInjection(const std::string& input) {
        std::string lower = input;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        
        // Common SQL injection patterns
        std::vector<std::string> patterns = {
            "' or '1'='1",
            "' or 1=1",
            "'; drop table",
            "'; delete from",
            "union select",
            "exec(",
            "execute(",
            "script>",
            "<script",
            "javascript:",
            "onerror=",
            "onload="
        };
        
        for (const auto& pattern : patterns) {
            if (lower.find(pattern) != std::string::npos) {
                return true;
            }
        }
        
        return false;
    }
    
    // Whitelist validation for table/column names
    static bool validateIdentifier(const std::string& identifier,
                                   const std::vector<std::string>& whitelist) {
        return std::find(whitelist.begin(), whitelist.end(), identifier) 
               != whitelist.end();
    }
};

// ============================================================================
// PREPARED STATEMENT SIMULATOR
// ============================================================================

class PreparedStatement {
private:
    std::string query_;
    std::map<int, std::string> parameters_;
    int parameterCount_;
    
public:
    PreparedStatement(const std::string& query) 
        : query_(query), parameterCount_(0) {
        // Count placeholders (?)
        for (char c : query) {
            if (c == '?') {
                parameterCount_++;
            }
        }
    }
    
    void setString(int index, const std::string& value) {
        if (index < 1 || index > parameterCount_) {
            throw std::out_of_range("Parameter index out of range");
        }
        
        // Escape the string value
        parameters_[index] = "'" + SQLSanitizer::escapeString(value) + "'";
    }
    
    void setInt(int index, int value) {
        if (index < 1 || index > parameterCount_) {
            throw std::out_of_range("Parameter index out of range");
        }
        
        parameters_[index] = std::to_string(value);
    }
    
    void setDouble(int index, double value) {
        if (index < 1 || index > parameterCount_) {
            throw std::out_of_range("Parameter index out of range");
        }
        
        std::ostringstream oss;
        oss << std::fixed << std::setprecision(2) << value;
        parameters_[index] = oss.str();
    }
    
    std::string getQuery() const {
        std::string result = query_;
        int paramIndex = 1;
        
        size_t pos = 0;
        while ((pos = result.find('?', pos)) != std::string::npos) {
            auto it = parameters_.find(paramIndex);
            
            if (it == parameters_.end()) {
                throw std::runtime_error("Parameter " + std::to_string(paramIndex) + 
                                        " not set");
            }
            
            result.replace(pos, 1, it->second);
            pos += it->second.length();
            paramIndex++;
        }
        
        return result;
    }
    
    void clear() {
        parameters_.clear();
    }
    
    void printInfo() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║              PREPARED STATEMENT INFO                           ║" << std::endl;
        std::cout << "╠════════════════════════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Template Query:                                                ║" << std::endl;
        std::cout << "║ " << std::left << std::setw(62) << query_ << "║" << std::endl;
        std::cout << "╠════════════════════════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Parameters: " << std::left << std::setw(49) << parameterCount_ << "║" << std::endl;
        
        for (const auto& [index, value] : parameters_) {
            std::string param = "  [" + std::to_string(index) + "] = " + value;
            std::cout << "║ " << std::left << std::setw(62) << param << "║" << std::endl;
        }
        
        std::cout << "╠════════════════════════════════════════════════════════════════╣" << std::endl;
        std::cout << "║ Final Query:                                                   ║" << std::endl;
        
        try {
            std::string final = getQuery();
            // Split long queries into multiple lines
            size_t lineLength = 62;
            for (size_t i = 0; i < final.length(); i += lineLength) {
                std::string line = final.substr(i, std::min(lineLength, final.length() - i));
                std::cout << "║ " << std::left << std::setw(62) << line << "║" << std::endl;
            }
        } catch (const std::exception& e) {
            std::cout << "║ ERROR: " << std::left << std::setw(56) << e.what() << "║" << std::endl;
        }
        
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    }
};

// ============================================================================
// QUERY BUILDER (SAFE)
// ============================================================================

class QueryBuilder {
private:
    std::string table_;
    std::vector<std::string> selectColumns_;
    std::map<std::string, std::string> whereConditions_;
    std::vector<std::string> orderBy_;
    int limit_;
    
    std::vector<std::string> allowedTables_ = {"users", "products", "orders", "customers"};
    std::vector<std::string> allowedColumns_ = {"id", "name", "email", "age", "price", "quantity"};
    
public:
    QueryBuilder() : limit_(-1) {}
    
    QueryBuilder& select(const std::vector<std::string>& columns) {
        for (const auto& col : columns) {
            if (!SQLSanitizer::validateIdentifier(col, allowedColumns_)) {
                throw std::invalid_argument("Invalid column name: " + col);
            }
        }
        selectColumns_ = columns;
        return *this;
    }
    
    QueryBuilder& from(const std::string& table) {
        if (!SQLSanitizer::validateIdentifier(table, allowedTables_)) {
            throw std::invalid_argument("Invalid table name: " + table);
        }
        table_ = table;
        return *this;
    }
    
    QueryBuilder& where(const std::string& column, const std::string& value) {
        if (!SQLSanitizer::validateIdentifier(column, allowedColumns_)) {
            throw std::invalid_argument("Invalid column name: " + column);
        }
        
        whereConditions_[column] = SQLSanitizer::escapeString(value);
        return *this;
    }
    
    QueryBuilder& orderBy(const std::string& column, bool ascending = true) {
        if (!SQLSanitizer::validateIdentifier(column, allowedColumns_)) {
            throw std::invalid_argument("Invalid column name: " + column);
        }
        
        orderBy_.push_back(column + (ascending ? " ASC" : " DESC"));
        return *this;
    }
    
    QueryBuilder& limit(int count) {
        if (count < 0) {
            throw std::invalid_argument("Limit must be non-negative");
        }
        limit_ = count;
        return *this;
    }
    
    std::string build() const {
        if (table_.empty()) {
            throw std::runtime_error("Table not specified");
        }
        
        std::ostringstream query;
        
        // SELECT clause
        query << "SELECT ";
        if (selectColumns_.empty()) {
            query << "*";
        } else {
            for (size_t i = 0; i < selectColumns_.size(); i++) {
                if (i > 0) query << ", ";
                query << selectColumns_[i];
            }
        }
        
        // FROM clause
        query << " FROM " << table_;
        
        // WHERE clause
        if (!whereConditions_.empty()) {
            query << " WHERE ";
            bool first = true;
            for (const auto& [column, value] : whereConditions_) {
                if (!first) query << " AND ";
                query << column << " = '" << value << "'";
                first = false;
            }
        }
        
        // ORDER BY clause
        if (!orderBy_.empty()) {
            query << " ORDER BY ";
            for (size_t i = 0; i < orderBy_.size(); i++) {
                if (i > 0) query << ", ";
                query << orderBy_[i];
            }
        }
        
        // LIMIT clause
        if (limit_ >= 0) {
            query << " LIMIT " << limit_;
        }
        
        return query.str();
    }
    
    void clear() {
        table_.clear();
        selectColumns_.clear();
        whereConditions_.clear();
        orderBy_.clear();
        limit_ = -1;
    }
};

// ============================================================================
// DEMONSTRATION FUNCTIONS
// ============================================================================

void demonstrateVulnerableQuery() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           VULNERABLE SQL QUERY (DO NOT USE)                    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nEnter username: ";
    std::string username;
    std::getline(std::cin, username);
    
    std::cout << "Enter password: ";
    std::string password;
    std::getline(std::cin, password);
    
    // VULNERABLE: String concatenation (DO NOT USE)
    std::string vulnerableQuery = 
        "SELECT * FROM users WHERE username = '" + username + 
        "' AND password = '" + password + "'";
    
    std::cout << "\n✗ VULNERABLE QUERY:" << std::endl;
    std::cout << vulnerableQuery << std::endl;
    
    // Check for SQL injection
    if (SQLSanitizer::containsSQLInjection(username) || 
        SQLSanitizer::containsSQLInjection(password)) {
        std::cout << "\n⚠️  SQL INJECTION DETECTED!" << std::endl;
        std::cout << "This query would compromise your database!" << std::endl;
    }
    
    std::cout << "\n--- What could go wrong? ---" << std::endl;
    std::cout << "If username = admin' --" << std::endl;
    std::cout << "Query becomes: SELECT * FROM users WHERE username = 'admin' --' AND password = '...'" << std::endl;
    std::cout << "The -- comments out the password check!" << std::endl;
}

void demonstratePreparedStatement() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              SAFE PREPARED STATEMENT                           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nEnter username: ";
    std::string username;
    std::getline(std::cin, username);
    
    std::cout << "Enter password: ";
    std::string password;
    std::getline(std::cin, password);
    
    try {
        PreparedStatement stmt("SELECT * FROM users WHERE username = ? AND password = ?");
        
        stmt.setString(1, username);
        stmt.setString(2, password);
        
        stmt.printInfo();
        
        std::cout << "\n✓ SAFE: Input is properly escaped!" << std::endl;
        
        if (SQLSanitizer::containsSQLInjection(username) || 
            SQLSanitizer::containsSQLInjection(password)) {
            std::cout << "⚠️  Injection attempt was neutralized by escaping!" << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void demonstrateQueryBuilder() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                 SAFE QUERY BUILDER                             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    try {
        QueryBuilder builder;
        
        std::cout << "\nAvailable tables: users, products, orders, customers" << std::endl;
        std::cout << "Enter table name: ";
        std::string table;
        std::getline(std::cin, table);
        
        std::cout << "\nAvailable columns: id, name, email, age, price, quantity" << std::endl;
        std::cout << "Enter search column: ";
        std::string column;
        std::getline(std::cin, column);
        
        std::cout << "Enter search value: ";
        std::string value;
        std::getline(std::cin, value);
        
        std::string query = builder
            .select({"id", "name", "email"})
            .from(table)
            .where(column, value)
            .orderBy("id", true)
            .limit(10)
            .build();
        
        std::cout << "\n✓ SAFE QUERY:" << std::endl;
        std::cout << query << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "\n✗ Error: " << e.what() << std::endl;
        std::cout << "Invalid input rejected by whitelist validation!" << std::endl;
    }
}

void demonstrateInputValidation() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              INPUT VALIDATION EXAMPLES                         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    // Test integer validation
    std::cout << "\n--- Integer Validation ---" << std::endl;
    std::cout << "Enter an integer: ";
    std::string intInput;
    std::getline(std::cin, intInput);
    
    int intValue;
    if (SQLSanitizer::validateInteger(intInput, intValue)) {
        std::cout << "✓ Valid integer: " << intValue << std::endl;
    } else {
        std::cout << "✗ Invalid integer (SQL injection prevented)" << std::endl;
    }
    
    // Test email validation
    std::cout << "\n--- Email Validation ---" << std::endl;
    std::cout << "Enter an email: ";
    std::string email;
    std::getline(std::cin, email);
    
    if (SQLSanitizer::validateEmail(email)) {
        std::cout << "✓ Valid email: " << email << std::endl;
    } else {
        std::cout << "✗ Invalid email format" << std::endl;
    }
    
    // Test alphanumeric validation
    std::cout << "\n--- Alphanumeric Validation ---" << std::endl;
    std::cout << "Enter alphanumeric text: ";
    std::string alphanum;
    std::getline(std::cin, alphanum);
    
    if (SQLSanitizer::validateAlphanumeric(alphanum)) {
        std::cout << "✓ Valid alphanumeric: " << alphanum << std::endl;
    } else {
        std::cout << "✗ Contains invalid characters" << std::endl;
    }
}

void demonstrateCommonAttacks() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           COMMON SQL INJECTION ATTACKS                         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::pair<std::string, std::string>> attacks = {
        {"Authentication Bypass", "admin' --"},
        {"Union Attack", "' UNION SELECT * FROM users --"},
        {"Always True", "' OR '1'='1"},
        {"Table Drop", "'; DROP TABLE users; --"},
        {"Stacked Queries", "'; DELETE FROM users WHERE '1'='1"},
        {"Comment Injection", "admin'/**/--"},
        {"Boolean Based", "' OR 1=1 --"},
        {"Time Based", "' OR SLEEP(5) --"}
    };
    
    std::cout << "\n" << std::left << std::setw(25) << "Attack Type" 
             << std::setw(35) << "Malicious Input" 
             << "Detected" << std::endl;
    std::cout << std::string(70, '-') << std::endl;
    
    for (const auto& [type, input] : attacks) {
        bool detected = SQLSanitizer::containsSQLInjection(input);
        
        std::cout << std::left << std::setw(25) << type
                 << std::setw(35) << input
                 << (detected ? "✓ YES" : "✗ NO") << std::endl;
    }
    
    std::cout << "\n--- Testing with Prepared Statement ---" << std::endl;
    
    PreparedStatement stmt("SELECT * FROM users WHERE username = ?");
    stmt.setString(1, "admin' --");
    
    std::cout << "\nMalicious input: admin' --" << std::endl;
    std::cout << "Safe query: " << stmt.getQuery() << std::endl;
    std::cout << "✓ Attack neutralized by escaping!" << std::endl;
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║           SQL INJECTION PREVENTION SYSTEM                      ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    while (true) {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Vulnerable Query Demo               ║" << std::endl;
        std::cout << "║ 2. Prepared Statement Demo             ║" << std::endl;
        std::cout << "║ 3. Query Builder Demo                  ║" << std::endl;
        std::cout << "║ 4. Input Validation Demo               ║" << std::endl;
        std::cout << "║ 5. Common Attacks Demo                 ║" << std::endl;
        std::cout << "║ 6. Exit                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 6) break;
        
        switch (choice) {
            case 1:
                demonstrateVulnerableQuery();
                break;
                
            case 2:
                demonstratePreparedStatement();
                break;
                
            case 3:
                demonstrateQueryBuilder();
                break;
                
            case 4:
                demonstrateInputValidation();
                break;
                
            case 5:
                demonstrateCommonAttacks();
                break;
                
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