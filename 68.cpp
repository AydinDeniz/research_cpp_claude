#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iomanip>
#include <ctime>
#include <algorithm>
#include <numeric>
#include <map>
#include <chrono>
#include <cmath>

using namespace std::chrono;


// ============================================================================
// CSV ANALYZER
// ============================================================================

class CSVAnalyzer {
private:
    std::string filename;
    std::vector<std::vector<double>> data;
    std::vector<std::string> headers;
    bool hasHeaders;
    
    std::vector<std::string> splitLine(const std::string& line, char delimiter = ',') {
        std::vector<std::string> tokens;
        std::stringstream ss(line);
        std::string token;
        
        while (std::getline(ss, token, delimiter)) {
            // Trim whitespace
            token.erase(0, token.find_first_not_of(" \t"));
            token.erase(token.find_last_not_of(" \t") + 1);
            tokens.push_back(token);
        }
        
        return tokens;
    }
    
    bool isNumeric(const std::string& str) {
        if (str.empty()) return false;
        
        try {
            std::stod(str);
            return true;
        } catch (...) {
            return false;
        }
    }
    
public:
    CSVAnalyzer(const std::string& file, bool withHeaders = true) 
        : filename(file), hasHeaders(withHeaders) {}
    
    bool loadCSV(char delimiter = ',') {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "Error: Cannot open CSV file: " << filename << std::endl;
            return false;
        }
        
        data.clear();
        headers.clear();
        
        std::string line;
        bool firstLine = true;
        int lineNumber = 0;
        
        while (std::getline(file, line)) {
            lineNumber++;
            
            if (line.empty()) continue;
            
            auto tokens = splitLine(line, delimiter);
            
            if (firstLine && hasHeaders) {
                headers = tokens;
                firstLine = false;
                continue;
            }
            
            // Convert to numeric data
            std::vector<double> row;
            bool validRow = true;
            
            for (const auto& token : tokens) {
                if (isNumeric(token)) {
                    row.push_back(std::stod(token));
                } else {
                    std::cerr << "Warning: Non-numeric value at line " 
                             << lineNumber << ": " << token << std::endl;
                    validRow = false;
                    break;
                }
            }
            
            if (validRow && !row.empty()) {
                data.push_back(row);
            }
        }
        
        file.close();
        
        // Generate default headers if not provided
        if (headers.empty() && !data.empty()) {
            for (size_t i = 0; i < data[0].size(); i++) {
                headers.push_back("Column" + std::to_string(i + 1));
            }
        }
        
