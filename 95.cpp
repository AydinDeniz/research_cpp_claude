#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <sstream>
#include <iomanip>

#ifdef _WIN32
    #include <windows.h>
    #include <sql.h>
    #include <sqlext.h>
#else
    #include <sql.h>
    #include <sqlext.h>
#endif

class DatabaseConnection {
private:
    SQLHENV hEnv;
    SQLHDBC hDbc;
    SQLHSTMT hStmt;
    bool connected;

    std::string getErrorMessage(SQLHANDLE handle, SQLSMALLINT handleType) {
        SQLCHAR sqlState[6];
        SQLCHAR message[SQL_MAX_MESSAGE_LENGTH];
        SQLINTEGER nativeError;
        SQLSMALLINT messageLength;

        std::string errorMsg;
        SQLSMALLINT recNum = 1;

        while (SQLGetDiagRec(handleType, handle, recNum, sqlState, &nativeError,
                            message, sizeof(message), &messageLength) == SQL_SUCCESS) {
            errorMsg += "SQLSTATE: " + std::string((char*)sqlState) + "\n";
            errorMsg += "Message: " + std::string((char*)message) + "\n";
            recNum++;
        }

        return errorMsg;
    }

public:
    DatabaseConnection() : hEnv(nullptr), hDbc(nullptr), hStmt(nullptr), connected(false) {
        SQLAllocHandle(SQL_HANDLE_ENV, SQL_NULL_HANDLE, &hEnv);
        SQLSetEnvAttr(hEnv, SQL_ATTR_ODBC_VERSION, (void*)SQL_OV_ODBC3, 0);
        SQLAllocHandle(SQL_HANDLE_DBC, hEnv, &hDbc);
    }

    ~DatabaseConnection() {
        disconnect();
        if (hDbc) SQLFreeHandle(SQL_HANDLE_DBC, hDbc);
        if (hEnv) SQLFreeHandle(SQL_HANDLE_ENV, hEnv);
    }

