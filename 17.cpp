// ============================================
// CONCURRENT BANKING SYSTEM SIMULATION
// ============================================

#include <iostream>
#include <thread>
#include <mutex>
#include <vector>
#include <map>
#include <random>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <atomic>
#include <condition_variable>
#include <algorithm>

// ============================================
// TRANSACTION TYPES
// ============================================

enum class TransactionType {
    DEPOSIT,
    WITHDRAWAL,
    TRANSFER,
    BALANCE_INQUIRY
};

struct Transaction {
    int id;
    TransactionType type;
    int accountId;
    int toAccountId;  // For transfers
    double amount;
    bool success;
    std::string errorMessage;
    std::chrono::steady_clock::time_point timestamp;
    
    Transaction() : id(0), type(TransactionType::DEPOSIT), accountId(0), 
                    toAccountId(0), amount(0.0), success(false) {
        timestamp = std::chrono::steady_clock::now();
    }
};

// ============================================
// THREAD-SAFE LOGGER
// ============================================

class Logger {
private:
    std::mutex mutex;
    
    std::string getTimestamp() {
        auto now = std::chrono::system_clock::now();
        auto time = std::chrono::system_clock::to_time_t(now);
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            now.time_since_epoch()) % 1000;
        
        std::ostringstream oss;
        oss << std::put_time(std::localtime(&time), "%H:%M:%S")
            << "." << std::setfill('0') << std::setw(3) << ms.count();
        return oss.str();
    }
    
public:
    void log(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex);
        std::cout << "[" << getTimestamp() << "] " << message << std::endl;
    }
    
    void logTransaction(int threadId, const Transaction& txn) {
        std::ostringstream oss;
        oss << "Thread-" << threadId << " | ";
        
        switch (txn.type) {
            case TransactionType::DEPOSIT:
                oss << "💰 DEPOSIT $" << std::fixed << std::setprecision(2) << txn.amount
                    << " to Account #" << txn.accountId;
                break;
            case TransactionType::WITHDRAWAL:
                oss << "💸 WITHDRAWAL $" << std::fixed << std::setprecision(2) << txn.amount
                    << " from Account #" << txn.accountId;
                break;
            case TransactionType::TRANSFER:
                oss << "🔄 TRANSFER $" << std::fixed << std::setprecision(2) << txn.amount
                    << " from Account #" << txn.accountId << " to #" << txn.toAccountId;
                break;
            case TransactionType::BALANCE_INQUIRY:
                oss << "📊 BALANCE INQUIRY for Account #" << txn.accountId;
                break;
        }
        
        if (txn.success) {
            oss << " ✅";
        } else {
            oss << " ❌ (" << txn.errorMessage << ")";
        }
        
        log(oss.str());
    }
};

// ============================================
// BANK ACCOUNT
// ============================================

class BankAccount {
private:
    int accountId;
    std::string ownerName;
    double balance;
    mutable std::mutex mutex;
    std::vector<Transaction> transactionHistory;
    
public:
    BankAccount(int id, const std::string& owner, double initialBalance = 0.0)
        : accountId(id), ownerName(owner), balance(initialBalance) {}
    
    int getId() const { return accountId; }
    std::string getOwner() const { return ownerName; }
    
    double getBalance() const {
        std::lock_guard<std::mutex> lock(mutex);
        return balance;
    }
    
    bool deposit(double amount, Transaction& txn) {
        if (amount <= 0) {
            txn.success = false;
            txn.errorMessage = "Invalid amount";
            return false;
        }
        
        std::lock_guard<std::mutex> lock(mutex);
        balance += amount;
        txn.success = true;
        transactionHistory.push_back(txn);
        return true;
    }
    
    bool withdraw(double amount, Transaction& txn) {
        if (amount <= 0) {
            txn.success = false;
            txn.errorMessage = "Invalid amount";
            return false;
        }
        
        std::lock_guard<std::mutex> lock(mutex);
        
        if (balance < amount) {
            txn.success = false;
            txn.errorMessage = "Insufficient funds";
            return false;
        }
        
        balance -= amount;
        txn.success = true;
        transactionHistory.push_back(txn);
        return true;
    }
    
    std::mutex& getMutex() {
        return mutex;
    }
    