        return !data.empty();
    }
    
    void printData() const {
        if (data.empty()) {
            std::cout << "No data loaded." << std::endl;
            return;
        }
        
        std::cout << "\n=== CSV Data ===" << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        // Print headers
        for (size_t i = 0; i < headers.size(); i++) {
            std::cout << std::setw(12) << headers[i];
        }
        std::cout << std::endl;
        std::cout << std::string(80, '-') << std::endl;
        
        // Print data
        for (const auto& row : data) {
            for (const auto& value : row) {
                std::cout << std::setw(12) << std::fixed << std::setprecision(2) 
                         << value;
            }
            std::cout << std::endl;
        }
        
        std::cout << std::string(80, '-') << std::endl;
        std::cout << "Rows: " << data.size() << ", Columns: " << headers.size() 
                 << std::endl;
    }
    
    std::vector<double> getColumnAverages() const {
        std::vector<double> averages;
        
        if (data.empty()) return averages;
        
        size_t numCols = data[0].size();
        
        for (size_t col = 0; col < numCols; col++) {
            double sum = 0.0;
            int count = 0;
            
            for (const auto& row : data) {
                if (col < row.size()) {
                    sum += row[col];
                    count++;
                }
            }
            
            averages.push_back(count > 0 ? sum / count : 0.0);
        }
        
        return averages;
    }
    
    void printColumnAverages() const {
        auto averages = getColumnAverages();
        
        if (averages.empty()) {
            std::cout << "No data to calculate averages." << std::endl;
            return;
        }
        
        std::cout << "\n=== Column Averages ===" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        for (size_t i = 0; i < averages.size(); i++) {
            std::cout << std::left << std::setw(20) << headers[i] << ": "
                     << std::fixed << std::setprecision(2) << averages[i] 
                     << std::endl;
        }
        
        std::cout << std::string(60, '-') << std::endl;
    }
    
    std::vector<double> getColumnSums() const {
        std::vector<double> sums;
        
        if (data.empty()) return sums;
        
        size_t numCols = data[0].size();
        
        for (size_t col = 0; col < numCols; col++) {
            double sum = 0.0;
            
            for (const auto& row : data) {
                if (col < row.size()) {
                    sum += row[col];
                }
            }
            
            sums.push_back(sum);
        }
        
        return sums;
    }
    
    std::vector<double> getColumnMin() const {
        std::vector<double> mins;
        
        if (data.empty()) return mins;
        
        size_t numCols = data[0].size();
        
        for (size_t col = 0; col < numCols; col++) {
            double minVal = std::numeric_limits<double>::max();
            
            for (const auto& row : data) {
                if (col < row.size()) {
                    minVal = std::min(minVal, row[col]);
                }
            }
            
            mins.push_back(minVal);
        }
        
        return mins;
    }
    
    std::vector<double> getColumnMax() const {
        std::vector<double> maxs;
        
        if (data.empty()) return maxs;
        
        size_t numCols = data[0].size();
        
        for (size_t col = 0; col < numCols; col++) {
            double maxVal = std::numeric_limits<double>::lowest();
            
            for (const auto& row : data) {
                if (col < row.size()) {
                    maxVal = std::max(maxVal, row[col]);
                }
            }
            
            maxs.push_back(maxVal);
        }
        
        return maxs;
    }
    
    std::vector<double> getColumnStdDev() const {
        std::vector<double> stdDevs;
        auto averages = getColumnAverages();
        
        if (data.empty()) return stdDevs;
        
        size_t numCols = data[0].size();
        
        for (size_t col = 0; col < numCols; col++) {
            double sumSquaredDiff = 0.0;
            int count = 0;
            
            for (const auto& row : data) {
                if (col < row.size()) {
                    double diff = row[col] - averages[col];
                    sumSquaredDiff += diff * diff;
                    count++;
                }
            }
            
            stdDevs.push_back(count > 0 ? std::sqrt(sumSquaredDiff / count) : 0.0);
        }
        
        return stdDevs;
    }
    
    void printFullStatistics() const {
        if (data.empty()) {
            std::cout << "No data to analyze." << std::endl;
            return;
        }
        
        auto averages = getColumnAverages();
        auto sums = getColumnSums();
        auto mins = getColumnMin();
        auto maxs = getColumnMax();
        auto stdDevs = getColumnStdDev();
        
        std::cout << "\n=== Full Column Statistics ===" << std::endl;
        std::cout << std::string(100, '=') << std::endl;
        
        std::cout << std::left << std::setw(20) << "Column"
                 << std::setw(12) << "Count"
                 << std::setw(12) << "Sum"
                 << std::setw(12) << "Average"
                 << std::setw(12) << "Min"
                 << std::setw(12) << "Max"
                 << std::setw(12) << "Std Dev"
                 << std::endl;
        
        std::cout << std::string(100, '-') << std::endl;
        
        for (size_t i = 0; i < headers.size(); i++) {
            std::cout << std::left << std::setw(20) << headers[i]
                     << std::setw(12) << data.size()
                     << std::setw(12) << std::fixed << std::setprecision(2) << sums[i]
                     << std::setw(12) << std::fixed << std::setprecision(2) << averages[i]
                     << std::setw(12) << std::fixed << std::setprecision(2) << mins[i]
                     << std::setw(12) << std::fixed << std::setprecision(2) << maxs[i]
                     << std::setw(12) << std::fixed << std::setprecision(2) << stdDevs[i]
                     << std::endl;
        }
        
        std::cout << std::string(100, '=') << std::endl;
    }
    
    const std::vector<std::vector<double>>& getData() const {
        return data;
    }
    
    const std::vector<std::string>& getHeaders() const {
        return headers;
    }
};