    bool connect(const std::string& server, const std::string& database,
                 const std::string& username, const std::string& password) {
        
        std::string connectionString = "DRIVER={SQL Server};SERVER=" + server + 
                                      ";DATABASE=" + database + 
                                      ";UID=" + username + 
                                      ";PWD=" + password + ";";

        SQLCHAR outConnStr[1024];
        SQLSMALLINT outConnStrLen;

        SQLRETURN ret = SQLDriverConnect(hDbc, nullptr, 
                                        (SQLCHAR*)connectionString.c_str(),
                                        SQL_NTS, outConnStr, sizeof(outConnStr),
                                        &outConnStrLen, SQL_DRIVER_NOPROMPT);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO) {
            connected = true;
            std::cout << "Connected to database successfully!" << std::endl;
            return true;
        } else {
            std::cerr << "Connection failed:\n" << getErrorMessage(hDbc, SQL_HANDLE_DBC) << std::endl;
            return false;
        }
    }

    bool connectMySQL(const std::string& server, const std::string& database,
                      const std::string& username, const std::string& password,
                      int port = 3306) {
        
        std::string connectionString = "DRIVER={MySQL ODBC 8.0 Driver};SERVER=" + server + 
                                      ";PORT=" + std::to_string(port) +
                                      ";DATABASE=" + database + 
                                      ";UID=" + username + 
                                      ";PWD=" + password + ";";

        SQLCHAR outConnStr[1024];
        SQLSMALLINT outConnStrLen;

        SQLRETURN ret = SQLDriverConnect(hDbc, nullptr, 
                                        (SQLCHAR*)connectionString.c_str(),
                                        SQL_NTS, outConnStr, sizeof(outConnStr),
                                        &outConnStrLen, SQL_DRIVER_NOPROMPT);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO) {
            connected = true;
            std::cout << "Connected to MySQL database successfully!" << std::endl;
            return true;
        } else {
            std::cerr << "Connection failed:\n" << getErrorMessage(hDbc, SQL_HANDLE_DBC) << std::endl;
            return false;
        }
    }

    bool connectPostgreSQL(const std::string& server, const std::string& database,
                          const std::string& username, const std::string& password,
                          int port = 5432) {
        
        std::string connectionString = "DRIVER={PostgreSQL Unicode};SERVER=" + server + 
                                      ";PORT=" + std::to_string(port) +
                                      ";DATABASE=" + database + 
                                      ";UID=" + username + 
                                      ";PWD=" + password + ";";

        SQLCHAR outConnStr[1024];
        SQLSMALLINT outConnStrLen;

        SQLRETURN ret = SQLDriverConnect(hDbc, nullptr, 
                                        (SQLCHAR*)connectionString.c_str(),
                                        SQL_NTS, outConnStr, sizeof(outConnStr),
                                        &outConnStrLen, SQL_DRIVER_NOPROMPT);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO) {
            connected = true;
            std::cout << "Connected to PostgreSQL database successfully!" << std::endl;
            return true;
        } else {
            std::cerr << "Connection failed:\n" << getErrorMessage(hDbc, SQL_HANDLE_DBC) << std::endl;
            return false;
        }
    }

    bool executeQuery(const std::string& query) {
        if (!connected) {
            std::cerr << "Not connected to database" << std::endl;
            return false;
        }

        SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);

        SQLRETURN ret = SQLExecDirect(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO) {
            SQLSMALLINT numCols;
            SQLNumResultCols(hStmt, &numCols);

            if (numCols > 0) {
                displayResults(numCols);
            } else {
                SQLLEN rowCount;
                SQLRowCount(hStmt, &rowCount);
                std::cout << "Query executed successfully. Rows affected: " << rowCount << std::endl;
            }

            SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
            hStmt = nullptr;
            return true;
        } else {
            std::cerr << "Query execution failed:\n" << getErrorMessage(hStmt, SQL_HANDLE_STMT) << std::endl;
            SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
            hStmt = nullptr;
            return false;
        }
    }

    bool executePreparedQuery(const std::string& query, const std::vector<std::string>& params) {
        if (!connected) {
            std::cerr << "Not connected to database" << std::endl;
            return false;
        }

        SQLAllocHandle(SQL_HANDLE_STMT, hDbc, &hStmt);

        SQLRETURN ret = SQLPrepare(hStmt, (SQLCHAR*)query.c_str(), SQL_NTS);
        if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO) {
            std::cerr << "Prepare failed:\n" << getErrorMessage(hStmt, SQL_HANDLE_STMT) << std::endl;
            SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
            return false;
        }

        for (size_t i = 0; i < params.size(); i++) {
            ret = SQLBindParameter(hStmt, i + 1, SQL_PARAM_INPUT, SQL_C_CHAR, SQL_VARCHAR,
                                  params[i].length(), 0, (SQLCHAR*)params[i].c_str(),
                                  params[i].length(), nullptr);
            
            if (ret != SQL_SUCCESS && ret != SQL_SUCCESS_WITH_INFO) {
                std::cerr << "Bind parameter failed:\n" << getErrorMessage(hStmt, SQL_HANDLE_STMT) << std::endl;
                SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
                return false;
            }
        }

        ret = SQLExecute(hStmt);

        if (ret == SQL_SUCCESS || ret == SQL_SUCCESS_WITH_INFO) {
            SQLSMALLINT numCols;
            SQLNumResultCols(hStmt, &numCols);

            if (numCols > 0) {
                displayResults(numCols);
            } else {
                SQLLEN rowCount;
                SQLRowCount(hStmt, &rowCount);
                std::cout << "Query executed successfully. Rows affected: " << rowCount << std::endl;
            }

            SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
            hStmt = nullptr;
            return true;
        } else {
            std::cerr << "Query execution failed:\n" << getErrorMessage(hStmt, SQL_HANDLE_STMT) << std::endl;
            SQLFreeHandle(SQL_HANDLE_STMT, hStmt);
            hStmt = nullptr;
            return false;
        }
    }

    void disconnect() {
        if (connected) {
            SQLDisconnect(hDbc);
            connected = false;
            std::cout << "Disconnected from database" << std::endl;
        }
    }

    bool isConnected() const {
        return connected;
    }

private:
    void displayResults(SQLSMALLINT numCols) {
        std::vector<std::string> columnNames;
        std::vector<int> columnWidths;

        for (SQLSMALLINT i = 1; i <= numCols; i++) {
            SQLCHAR colName[256];
            SQLSMALLINT nameLen;
            SQLSMALLINT dataType;
            SQLULEN columnSize;

            SQLDescribeCol(hStmt, i, colName, sizeof(colName), &nameLen,
                          &dataType, &columnSize, nullptr, nullptr);

            std::string name((char*)colName);
            columnNames.push_back(name);
            columnWidths.push_back(std::max((int)name.length(), 15));
        }

        for (size_t i = 0; i < columnNames.size(); i++) {
            std::cout << std::left << std::setw(columnWidths[i]) << columnNames[i] << " | ";
        }
        std::cout << std::endl;

        for (size_t i = 0; i < columnNames.size(); i++) {
            std::cout << std::string(columnWidths[i], '-') << "-+-";
        }
        std::cout << std::endl;

        int rowCount = 0;
        while (SQLFetch(hStmt) == SQL_SUCCESS) {
            for (SQLSMALLINT i = 1; i <= numCols; i++) {
                SQLCHAR data[1024];
                SQLLEN indicator;

                SQLGetData(hStmt, i, SQL_C_CHAR, data, sizeof(data), &indicator);

                if (indicator == SQL_NULL_DATA) {
                    std::cout << std::left << std::setw(columnWidths[i - 1]) << "NULL" << " | ";
                } else {
                    std::cout << std::left << std::setw(columnWidths[i - 1]) << (char*)data << " | ";
                }
            }
            std::cout << std::endl;
            rowCount++;
        }

        std::cout << "\nTotal rows: " << rowCount << std::endl;
    }
};