    void addTransaction(const Transaction& txn) {
        // Assumes mutex is already locked
        transactionHistory.push_back(txn);
    }
    
    void printStatement() const {
        std::lock_guard<std::mutex> lock(mutex);
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║  Account Statement - Account #" << std::setw(4) << accountId << "          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "Owner: " << ownerName << std::endl;
        std::cout << "Current Balance: $" << std::fixed << std::setprecision(2) << balance << std::endl;
        std::cout << "Transaction Count: " << transactionHistory.size() << std::endl;
        std::cout << std::endl;
    }
};

// ============================================
// BANK SYSTEM
// ============================================

class BankingSystem {
private:
    std::map<int, std::shared_ptr<BankAccount>> accounts;
    std::mutex accountsMutex;
    std::atomic<int> nextTransactionId;
    Logger logger;
    
    std::vector<Transaction> allTransactions;
    std::mutex transactionsMutex;
    
public:
    BankingSystem() : nextTransactionId(1) {}
    
    void createAccount(int accountId, const std::string& owner, double initialBalance = 0.0) {
        std::lock_guard<std::mutex> lock(accountsMutex);
        accounts[accountId] = std::make_shared<BankAccount>(accountId, owner, initialBalance);
        logger.log("🏦 Account #" + std::to_string(accountId) + " created for " + owner + 
                   " with initial balance $" + std::to_string(initialBalance));
    }
    
    std::shared_ptr<BankAccount> getAccount(int accountId) {
        std::lock_guard<std::mutex> lock(accountsMutex);
        auto it = accounts.find(accountId);
        if (it != accounts.end()) {
            return it->second;
        }
        return nullptr;
    }
    
    bool deposit(int threadId, int accountId, double amount) {
        auto account = getAccount(accountId);
        if (!account) {
            logger.log("Thread-" + std::to_string(threadId) + " | Account #" + 
                      std::to_string(accountId) + " not found ❌");
            return false;
        }
        
        Transaction txn;
        txn.id = nextTransactionId++;
        txn.type = TransactionType::DEPOSIT;
        txn.accountId = accountId;
        txn.amount = amount;
        
        bool success = account->deposit(amount, txn);
        logger.logTransaction(threadId, txn);
        
        {
            std::lock_guard<std::mutex> lock(transactionsMutex);
            allTransactions.push_back(txn);
        }
        
        return success;
    }
    
    bool withdraw(int threadId, int accountId, double amount) {
        auto account = getAccount(accountId);
        if (!account) {
            logger.log("Thread-" + std::to_string(threadId) + " | Account #" + 
                      std::to_string(accountId) + " not found ❌");
            return false;
        }
        
        Transaction txn;
        txn.id = nextTransactionId++;
        txn.type = TransactionType::WITHDRAWAL;
        txn.accountId = accountId;
        txn.amount = amount;
        
        bool success = account->withdraw(amount, txn);
        logger.logTransaction(threadId, txn);
        
        {
            std::lock_guard<std::mutex> lock(transactionsMutex);
            allTransactions.push_back(txn);
        }
        
        return success;
    }
    
    bool transfer(int threadId, int fromAccountId, int toAccountId, double amount) {
        if (fromAccountId == toAccountId) {
            logger.log("Thread-" + std::to_string(threadId) + 
                      " | Cannot transfer to same account ❌");
            return false;
        }
        
        auto fromAccount = getAccount(fromAccountId);
        auto toAccount = getAccount(toAccountId);
        
        if (!fromAccount || !toAccount) {
            logger.log("Thread-" + std::to_string(threadId) + " | Account not found ❌");
            return false;
        }
        
        // Lock both accounts in a consistent order to prevent deadlock
        std::mutex& firstMutex = (fromAccountId < toAccountId) ? 
            fromAccount->getMutex() : toAccount->getMutex();
        std::mutex& secondMutex = (fromAccountId < toAccountId) ? 
            toAccount->getMutex() : fromAccount->getMutex();
        
        std::lock_guard<std::mutex> lock1(firstMutex);
        std::lock_guard<std::mutex> lock2(secondMutex);
        
        Transaction txn;
        txn.id = nextTransactionId++;
        txn.type = TransactionType::TRANSFER;
        txn.accountId = fromAccountId;
        txn.toAccountId = toAccountId;
        txn.amount = amount;
        
        // Perform withdrawal
        Transaction withdrawTxn = txn;
        withdrawTxn.type = TransactionType::WITHDRAWAL;
        
        if (!fromAccount->withdraw(amount, withdrawTxn)) {
            txn.success = false;
            txn.errorMessage = withdrawTxn.errorMessage;
            logger.logTransaction(threadId, txn);
            return false;
        }
        
        // Perform deposit
        Transaction depositTxn = txn;
        depositTxn.type = TransactionType::DEPOSIT;
        depositTxn.accountId = toAccountId;
        toAccount->deposit(amount, depositTxn);
        
        txn.success = true;
        logger.logTransaction(threadId, txn);
        
        {
            std::lock_guard<std::mutex> lock(transactionsMutex);
            allTransactions.push_back(txn);
        }
        
        return true;
    }
    
