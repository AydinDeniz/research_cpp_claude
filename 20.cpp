// ============================================
// CSV STUDENT GRADE ANALYZER
// ============================================

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <iomanip>
#include <numeric>

// ============================================
// STUDENT STRUCTURE
// ============================================

struct Student {
    int id;
    std::string name;
    std::vector<double> grades;
    double average;
    int rank;
    char letterGrade;
    
    Student() : id(0), average(0.0), rank(0), letterGrade('F') {}
    
    void calculateAverage() {
        if (grades.empty()) {
            average = 0.0;
            return;
        }
        
        double sum = std::accumulate(grades.begin(), grades.end(), 0.0);
        average = sum / grades.size();
    }
    
    void assignLetterGrade() {
        if (average >= 90) letterGrade = 'A';
        else if (average >= 80) letterGrade = 'B';
        else if (average >= 70) letterGrade = 'C';
        else if (average >= 60) letterGrade = 'D';
        else letterGrade = 'F';
    }
    
    double getHighestGrade() const {
        if (grades.empty()) return 0.0;
        return *std::max_element(grades.begin(), grades.end());
    }
    
    double getLowestGrade() const {
        if (grades.empty()) return 0.0;
        return *std::min_element(grades.begin(), grades.end());
    }
    
    void print() const {
        std::cout << std::left << std::setw(6) << id
                  << std::setw(20) << name
                  << std::setw(10) << std::fixed << std::setprecision(2) << average
                  << std::setw(8) << letterGrade
                  << std::setw(6) << rank;
        
        std::cout << "  [";
        for (size_t i = 0; i < grades.size(); i++) {
            std::cout << std::fixed << std::setprecision(1) << grades[i];
            if (i < grades.size() - 1) std::cout << ", ";
        }
        std::cout << "]" << std::endl;
    }
};

// ============================================
// GRADE ANALYZER CLASS
// ============================================

class GradeAnalyzer {
private:
    std::vector<Student> students;
    std::vector<std::string> subjectNames;
    
    std::vector<std::string> splitString(const std::string& str, char delimiter) {
        std::vector<std::string> tokens;
        std::stringstream ss(str);
        std::string token;
        
        while (std::getline(ss, token, delimiter)) {
            // Trim whitespace
            token.erase(0, token.find_first_not_of(" \t\r\n"));
            token.erase(token.find_last_not_of(" \t\r\n") + 1);
            tokens.push_back(token);
        }
        
        return tokens;
    }
    
    void calculateRanks() {
        // Sort students by average (descending)
        std::vector<Student*> sortedStudents;
        for (auto& student : students) {
            sortedStudents.push_back(&student);
        }
        
        std::sort(sortedStudents.begin(), sortedStudents.end(),
                 [](const Student* a, const Student* b) {
                     return a->average > b->average;
                 });
        
        // Assign ranks
        for (size_t i = 0; i < sortedStudents.size(); i++) {
            sortedStudents[i]->rank = i + 1;
        }
    }
    
public:
    bool loadFromCSV(const std::string& filename) {
        std::ifstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Error: Could not open file '" << filename << "'" << std::endl;
            return false;
        }
        
        std::string line;
        bool isHeader = true;
        
        while (std::getline(file, line)) {
            if (line.empty()) continue;
            
            std::vector<std::string> tokens = splitString(line, ',');
            
            if (isHeader) {
                // First line is header: ID, Name, Subject1, Subject2, ...
                if (tokens.size() >= 3) {
                    for (size_t i = 2; i < tokens.size(); i++) {
                        subjectNames.push_back(tokens[i]);
                    }
                }
                isHeader = false;
                continue;
            }
            
            if (tokens.size() >= 3) {
                Student student;
                
                try {
                    student.id = std::stoi(tokens[0]);
                    student.name = tokens[1];
                    
                    for (size_t i = 2; i < tokens.size(); i++) {
                        student.grades.push_back(std::stod(tokens[i]));
                    }
                    
                    student.calculateAverage();
                    student.assignLetterGrade();
                    
                    students.push_back(student);
                } catch (const std::exception& e) {
                    std::cerr << "⚠️  Warning: Skipping invalid line: " << line << std::endl;
                }
            }
        }
        
        file.close();
        
        calculateRanks();
        
