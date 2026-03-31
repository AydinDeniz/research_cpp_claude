// ============================================================================
// LIGHTWEIGHT ORM WITH SQLITE (Simulated)
// ============================================================================

// Simple SQLite wrapper (header-only simulation)
class SQLiteDatabase {
private:
    struct Statement {
        std::string sql;
        std::vector<std::string> params;
        
        void bind(int index, const std::string& value) {
            if (index > 0 && index <= static_cast<int>(params.size())) {
                params[index - 1] = value;
            }
        }
        
        std::string getExecutableSQL() const {
            std::string result = sql;
            for (size_t i = 0; i < params.size(); i++) {
                size_t pos = result.find('?');
                if (pos != std::string::npos) {
                    result.replace(pos, 1, "'" + params[i] + "'");
                }
            }
            return result;
        }
    };
    
    std::string dbPath_;
    bool inTransaction_;
    std::vector<std::string> transactionLog_;
    
    // Simulated database storage
    std::map<std::string, std::vector<std::map<std::string, std::string>>> tables_;
    
public:
    class ResultSet {
    private:
        std::vector<std::map<std::string, std::string>> rows_;
        size_t currentRow_;
        
    public:
        ResultSet() : currentRow_(0) {}
        
        void addRow(const std::map<std::string, std::string>& row) {
            rows_.push_back(row);
        }
        
        bool next() {
            if (currentRow_ < rows_.size()) {
                currentRow_++;
                return true;
            }
            return false;
        }
        
        std::string getString(const std::string& column) const {
            if (currentRow_ > 0 && currentRow_ <= rows_.size()) {
                auto it = rows_[currentRow_ - 1].find(column);
                if (it != rows_[currentRow_ - 1].end()) {
                    return it->second;
                }
            }
            return "";
        }
        
        int getInt(const std::string& column) const {
            std::string value = getString(column);
            return value.empty() ? 0 : std::stoi(value);
        }
        
        double getDouble(const std::string& column) const {
            std::string value = getString(column);
            return value.empty() ? 0.0 : std::stod(value);
        }
        
        bool isNull(const std::string& column) const {
            return getString(column).empty();
        }
        
        size_t getRowCount() const {
            return rows_.size();
        }
        
        void reset() {
            currentRow_ = 0;
        }
    };
    
    SQLiteDatabase(const std::string& path) 
        : dbPath_(path), inTransaction_(false) {
        std::cout << "Database opened: " << dbPath_ << std::endl;
    }
    
    ~SQLiteDatabase() {
        if (inTransaction_) {
            rollback();
        }
        std::cout << "Database closed: " << dbPath_ << std::endl;
    }
    
    bool execute(const std::string& sql) {
        std::cout << "Executing: " << sql << std::endl;
        
        if (inTransaction_) {
            transactionLog_.push_back(sql);
        }
        
        // Simulate table creation
        if (sql.find("CREATE TABLE") != std::string::npos) {
            size_t tablePos = sql.find("TABLE");
            size_t nameStart = sql.find_first_not_of(" \t", tablePos + 5);
            size_t nameEnd = sql.find_first_of(" \t(", nameStart);
            std::string tableName = sql.substr(nameStart, nameEnd - nameStart);
            
            tables_[tableName] = std::vector<std::map<std::string, std::string>>();
            std::cout << "Table created: " << tableName << std::endl;
        }
        
        return true;
    }
    
    std::shared_ptr<Statement> prepare(const std::string& sql) {
        auto stmt = std::make_shared<Statement>();
        stmt->sql = sql;
        
        // Count parameters
        size_t count = 0;
        size_t pos = 0;
        while ((pos = sql.find('?', pos)) != std::string::npos) {
            count++;
            pos++;
        }
        
        stmt->params.resize(count);
        
        std::cout << "Prepared statement: " << sql << " (" << count << " params)" << std::endl;
        
        return stmt;
    }
    
    bool executeStatement(std::shared_ptr<Statement> stmt) {
        std::string execSQL = stmt->getExecutableSQL();
        std::cout << "Executing prepared: " << execSQL << std::endl;
        
        if (inTransaction_) {
            transactionLog_.push_back(execSQL);
        }
        
        return true;
    }
    