    double getBalance(int accountId) {
        auto account = getAccount(accountId);
        if (!account) return -1.0;
        return account->getBalance();
    }
    
    void printAllAccounts() {
        std::lock_guard<std::mutex> lock(accountsMutex);
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           ALL ACCOUNTS SUMMARY                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << std::left << std::setw(12) << "Account ID"
                  << std::setw(20) << "Owner"
                  << std::right << std::setw(15) << "Balance" << std::endl;
        std::cout << std::string(47, '-') << std::endl;
        
        double totalBalance = 0.0;
        
        for (const auto& pair : accounts) {
            auto account = pair.second;
            double balance = account->getBalance();
            totalBalance += balance;
            
            std::cout << std::left << std::setw(12) << account->getId()
                      << std::setw(20) << account->getOwner()
                      << std::right << std::setw(14) << std::fixed << std::setprecision(2) 
                      << balance << std::endl;
        }
        
        std::cout << std::string(47, '-') << std::endl;
        std::cout << std::left << std::setw(32) << "TOTAL:"
                  << std::right << std::setw(14) << totalBalance << std::endl;
        std::cout << std::endl;
    }
    
    void printStatistics() {
        std::lock_guard<std::mutex> lock(transactionsMutex);
        
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║         TRANSACTION STATISTICS                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        int deposits = 0, withdrawals = 0, transfers = 0;
        int successful = 0, failed = 0;
        double totalDeposited = 0.0, totalWithdrawn = 0.0, totalTransferred = 0.0;
        
        for (const auto& txn : allTransactions) {
            if (txn.success) {
                successful++;
                
                switch (txn.type) {
                    case TransactionType::DEPOSIT:
                        deposits++;
                        totalDeposited += txn.amount;
                        break;
                    case TransactionType::WITHDRAWAL:
                        withdrawals++;
                        totalWithdrawn += txn.amount;
                        break;
                    case TransactionType::TRANSFER:
                        transfers++;
                        totalTransferred += txn.amount;
                        break;
                    default:
                        break;
                }
            } else {
                failed++;
            }
        }
        
        std::cout << "Total Transactions: " << allTransactions.size() << std::endl;
        std::cout << "  Successful: " << successful << " ✅" << std::endl;
        std::cout << "  Failed: " << failed << " ❌" << std::endl;
        std::cout << "\n";
        
        std::cout << "Transaction Breakdown:" << std::endl;
        std::cout << "  Deposits: " << deposits << " (Total: $" << std::fixed 
                  << std::setprecision(2) << totalDeposited << ")" << std::endl;
        std::cout << "  Withdrawals: " << withdrawals << " (Total: $" 
                  << totalWithdrawn << ")" << std::endl;
        std::cout << "  Transfers: " << transfers << " (Total: $" 
                  << totalTransferred << ")" << std::endl;
        std::cout << "\n";
    }
};

// ============================================
// CUSTOMER SIMULATION
// ============================================