        std::cout << "✅ Loaded " << students.size() << " students" << std::endl;
        return true;
    }
    
    void displayAllStudents() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    STUDENT GRADE REPORT                        ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        std::cout << std::left << std::setw(6) << "ID"
                  << std::setw(20) << "Name"
                  << std::setw(10) << "Average"
                  << std::setw(8) << "Grade"
                  << std::setw(6) << "Rank"
                  << "  Grades" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        for (const auto& student : students) {
            student.print();
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
    void displayTopStudents(int count = 5) const {
        std::cout << "\n🏆 TOP " << count << " STUDENTS:" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        std::vector<const Student*> sorted;
        for (const auto& student : students) {
            sorted.push_back(&student);
        }
        
        std::sort(sorted.begin(), sorted.end(),
                 [](const Student* a, const Student* b) {
                     return a->average > b->average;
                 });
        
        for (int i = 0; i < std::min(count, (int)sorted.size()); i++) {
            std::cout << "  " << (i + 1) << ". " << sorted[i]->name 
                      << " - Average: " << std::fixed << std::setprecision(2) 
                      << sorted[i]->average << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
    void displayClassStatistics() const {
        if (students.empty()) {
            std::cout << "⚠️  No student data available" << std::endl;
            return;
        }
        
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    CLASS STATISTICS                            ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        // Overall statistics
        double totalAvg = 0.0;
        double highestAvg = students[0].average;
        double lowestAvg = students[0].average;
        
        std::map<char, int> gradeDistribution;
        
        for (const auto& student : students) {
            totalAvg += student.average;
            highestAvg = std::max(highestAvg, student.average);
            lowestAvg = std::min(lowestAvg, student.average);
            gradeDistribution[student.letterGrade]++;
        }
        
        double classAverage = totalAvg / students.size();
        
        std::cout << "📊 Overall Statistics:" << std::endl;
        std::cout << "  Total students: " << students.size() << std::endl;
        std::cout << "  Class average: " << std::fixed << std::setprecision(2) 
                  << classAverage << std::endl;
        std::cout << "  Highest average: " << highestAvg << std::endl;
        std::cout << "  Lowest average: " << lowestAvg << std::endl;
        
        std::cout << "\n📈 Grade Distribution:" << std::endl;
        for (char grade : {'A', 'B', 'C', 'D', 'F'}) {
            int count = gradeDistribution[grade];
            double percentage = (count * 100.0) / students.size();
            
            std::cout << "  " << grade << ": " << std::setw(3) << count 
                      << " students (" << std::fixed << std::setprecision(1) 
                      << percentage << "%) ";
            
            // Visual bar
            int barLength = (int)(percentage / 2);
            std::cout << "[" << std::string(barLength, '█') 
                      << std::string(50 - barLength, ' ') << "]" << std::endl;
        }
        
        // Subject-wise statistics
        if (!subjectNames.empty()) {
            std::cout << "\n📚 Subject-wise Averages:" << std::endl;
            
            for (size_t i = 0; i < subjectNames.size(); i++) {
                double subjectTotal = 0.0;
                int count = 0;
                
                for (const auto& student : students) {
                    if (i < student.grades.size()) {
                        subjectTotal += student.grades[i];
                        count++;
                    }
                }
                
                if (count > 0) {
                    std::cout << "  " << std::left << std::setw(20) << subjectNames[i] 
                              << ": " << std::fixed << std::setprecision(2) 
                              << (subjectTotal / count) << std::endl;
                }
            }
        }
        
        std::cout << std::endl;
    }
    
    void searchStudent(const std::string& name) const {
        std::cout << "\n🔍 Search Results for '" << name << "':" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        bool found = false;
        
        for (const auto& student : students) {
            if (student.name.find(name) != std::string::npos) {
                student.print();
                found = true;
            }
        }
        
        if (!found) {
            std::cout << "❌ No students found matching '" << name << "'" << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
    void displayStudentsByGrade(char grade) const {
        std::cout << "\n📋 Students with grade '" << grade << "':" << std::endl;
        std::cout << std::string(80, '─') << std::endl;
        
        int count = 0;
        
        for (const auto& student : students) {
            if (student.letterGrade == grade) {
                student.print();
                count++;
            }
        }
        
        if (count == 0) {
            std::cout << "❌ No students found with grade '" << grade << "'" << std::endl;
        } else {
            std::cout << "\nTotal: " << count << " student(s)" << std::endl;
        }
        
        std::cout << std::string(80, '─') << std::endl;
    }
    
    void exportReport(const std::string& filename) const {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Error: Could not create report file" << std::endl;
            return;
        }
        
        file << "STUDENT GRADE REPORT" << std::endl;
        file << std::string(80, '=') << std::endl;
        file << std::endl;
        
        file << std::left << std::setw(6) << "ID"
             << std::setw(20) << "Name"
             << std::setw(10) << "Average"
             << std::setw(8) << "Grade"
             << std::setw(6) << "Rank" << std::endl;
        file << std::string(80, '-') << std::endl;
        
        for (const auto& student : students) {
            file << std::left << std::setw(6) << student.id
                 << std::setw(20) << student.name
                 << std::setw(10) << std::fixed << std::setprecision(2) << student.average
                 << std::setw(8) << student.letterGrade
                 << std::setw(6) << student.rank << std::endl;
        }
        
        file.close();
        
        std::cout << "✅ Report exported to: " << filename << std::endl;
    }
    
    void createSampleCSV(const std::string& filename) {
        std::ofstream file(filename);
        
        if (!file.is_open()) {
            std::cerr << "❌ Error: Could not create sample file" << std::endl;
            return;
        }
        
        file << "ID,Name,Math,Physics,Chemistry,English,History" << std::endl;
        file << "101,Alice Johnson,95,88,92,85,90" << std::endl;
        file << "102,Bob Smith,78,82,75,88,80" << std::endl;
        file << "103,Charlie Brown,92,95,89,91,94" << std::endl;
        file << "104,Diana Prince,88,90,87,92,89" << std::endl;
        file << "105,Edward Norton,65,70,68,72,75" << std::endl;
        file << "106,Fiona Green,98,96,99,95,97" << std::endl;
        file << "107,George Wilson,72,75,78,70,73" << std::endl;
        file << "108,Hannah Lee,85,88,83,87,86" << std::endl;
        file << "109,Ian Cooper,91,89,93,88,90" << std::endl;
        file << "110,Julia Martinez,80,84,82,85,81" << std::endl;
        
        file.close();
        
        std::cout << "✅ Sample CSV created: " << filename << std::endl;
    }
};

// ============================================
// INTERACTIVE MENU
// ============================================

class InteractiveGradeAnalyzer {
private:
    GradeAnalyzer analyzer;
    bool dataLoaded;
    
    void printMenu() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      STUDENT GRADE ANALYZER                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "  1. Load CSV file" << std::endl;
        std::cout << "  2. Display all students" << std::endl;
        std::cout << "  3. Display top students" << std::endl;
        std::cout << "  4. Display class statistics" << std::endl;
        std::cout << "  5. Search student by name" << std::endl;
        std::cout << "  6. Display students by grade" << std::endl;
        std::cout << "  7. Export report" << std::endl;
        std::cout << "  8. Create sample CSV" << std::endl;
        std::cout << "  9. Exit" << std::endl;
        std::cout << "\nEnter your choice: ";
    }
    
public:
    InteractiveGradeAnalyzer() : dataLoaded(false) {}
    
    void run() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      STUDENT GRADE ANALYZER                    ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        
        while (true) {
            printMenu();
            
            int choice;
            std::cin >> choice;
            std::cin.ignore();
            
            switch (choice) {
                case 1: {
                    std::cout << "\n📁 Enter CSV filename: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    
                    if (analyzer.loadFromCSV(filename)) {
                        dataLoaded = true;
                    }
                    break;
                }
                
                case 2:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        analyzer.displayAllStudents();
                    }
                    break;
                
                case 3:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        std::cout << "\n🔢 How many top students to display? ";
                        int count;
                        std::cin >> count;
                        std::cin.ignore();
                        analyzer.displayTopStudents(count);
                    }
                    break;
                
                case 4:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        analyzer.displayClassStatistics();
                    }
                    break;
                
                case 5:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        std::cout << "\n🔍 Enter student name to search: ";
                        std::string name;
                        std::getline(std::cin, name);
                        analyzer.searchStudent(name);
                    }
                    break;
                
                case 6:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        std::cout << "\n📊 Enter grade (A/B/C/D/F): ";
                        char grade;
                        std::cin >> grade;
                        std::cin.ignore();
                        analyzer.displayStudentsByGrade(toupper(grade));
                    }
                    break;
                
                case 7:
                    if (!dataLoaded) {
                        std::cout << "⚠️  Please load data first!" << std::endl;
                    } else {
                        std::cout << "\n📄 Enter report filename: ";
                        std::string filename;
                        std::getline(std::cin, filename);
                        analyzer.exportReport(filename);
                    }
                    break;
                
                case 8: {
                    std::cout << "\n📝 Enter filename for sample CSV: ";
                    std::string filename;
                    std::getline(std::cin, filename);
                    analyzer.createSampleCSV(filename);
                    break;
                }
                
                case 9:
                    std::cout << "\n👋 Goodbye!" << std::endl;
                    return;
                
                default:
                    std::cout << "❌ Invalid choice!" << std::endl;
            }
        }
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    InteractiveGradeAnalyzer app;
    app.run();
    
    return 0;
}