    ResultSet query(const std::string& sql) {
        std::cout << "Querying: " << sql << std::endl;
        
        ResultSet result;
        
        // Simulate SELECT query
        if (sql.find("SELECT") != std::string::npos) {
            // Extract table name
            size_t fromPos = sql.find("FROM");
            if (fromPos != std::string::npos) {
                size_t tableStart = sql.find_first_not_of(" \t", fromPos + 4);
                size_t tableEnd = sql.find_first_of(" \t;", tableStart);
                std::string tableName = sql.substr(tableStart, tableEnd - tableStart);
                
                auto it = tables_.find(tableName);
                if (it != tables_.end()) {
                    for (const auto& row : it->second) {
                        result.addRow(row);
                    }
                }
            }
        }
        
        return result;
    }
    
    ResultSet queryStatement(std::shared_ptr<Statement> stmt) {
        return query(stmt->getExecutableSQL());
    }
    
    void beginTransaction() {
        if (!inTransaction_) {
            inTransaction_ = true;
            transactionLog_.clear();
            std::cout << "Transaction started" << std::endl;
        }
    }
    
    void commit() {
        if (inTransaction_) {
            std::cout << "Transaction committed (" << transactionLog_.size() 
                     << " statements)" << std::endl;
            inTransaction_ = false;
            transactionLog_.clear();
        }
    }
    
    void rollback() {
        if (inTransaction_) {
            std::cout << "Transaction rolled back (" << transactionLog_.size() 
                     << " statements discarded)" << std::endl;
            inTransaction_ = false;
            transactionLog_.clear();
        }
    }
    
    int64_t getLastInsertId() {
        return 1; // Simulated
    }
    
    void addSimulatedData(const std::string& tableName, 
                         const std::map<std::string, std::string>& row) {
        tables_[tableName].push_back(row);
    }
};

// ORM Base Class
class Model {
protected:
    std::shared_ptr<SQLiteDatabase> db_;
    
public:
    Model(std::shared_ptr<SQLiteDatabase> db) : db_(db) {}
    virtual ~Model() = default;
    
    virtual std::string getTableName() const = 0;
    virtual void createTable() = 0;
};

// Example ORM Models
class User : public Model {
public:
    int id;
    std::string username;
    std::string email;
    std::string password;
    time_t createdAt;
    
    User(std::shared_ptr<SQLiteDatabase> db) : Model(db), id(0), createdAt(0) {}
    
    std::string getTableName() const override {
        return "users";
    }
    
    void createTable() override {
        std::string sql = R"(
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                username TEXT NOT NULL UNIQUE,
                email TEXT NOT NULL,
                password TEXT NOT NULL,
                created_at INTEGER NOT NULL
            )
        )";
        
        db_->execute(sql);
    }
    
    bool save() {
        if (id == 0) {
            // Insert
            auto stmt = db_->prepare(
                "INSERT INTO users (username, email, password, created_at) "
                "VALUES (?, ?, ?, ?)"
            );
            
            stmt->bind(1, username);
            stmt->bind(2, email);
            stmt->bind(3, password);
            stmt->bind(4, std::to_string(time(nullptr)));
            
            bool success = db_->executeStatement(stmt);
            if (success) {
                id = db_->getLastInsertId();
            }
            
            return success;
        } else {
            // Update
            auto stmt = db_->prepare(
                "UPDATE users SET username=?, email=?, password=? WHERE id=?"
            );
            
            stmt->bind(1, username);
            stmt->bind(2, email);
            stmt->bind(3, password);
            stmt->bind(4, std::to_string(id));
            
            return db_->executeStatement(stmt);
        }
    }
    
    bool findById(int userId) {
        auto stmt = db_->prepare("SELECT * FROM users WHERE id = ?");
        stmt->bind(1, std::to_string(userId));
        
        auto result = db_->queryStatement(stmt);
        
        if (result.next()) {
            id = result.getInt("id");
            username = result.getString("username");
            email = result.getString("email");
            password = result.getString("password");
            createdAt = result.getInt("created_at");
            return true;
        }
        
        return false;
    }
    
    static std::vector<User> findAll(std::shared_ptr<SQLiteDatabase> db) {
        std::vector<User> users;
        
        auto result = db->query("SELECT * FROM users");
        
        while (result.next()) {
            User user(db);
            user.id = result.getInt("id");
            user.username = result.getString("username");
            user.email = result.getString("email");
            user.password = result.getString("password");
            user.createdAt = result.getInt("created_at");
            users.push_back(user);
        }
        
        return users;
    }
    
    bool deleteRecord() {
        if (id == 0) return false;
        
        auto stmt = db_->prepare("DELETE FROM users WHERE id = ?");
        stmt->bind(1, std::to_string(id));
        
        return db_->executeStatement(stmt);
    }
    
    void print() const {
        std::cout << "User #" << id << std::endl;
        std::cout << "  Username: " << username << std::endl;
        std::cout << "  Email: " << email << std::endl;
        std::cout << "  Created: " << std::ctime(&createdAt);
    }
};