void demonstrateSQLServer() {
    std::cout << "\n=== SQL Server Example ===" << std::endl;
    
    DatabaseConnection db;
    
    std::string server, database, username, password;
    
    std::cout << "Enter SQL Server name (e.g., localhost\\SQLEXPRESS): ";
    std::getline(std::cin, server);
    
    std::cout << "Enter database name: ";
    std::getline(std::cin, database);
    
    std::cout << "Enter username: ";
    std::getline(std::cin, username);
    
    std::cout << "Enter password: ";
    std::getline(std::cin, password);
    
    if (db.connect(server, database, username, password)) {
        std::string query;
        std::cout << "\nEnter SQL query: ";
        std::getline(std::cin, query);
        
        db.executeQuery(query);
    }
}

void demonstrateMySQL() {
    std::cout << "\n=== MySQL Example ===" << std::endl;
    
    DatabaseConnection db;
    
    std::string server, database, username, password;
    int port;
    
    std::cout << "Enter MySQL server (e.g., localhost): ";
    std::getline(std::cin, server);
    
    std::cout << "Enter port (default 3306): ";
    std::string portStr;
    std::getline(std::cin, portStr);
    port = portStr.empty() ? 3306 : std::stoi(portStr);
    
    std::cout << "Enter database name: ";
    std::getline(std::cin, database);
    
    std::cout << "Enter username: ";
    std::getline(std::cin, username);
    
    std::cout << "Enter password: ";
    std::getline(std::cin, password);
    
    if (db.connectMySQL(server, database, username, password, port)) {
        std::string query;
        std::cout << "\nEnter SQL query: ";
        std::getline(std::cin, query);
        
        db.executeQuery(query);
    }
}

void demonstratePreparedStatement() {
    std::cout << "\n=== Prepared Statement Example ===" << std::endl;
    
    DatabaseConnection db;
    
    if (db.connect("localhost\\SQLEXPRESS", "TestDB", "sa", "password")) {
        std::string query = "SELECT * FROM Users WHERE username = ? AND age > ?";
        std::vector<std::string> params = {"john_doe", "25"};
        
        std::cout << "Executing prepared query: " << query << std::endl;
        db.executePreparedQuery(query, params);
    }
}

int main() {
    std::cout << "C++ Database Connection Example" << std::endl;
    std::cout << "================================" << std::endl;
    
    std::cout << "\nSelect database type:" << std::endl;
    std::cout << "1. SQL Server" << std::endl;
    std::cout << "2. MySQL" << std::endl;
    std::cout << "3. PostgreSQL" << std::endl;
    std::cout << "4. Prepared Statement Demo" << std::endl;
    std::cout << "\nChoice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    switch (choice) {
        case 1:
            demonstrateSQLServer();
            break;
        case 2:
            demonstrateMySQL();
            break;
        case 3: {
            DatabaseConnection db;
            std::string server, database, username, password;
            int port;
            
            std::cout << "Enter PostgreSQL server: ";
            std::getline(std::cin, server);
            
            std::cout << "Enter port (default 5432): ";
            std::string portStr;
            std::getline(std::cin, portStr);
            port = portStr.empty() ? 5432 : std::stoi(portStr);
            
            std::cout << "Enter database name: ";
            std::getline(std::cin, database);
            
            std::cout << "Enter username: ";
            std::getline(std::cin, username);
            
            std::cout << "Enter password: ";
            std::getline(std::cin, password);
            
            if (db.connectPostgreSQL(server, database, username, password, port)) {
                std::string query;
                std::cout << "\nEnter SQL query: ";
                std::getline(std::cin, query);
                
                db.executeQuery(query);
            }
            break;
        }
        case 4:
            demonstratePreparedStatement();
            break;
        default:
            std::cout << "Invalid choice" << std::endl;
    }
    
    return 0;
}