// ============================================
// MATRIX PATHFINDING - RECURSION & BACKTRACKING
// ============================================

#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <iomanip>

// ============================================
// PATH STRUCTURE
// ============================================

struct Point {
    int row;
    int col;
    
    Point(int r, int c) : row(r), col(c) {}
    
    bool operator==(const Point& other) const {
        return row == other.row && col == other.col;
    }
    
    friend std::ostream& operator<<(std::ostream& os, const Point& p) {
        os << "(" << p.row << "," << p.col << ")";
        return os;
    }
};

// ============================================
// MATRIX PATHFINDER CLASS
// ============================================

class MatrixPathfinder {
private:
    std::vector<std::vector<int>> matrix;
    std::vector<std::vector<Point>> allPaths;
    std::vector<Point> currentPath;
    std::vector<std::vector<bool>> visited;
    int rows, cols;
    
    // Direction vectors: Right, Down, Left, Up
    const int dx[4] = {0, 1, 0, -1};
    const int dy[4] = {1, 0, -1, 0};
    const std::string dirNames[4] = {"Right", "Down", "Left", "Up"};
    
    // Check if position is valid
    bool isValid(int row, int col) const {
        return row >= 0 && row < rows && col >= 0 && col < cols;
    }
    
    // Check if position is safe (not an obstacle)
    bool isSafe(int row, int col) const {
        return isValid(row, col) && matrix[row][col] != -1 && !visited[row][col];
    }
    
    // Backtracking function - 4 directions (Right, Down, Left, Up)
    void findPathsHelper4Dir(int row, int col) {
        // Base case: reached destination
        if (row == rows - 1 && col == cols - 1) {
            allPaths.push_back(currentPath);
            return;
        }
        
        // Try all 4 directions
        for (int i = 0; i < 4; i++) {
            int newRow = row + dx[i];
            int newCol = col + dy[i];
            
            if (isSafe(newRow, newCol)) {
                // Mark as visited
                visited[newRow][newCol] = true;
                currentPath.push_back(Point(newRow, newCol));
                
                // Recurse
                findPathsHelper4Dir(newRow, newCol);
                
                // Backtrack
                currentPath.pop_back();
                visited[newRow][newCol] = false;
            }
        }
    }
    
    // Backtracking function - 2 directions only (Right and Down)
    void findPathsHelper2Dir(int row, int col) {
        // Base case: reached destination
        if (row == rows - 1 && col == cols - 1) {
            allPaths.push_back(currentPath);
            return;
        }
        
        // Move right
        if (col + 1 < cols && matrix[row][col + 1] != -1) {
            currentPath.push_back(Point(row, col + 1));
            findPathsHelper2Dir(row, col + 1);
            currentPath.pop_back();
        }
        
        // Move down
        if (row + 1 < rows && matrix[row + 1][col] != -1) {
            currentPath.push_back(Point(row + 1, col));
            findPathsHelper2Dir(row + 1, col);
            currentPath.pop_back();
        }
    }
    
    // Find path with minimum sum
    void findMinSumPathHelper(int row, int col, int currentSum, 
                             std::vector<Point>& minPath, int& minSum) {
        // Base case: reached destination
        if (row == rows - 1 && col == cols - 1) {
            currentSum += matrix[row][col];
            if (currentSum < minSum) {
                minSum = currentSum;
                minPath = currentPath;
            }
            return;
        }
        
        currentSum += matrix[row][col];
        
        // Move right
        if (col + 1 < cols && matrix[row][col + 1] != -1) {
            currentPath.push_back(Point(row, col + 1));
            findMinSumPathHelper(row, col + 1, currentSum, minPath, minSum);
            currentPath.pop_back();
        }
        
        // Move down
        if (row + 1 < rows && matrix[row + 1][col] != -1) {
            currentPath.push_back(Point(row + 1, col));
            findMinSumPathHelper(row + 1, col, currentSum, minPath, minSum);
            currentPath.pop_back();
        }
    }
    
public:
    MatrixPathfinder(const std::vector<std::vector<int>>& mat) 
        : matrix(mat), rows(mat.size()), cols(mat[0].size()) {
        visited.resize(rows, std::vector<bool>(cols, false));
    }
    