class Product : public Model {
public:
    int id;
    std::string name;
    double price;
    int stock;
    
    Product(std::shared_ptr<SQLiteDatabase> db) 
        : Model(db), id(0), price(0.0), stock(0) {}
    
    std::string getTableName() const override {
        return "products";
    }
    
    void createTable() override {
        std::string sql = R"(
            CREATE TABLE IF NOT EXISTS products (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL,
                price REAL NOT NULL,
                stock INTEGER NOT NULL
            )
        )";
        
        db_->execute(sql);
    }
    
    bool save() {
        if (id == 0) {
            auto stmt = db_->prepare(
                "INSERT INTO products (name, price, stock) VALUES (?, ?, ?)"
            );
            
            stmt->bind(1, name);
            stmt->bind(2, std::to_string(price));
            stmt->bind(3, std::to_string(stock));
            
            bool success = db_->executeStatement(stmt);
            if (success) {
                id = db_->getLastInsertId();
            }
            
            return success;
        } else {
            auto stmt = db_->prepare(
                "UPDATE products SET name=?, price=?, stock=? WHERE id=?"
            );
            
            stmt->bind(1, name);
            stmt->bind(2, std::to_string(price));
            stmt->bind(3, std::to_string(stock));
            stmt->bind(4, std::to_string(id));
            
            return db_->executeStatement(stmt);
        }
    }
    
    void print() const {
        std::cout << "Product #" << id << std::endl;
        std::cout << "  Name: " << name << std::endl;
        std::cout << "  Price: $" << std::fixed << std::setprecision(2) 
                 << price << std::endl;
        std::cout << "  Stock: " << stock << std::endl;
    }
};

// ============================================================================
// DEMONSTRATIONS
// ============================================================================

void demonstrateProtobuf() {
    std::cout << "=== Protobuf Serialization Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create a complex nested object
    Person person;
    person.id = 12345;
    person.name = "John Doe";
    person.age = 30;
    person.email = "john.doe@example.com";
    
    person.address.street = "123 Main Street";
    person.address.city = "New York";
    person.address.zipCode = "10001";
    
    person.phoneNumbers.push_back("+1-555-1234");
    person.phoneNumbers.push_back("+1-555-5678");
    
    std::cout << "Original Person:" << std::endl;
    person.print();
    
    // Serialize
    std::cout << "\n--- Serialization ---" << std::endl;
    ProtobufSerializer serializer;
    person.serialize(serializer);
    
    serializer.printHex();
    
    // Save to file
    std::ofstream outFile("person.pb", std::ios::binary);
    const auto& data = serializer.getData();
    outFile.write(reinterpret_cast<const char*>(data.data()), data.size());
    outFile.close();
    
    std::cout << "Saved to person.pb (" << data.size() << " bytes)" << std::endl;
    
    // Deserialize
    std::cout << "\n--- Deserialization ---" << std::endl;
    
    std::ifstream inFile("person.pb", std::ios::binary);
    std::vector<uint8_t> loadedData(
        (std::istreambuf_iterator<char>(inFile)),
        std::istreambuf_iterator<char>()
    );
    inFile.close();
    
    ProtobufSerializer deserializer;
    deserializer.startReading(loadedData);
    
    Person loadedPerson;
    loadedPerson.deserialize(deserializer);
    
    std::cout << "\nDeserialized Person:" << std::endl;
    loadedPerson.print();
}