void customerThread(int threadId, BankingSystem& bank, int numOperations) {
    std::random_device rd;
    std::mt19937 gen(rd() + threadId);
    std::uniform_int_distribution<> opDist(0, 2);  // 0=deposit, 1=withdraw, 2=transfer
    std::uniform_int_distribution<> accountDist(1, 5);
    std::uniform_real_distribution<> amountDist(10.0, 500.0);
    std::uniform_int_distribution<> delayDist(50, 200);
    
    for (int i = 0; i < numOperations; i++) {
        int operation = opDist(gen);
        int accountId = accountDist(gen);
        double amount = amountDist(gen);
        
        switch (operation) {
            case 0:  // Deposit
                bank.deposit(threadId, accountId, amount);
                break;
                
            case 1:  // Withdrawal
                bank.withdraw(threadId, accountId, amount);
                break;
                
            case 2:  // Transfer
                {
                    int toAccountId = accountDist(gen);
                    while (toAccountId == accountId) {
                        toAccountId = accountDist(gen);
                    }
                    bank.transfer(threadId, accountId, toAccountId, amount);
                }
                break;
        }
        
        // Simulate thinking time
        std::this_thread::sleep_for(std::chrono::milliseconds(delayDist(gen)));
    }
}

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicOperations() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Banking Operations             ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BankingSystem bank;
    
    // Create accounts
    bank.createAccount(1, "Alice Johnson", 1000.0);
    bank.createAccount(2, "Bob Smith", 1500.0);
    bank.createAccount(3, "Charlie Brown", 2000.0);
    
    std::cout << "\n--- Initial State ---" << std::endl;
    bank.printAllAccounts();
    
    // Perform operations
    bank.deposit(0, 1, 500.0);
    bank.withdraw(0, 2, 200.0);
    bank.transfer(0, 3, 1, 300.0);
    
    std::cout << "\n--- Final State ---" << std::endl;
    bank.printAllAccounts();
    bank.printStatistics();
}

void demo2_concurrentOperations() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Concurrent Operations (5 Threads)    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BankingSystem bank;
    
    // Create accounts
    bank.createAccount(1, "Alice Johnson", 5000.0);
    bank.createAccount(2, "Bob Smith", 5000.0);
    bank.createAccount(3, "Charlie Brown", 5000.0);
    bank.createAccount(4, "Diana Prince", 5000.0);
    bank.createAccount(5, "Eve Adams", 5000.0);
    
    std::cout << "\n--- Initial State ---" << std::endl;
    bank.printAllAccounts();
    
    std::cout << "\n--- Starting Concurrent Operations ---" << std::endl;
    
    // Launch customer threads
    std::vector<std::thread> threads;
    const int NUM_THREADS = 5;
    const int OPERATIONS_PER_THREAD = 10;
    
    for (int i = 0; i < NUM_THREADS; i++) {
        threads.emplace_back(customerThread, i, std::ref(bank), OPERATIONS_PER_THREAD);
    }
    
    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }
    
    std::cout << "\n--- Final State ---" << std::endl;
    bank.printAllAccounts();
    bank.printStatistics();
}

void demo3_stressTest() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Stress Test (10 Threads, 50 Ops)    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BankingSystem bank;
    
    // Create accounts
    for (int i = 1; i <= 5; i++) {
        bank.createAccount(i, "Account Holder " + std::to_string(i), 10000.0);
    }
    
    std::cout << "\n--- Initial State ---" << std::endl;
    bank.printAllAccounts();
    
    auto startTime = std::chrono::steady_clock::now();
    
    // Launch customer threads
    std::vector<std::thread> threads;
    const int NUM_THREADS = 10;
    const int OPERATIONS_PER_THREAD = 50;
    
    for (int i = 0; i < NUM_THREADS; i++) {
        threads.emplace_back(customerThread, i, std::ref(bank), OPERATIONS_PER_THREAD);
    }
    
    // Wait for all threads to complete
    for (auto& thread : threads) {
        thread.join();
    }
    
    auto endTime = std::chrono::steady_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
    
    std::cout << "\n--- Final State ---" << std::endl;
    bank.printAllAccounts();
    bank.printStatistics();
    
    std::cout << "⏱️  Total execution time: " << duration.count() << " ms" << std::endl;
    std::cout << "📊 Throughput: " << (NUM_THREADS * OPERATIONS_PER_THREAD * 1000.0 / duration.count()) 
              << " transactions/second" << std::endl;
    std::cout << "\n";
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      CONCURRENT BANKING SYSTEM SIMULATION      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicOperations();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo2_concurrentOperations();
    std::this_thread::sleep_for(std::chrono::seconds(1));
    
    demo3_stressTest();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}