    // Find all paths (Right and Down only)
    std::vector<std::vector<Point>> findAllPaths2Dir() {
        allPaths.clear();
        currentPath.clear();
        
        currentPath.push_back(Point(0, 0));
        findPathsHelper2Dir(0, 0);
        
        return allPaths;
    }
    
    // Find all paths (4 directions)
    std::vector<std::vector<Point>> findAllPaths4Dir() {
        allPaths.clear();
        currentPath.clear();
        visited.assign(rows, std::vector<bool>(cols, false));
        
        currentPath.push_back(Point(0, 0));
        visited[0][0] = true;
        findPathsHelper4Dir(0, 0);
        
        return allPaths;
    }
    
    // Find path with minimum sum
    std::vector<Point> findMinSumPath(int& minSum) {
        std::vector<Point> minPath;
        minSum = INT_MAX;
        currentPath.clear();
        
        currentPath.push_back(Point(0, 0));
        findMinSumPathHelper(0, 0, 0, minPath, minSum);
        
        return minPath;
    }
    
    // Count total number of paths
    int countPaths() {
        return countPathsHelper(0, 0);
    }
    
    int countPathsHelper(int row, int col) {
        // Base case: reached destination
        if (row == rows - 1 && col == cols - 1) {
            return 1;
        }
        
        // Out of bounds or obstacle
        if (!isValid(row, col) || matrix[row][col] == -1) {
            return 0;
        }
        
        // Count paths going right and down
        int rightPaths = countPathsHelper(row, col + 1);
        int downPaths = countPathsHelper(row + 1, col);
        
        return rightPaths + downPaths;
    }
    
    // Print matrix
    void printMatrix() const {
        std::cout << "\nMatrix:" << std::endl;
        std::cout << std::string(cols * 5 + 1, '-') << std::endl;
        
        for (int i = 0; i < rows; i++) {
            std::cout << "|";
            for (int j = 0; j < cols; j++) {
                if (matrix[i][j] == -1) {
                    std::cout << " ███";
                } else {
                    std::cout << std::setw(4) << matrix[i][j];
                }
                std::cout << "|";
            }
            std::cout << std::endl;
            std::cout << std::string(cols * 5 + 1, '-') << std::endl;
        }
    }
    
    // Print path on matrix
    void printPathOnMatrix(const std::vector<Point>& path) const {
        std::vector<std::vector<char>> display(rows, std::vector<char>(cols, ' '));
        
        // Mark path
        for (size_t i = 0; i < path.size(); i++) {
            int r = path[i].row;
            int c = path[i].col;
            
            if (i == 0) {
                display[r][c] = 'S';  // Start
            } else if (i == path.size() - 1) {
                display[r][c] = 'E';  // End
            } else {
                display[r][c] = '*';  // Path
            }
        }
        
        std::cout << std::string(cols * 5 + 1, '-') << std::endl;
        for (int i = 0; i < rows; i++) {
            std::cout << "|";
            for (int j = 0; j < cols; j++) {
                if (matrix[i][j] == -1) {
                    std::cout << " ███";
                } else if (display[i][j] != ' ') {
                    std::cout << "  " << display[i][j] << " ";
                } else {
                    std::cout << std::setw(4) << matrix[i][j];
                }
                std::cout << "|";
            }
            std::cout << std::endl;
            std::cout << std::string(cols * 5 + 1, '-') << std::endl;
        }
    }
    
    // Print all paths
    void printAllPaths(const std::vector<std::vector<Point>>& paths) const {
        std::cout << "\nTotal paths found: " << paths.size() << std::endl;
        std::cout << std::endl;
        
        for (size_t i = 0; i < paths.size(); i++) {
            std::cout << "Path " << (i + 1) << ": ";
            for (size_t j = 0; j < paths[i].size(); j++) {
                std::cout << paths[i][j];
                if (j < paths[i].size() - 1) {
                    std::cout << " → ";
                }
            }
            std::cout << std::endl;
        }
    }
    
    // Calculate path sum
    int calculatePathSum(const std::vector<Point>& path) const {
        int sum = 0;
        for (const auto& p : path) {
            sum += matrix[p.row][p.col];
        }
        return sum;
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_simplePath() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Simple 3x3 Matrix (Right & Down)    ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::vector<int>> matrix = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}
    };
    
    MatrixPathfinder pathfinder(matrix);
    pathfinder.printMatrix();
    
    auto paths = pathfinder.findAllPaths2Dir();
    pathfinder.printAllPaths(paths);
    
    std::cout << "\nPath 1 visualization:" << std::endl;
    pathfinder.printPathOnMatrix(paths[0]);
}