// ============================================================================
// DEMONSTRATIONS
// ============================================================================

void demonstrateLogger() {
    std::cout << "=== Logger Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    Logger logger("app.log");
    
    std::cout << "Writing sample log entries..." << std::endl;
    
    logger.appendLog("Application started", Logger::INFO);
    logger.appendLog("Initializing database connection", Logger::DEBUG);
    logger.appendLog("Database connected successfully", Logger::INFO);
    logger.appendLog("Configuration file not found, using defaults", Logger::WARNING);
    logger.appendLog("User authentication successful", Logger::INFO);
    logger.appendLog("Failed to load resource: image.png", Logger::ERROR);
    logger.appendLog("Critical system error detected!", Logger::CRITICAL);
    
    std::cout << "Log entries written successfully!" << std::endl;
    
    logger.displayLog();
    logger.printStatistics();
}

void interactiveLogger() {
    std::cout << "\n=== Interactive Logger ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Enter log file name (default: app.log): ";
    std::string filename;
    std::getline(std::cin, filename);
    
    if (filename.empty()) {
        filename = "app.log";
    }
    
    Logger logger(filename);
    
    while (true) {
        std::cout << "\n1. Add log entry" << std::endl;
        std::cout << "2. Add log with timestamp" << std::endl;
        std::cout << "3. Add raw log" << std::endl;
        std::cout << "4. View log" << std::endl;
        std::cout << "5. View last N lines" << std::endl;
        std::cout << "6. Search log" << std::endl;
        std::cout << "7. Show statistics" << std::endl;
        std::cout << "8. Clear log" << std::endl;
        std::cout << "9. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 9) break;
        
        switch (choice) {
            case 1: {
                std::cout << "Enter log message: ";
                std::string message;
                std::getline(std::cin, message);
                
                std::cout << "Log level (0=DEBUG, 1=INFO, 2=WARNING, 3=ERROR, 4=CRITICAL): ";
                int level;
                std::cin >> level;
                std::cin.ignore();
                
                logger.appendLog(message, static_cast<Logger::LogLevel>(level));
                std::cout << "Log entry added!" << std::endl;
                break;
            }
            
            case 2: {
                std::cout << "Enter log message: ";
                std::string message;
                std::getline(std::cin, message);
                
                logger.appendLogWithTimestamp(message);
                std::cout << "Log entry added with timestamp!" << std::endl;
                break;
            }
            
            case 3: {
                std::cout << "Enter raw log text: ";
                std::string message;
                std::getline(std::cin, message);
                
                logger.appendRawLog(message);
                std::cout << "Raw log entry added!" << std::endl;
                break;
            }
            
            case 4:
                logger.displayLog();
                break;
                
            case 5: {
                std::cout << "Number of lines to display: ";
                int n;
                std::cin >> n;
                std::cin.ignore();
                
                logger.displayLog(n);
                break;
            }
            
            case 6: {
                std::cout << "Enter search keyword: ";
                std::string keyword;
                std::getline(std::cin, keyword);
                
                auto results = logger.searchLog(keyword);
                
                std::cout << "\nSearch Results (" << results.size() << " matches):" << std::endl;
                std::cout << std::string(60, '-') << std::endl;
                
                for (const auto& line : results) {
                    std::cout << line << std::endl;
                }
                break;
            }
            
            case 7:
                logger.printStatistics();
                break;
                
            case 8:
                logger.clearLog();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
}

void demonstrateCSVAnalyzer() {
    std::cout << "\n=== CSV Analyzer Demo ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create sample CSV file
    std::cout << "Creating sample CSV file..." << std::endl;
    
    std::ofstream csvFile("sample_data.csv");
    csvFile << "Product,Sales,Revenue,Profit,Units\n";
    csvFile << "Product A,1250.50,5000.00,1500.00,100\n";
    csvFile << "Product B,2340.75,8500.00,3200.00,150\n";
    csvFile << "Product C,890.25,3200.00,950.00,75\n";
    csvFile << "Product D,3450.00,12000.00,4500.00,200\n";
    csvFile << "Product E,1780.50,6500.00,2100.00,120\n";
    csvFile.close();
    
    std::cout << "Sample CSV created: sample_data.csv" << std::endl << std::endl;
    
    // Load and analyze
    CSVAnalyzer analyzer("sample_data.csv", true);
    
    if (analyzer.loadCSV()) {
        analyzer.printData();
        analyzer.printColumnAverages();
        analyzer.printFullStatistics();
    }
}

void interactiveCSVAnalyzer() {
    std::cout << "\n=== Interactive CSV Analyzer ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    std::cout << "Enter CSV file path: ";
    std::string filename;
    std::getline(std::cin, filename);
    
    std::cout << "Does the file have headers? (y/n): ";
    char hasHeaders;
    std::cin >> hasHeaders;
    std::cin.ignore();
    
    std::cout << "Enter delimiter (default: ,): ";
    std::string delimStr;
    std::getline(std::cin, delimStr);
    char delimiter = delimStr.empty() ? ',' : delimStr[0];
    
    CSVAnalyzer analyzer(filename, hasHeaders == 'y' || hasHeaders == 'Y');
    
    if (!analyzer.loadCSV(delimiter)) {
        std::cerr << "Failed to load CSV file!" << std::endl;
        return;
    }
    
    while (true) {
        std::cout << "\n1. View data" << std::endl;
        std::cout << "2. Show column averages" << std::endl;
        std::cout << "3. Show full statistics" << std::endl;
        std::cout << "4. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 4) break;
        
        switch (choice) {
            case 1:
                analyzer.printData();
                break;
                
            case 2:
                analyzer.printColumnAverages();
                break;
                
            case 3:
                analyzer.printFullStatistics();
                break;
                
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
    std::cout << "=== Logger & CSV Analyzer ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Command-line mode
    if (argc > 1) {
        std::string mode = argv[1];
        
        if (mode == "log" && argc >= 3) {
            Logger logger("app.log");
            std::string message = argv[2];
            
            Logger::LogLevel level = Logger::INFO;
            if (argc >= 4) {
                int levelInt = std::stoi(argv[3]);
                level = static_cast<Logger::LogLevel>(levelInt);
            }
            
            logger.appendLog(message, level);
            std::cout << "Log entry added!" << std::endl;
            return 0;
            
        } else if (mode == "csv" && argc >= 3) {
            CSVAnalyzer analyzer(argv[2], true);
            
            if (analyzer.loadCSV()) {
                analyzer.printData();
                analyzer.printColumnAverages();
            }
            return 0;
        }
    }
    
    // Interactive mode
    while (true) {
        std::cout << "\n=== Main Menu ===" << std::endl;
        std::cout << "1. Logger Demo" << std::endl;
        std::cout << "2. Interactive Logger" << std::endl;
        std::cout << "3. CSV Analyzer Demo" << std::endl;
        std::cout << "4. Interactive CSV Analyzer" << std::endl;
        std::cout << "5. Exit" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 5) break;
        
        switch (choice) {
            case 1:
                demonstrateLogger();
                break;
                
            case 2:
                interactiveLogger();
                break;
                
            case 3:
                demonstrateCSVAnalyzer();
                break;
                
            case 4:
                interactiveCSVAnalyzer();
                break;
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}