void demonstrateORM() {
    std::cout << "\n=== ORM Database Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    auto db = std::make_shared<SQLiteDatabase>("app.db");
    
    // Create tables
    std::cout << "--- Creating Tables ---" << std::endl;
    User userModel(db);
    userModel.createTable();
    
    Product productModel(db);
    productModel.createTable();
    
    // Insert users
    std::cout << "\n--- Inserting Users ---" << std::endl;
    
    User user1(db);
    user1.username = "alice";
    user1.email = "alice@example.com";
    user1.password = "hashed_password_123";
    user1.save();
    
    User user2(db);
    user2.username = "bob";
    user2.email = "bob@example.com";
    user2.password = "hashed_password_456";
    user2.save();
    
    // Insert products
    std::cout << "\n--- Inserting Products ---" << std::endl;
    
    Product product1(db);
    product1.name = "Laptop";
    product1.price = 999.99;
    product1.stock = 50;
    product1.save();
    
    Product product2(db);
    product2.name = "Mouse";
    product2.price = 29.99;
    product2.stock = 200;
    product2.save();
    
    // Transaction example
    std::cout << "\n--- Transaction Example ---" << std::endl;
    
    db->beginTransaction();
    
    Product product3(db);
    product3.name = "Keyboard";
    product3.price = 79.99;
    product3.stock = 100;
    product3.save();
    
    Product product4(db);
    product4.name = "Monitor";
    product4.price = 299.99;
    product4.stock = 75;
    product4.save();
    
    db->commit();
    
    // Query examples
    std::cout << "\n--- Query Examples ---" << std::endl;
    
    // Simulate some data for demonstration
    db->addSimulatedData("users", {
        {"id", "1"},
        {"username", "alice"},
        {"email", "alice@example.com"},
        {"password", "hashed_password_123"},
        {"created_at", std::to_string(time(nullptr))}
    });
    
    db->addSimulatedData("users", {
        {"id", "2"},
        {"username", "bob"},
        {"email", "bob@example.com"},
        {"password", "hashed_password_456"},
        {"created_at", std::to_string(time(nullptr))}
    });
    
    auto users = User::findAll(db);
    
    std::cout << "\nAll Users:" << std::endl;
    for (const auto& user : users) {
        user.print();
        std::cout << std::endl;
    }
    
    // Prepared statement example
    std::cout << "--- Prepared Statement Example ---" << std::endl;
    
    auto stmt = db->prepare("SELECT * FROM users WHERE username = ?");
    stmt->bind(1, "alice");
    
    auto result = db->queryStatement(stmt);
    
    std::cout << "\nSearch results for 'alice':" << std::endl;
    while (result.next()) {
        std::cout << "  Username: " << result.getString("username") << std::endl;
        std::cout << "  Email: " << result.getString("email") << std::endl;
    }
}

void interactiveORM() {
    std::cout << "\n=== Interactive ORM ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    auto db = std::make_shared<SQLiteDatabase>("interactive.db");
    
    User userModel(db);
    userModel.createTable();
    
    while (true) {
        std::cout << "\n1. Create User" << std::endl;
        std::cout << "2. List Users" << std::endl;
        std::cout << "3. Update User" << std::endl;
        std::cout << "4. Delete User" << std::endl;
        std::cout << "5. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 5) break;
        
        switch (choice) {
            case 1: {
                User user(db);
                
                std::cout << "Username: ";
                std::getline(std::cin, user.username);
                
                std::cout << "Email: ";
                std::getline(std::cin, user.email);
                
                std::cout << "Password: ";
                std::getline(std::cin, user.password);
                
                user.save();
                std::cout << "User created!" << std::endl;
                break;
            }
            
            case 2: {
                auto users = User::findAll(db);
                
                std::cout << "\n=== All Users ===" << std::endl;
                for (const auto& user : users) {
                    user.print();
                    std::cout << std::endl;
                }
                break;
            }
            
            case 3: {
                std::cout << "User ID: ";
                int userId;
                std::cin >> userId;
                std::cin.ignore();
                
                User user(db);
                if (user.findById(userId)) {
                    std::cout << "New email: ";
                    std::getline(std::cin, user.email);
                    
                    user.save();
                    std::cout << "User updated!" << std::endl;
                } else {
                    std::cout << "User not found!" << std::endl;
                }
                break;
            }
            
            case 4: {
                std::cout << "User ID: ";
                int userId;
                std::cin >> userId;
                std::cin.ignore();
                
                User user(db);
                if (user.findById(userId)) {
                    user.deleteRecord();
                    std::cout << "User deleted!" << std::endl;
                } else {
                    std::cout << "User not found!" << std::endl;
                }
                break;
            }
            
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main(int argc, char* argv[]) {
    std::cout << "=== Protobuf Serializer & ORM Database ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "protobuf") {
            demonstrateProtobuf();
            return 0;
        } else if (mode == "orm") {
            demonstrateORM();
            return 0;
        } else if (mode == "interactive") {
            interactiveORM();
            return 0;
        }
    }
    
    // Interactive mode
    while (true) {
        std::cout << "\n=== Main Menu ===" << std::endl;
        std::cout << "1. Protobuf Serialization Demo" << std::endl;
        std::cout << "2. ORM Database Demo" << std::endl;
        std::cout << "3. Interactive ORM" << std::endl;
        std::cout << "4. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 4) break;
        
        switch (choice) {
            case 1:
                demonstrateProtobuf();
                break;
                
            case 2:
                demonstrateORM();
                break;
                
            case 3:
                interactiveORM();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}