void demo2_withObstacles() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: 4x4 Matrix with Obstacles (-1)      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::vector<int>> matrix = {
        {1,  2,  3,  4},
        {5, -1,  6,  7},
        {8,  9, -1, 10},
        {11, 12, 13, 14}
    };
    
    MatrixPathfinder pathfinder(matrix);
    pathfinder.printMatrix();
    
    std::cout << "\nNote: -1 represents obstacles (blocked cells)" << std::endl;
    
    auto paths = pathfinder.findAllPaths2Dir();
    pathfinder.printAllPaths(paths);
    
    if (!paths.empty()) {
        std::cout << "\nFirst path visualization:" << std::endl;
        pathfinder.printPathOnMatrix(paths[0]);
    }
}

void demo3_fourDirections() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: 3x3 Matrix (All 4 Directions)       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::vector<int>> matrix = {
        {1, 2, 3},
        {4, 5, 6},
        {7, 8, 9}
    };
    
    MatrixPathfinder pathfinder(matrix);
    pathfinder.printMatrix();
    
    std::cout << "\nAllowing movement in all 4 directions (Right, Down, Left, Up)" << std::endl;
    std::cout << "Note: This can produce many more paths!" << std::endl;
    
    auto paths = pathfinder.findAllPaths4Dir();
    
    std::cout << "\nTotal paths found: " << paths.size() << std::endl;
    
    // Show first few paths
    int showCount = std::min(5, (int)paths.size());
    std::cout << "\nShowing first " << showCount << " paths:" << std::endl;
    
    for (int i = 0; i < showCount; i++) {
        std::cout << "\nPath " << (i + 1) << " (length: " << paths[i].size() << "): ";
        for (size_t j = 0; j < paths[i].size(); j++) {
            std::cout << paths[i][j];
            if (j < paths[i].size() - 1) {
                std::cout << " → ";
            }
        }
        std::cout << std::endl;
    }
}

void demo4_minSumPath() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Find Minimum Sum Path               ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::vector<int>> matrix = {
        {1, 3, 1, 5},
        {2, 1, 4, 2},
        {5, 3, 2, 1},
        {3, 2, 1, 2}
    };
    
    MatrixPathfinder pathfinder(matrix);
    pathfinder.printMatrix();
    
    int minSum;
    auto minPath = pathfinder.findMinSumPath(minSum);
    
    std::cout << "\nMinimum sum path: ";
    for (size_t i = 0; i < minPath.size(); i++) {
        std::cout << minPath[i];
        if (i < minPath.size() - 1) {
            std::cout << " → ";
        }
    }
    std::cout << std::endl;
    std::cout << "Minimum sum: " << minSum << std::endl;
    
    std::cout << "\nVisualization:" << std::endl;
    pathfinder.printPathOnMatrix(minPath);
}

void demo5_largeMatrix() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: 5x5 Matrix Path Count               ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::vector<int>> matrix = {
        {1,  2,  3,  4,  5},
        {6,  7,  8,  9, 10},
        {11, 12, 13, 14, 15},
        {16, 17, 18, 19, 20},
        {21, 22, 23, 24, 25}
    };
    
    MatrixPathfinder pathfinder(matrix);
    pathfinder.printMatrix();
    
    int totalPaths = pathfinder.countPaths();
    std::cout << "\nTotal number of paths (Right & Down only): " << totalPaths << std::endl;
    
    // Show a few sample paths
    auto paths = pathfinder.findAllPaths2Dir();
    
    std::cout << "\nSample paths:" << std::endl;
    for (int i = 0; i < std::min(3, (int)paths.size()); i++) {
        std::cout << "\nPath " << (i + 1) << ": ";
        for (size_t j = 0; j < paths[i].size(); j++) {
            std::cout << paths[i][j];
            if (j < paths[i].size() - 1) {
                std::cout << " → ";
            }
        }
        int sum = pathfinder.calculatePathSum(paths[i]);
        std::cout << " (Sum: " << sum << ")";
        std::cout << std::endl;
    }
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      MATRIX PATHFINDING WITH BACKTRACKING      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_simplePath();
    demo2_withObstacles();
    demo3_fourDirections();
    demo4_minSumPath();
    demo5_largeMatrix();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}