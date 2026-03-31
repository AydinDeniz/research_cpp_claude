#include <iostream>
#include <vector>
#include <stdexcept>
#include <iomanip>
#include <cmath>
#include <random>
#include <functional>
#include <sstream>
#include <algorithm>

template<typename T>
class Matrix {
private:
    std::vector<std::vector<T>> data;
    size_t rows;
    size_t cols;
    
public:
    // Constructors
    Matrix() : rows(0), cols(0) {}
    
    Matrix(size_t r, size_t c, T initialValue = T())
        : rows(r), cols(c), data(r, std::vector<T>(c, initialValue)) {
        if (r == 0 || c == 0) {
            throw std::invalid_argument("Matrix dimensions must be positive");
        }
    }
    
    Matrix(const std::vector<std::vector<T>>& values)
        : data(values), rows(values.size()), cols(values.empty() ? 0 : values[0].size()) {
        if (rows == 0 || cols == 0) {
            throw std::invalid_argument("Matrix cannot be empty");
        }
        
        // Verify all rows have same length
        for (const auto& row : data) {
            if (row.size() != cols) {
                throw std::invalid_argument("All rows must have the same length");
            }
        }
    }
    
    Matrix(std::initializer_list<std::initializer_list<T>> list) {
        rows = list.size();
        if (rows == 0) {
            throw std::invalid_argument("Matrix cannot be empty");
        }
        
        cols = list.begin()->size();
        if (cols == 0) {
            throw std::invalid_argument("Matrix cannot be empty");
        }
        
        data.reserve(rows);
        for (const auto& row : list) {
            if (row.size() != cols) {
                throw std::invalid_argument("All rows must have the same length");
            }
            data.emplace_back(row);
        }
    }
    
    // Copy constructor
    Matrix(const Matrix& other)
        : data(other.data), rows(other.rows), cols(other.cols) {}
    
    // Move constructor
    Matrix(Matrix&& other) noexcept
        : data(std::move(other.data)), rows(other.rows), cols(other.cols) {
        other.rows = 0;
        other.cols = 0;
    }
    
    // Assignment operators
    Matrix& operator=(const Matrix& other) {
        if (this != &other) {
            data = other.data;
            rows = other.rows;
            cols = other.cols;
        }
        return *this;
    }
    
    Matrix& operator=(Matrix&& other) noexcept {
        if (this != &other) {
            data = std::move(other.data);
            rows = other.rows;
            cols = other.cols;
            other.rows = 0;
            other.cols = 0;
        }
        return *this;
    }
    
    // Accessors
    size_t getRows() const { return rows; }
    size_t getCols() const { return cols; }
    
    // Element access
    T& operator()(size_t i, size_t j) {
        if (i >= rows || j >= cols) {
            throw std::out_of_range("Matrix index out of range");
        }
        return data[i][j];
    }
    
    const T& operator()(size_t i, size_t j) const {
        if (i >= rows || j >= cols) {
            throw std::out_of_range("Matrix index out of range");
        }
        return data[i][j];
    }
    
    std::vector<T>& operator[](size_t i) {
        if (i >= rows) {
            throw std::out_of_range("Matrix row index out of range");
        }
        return data[i];
    }
    
    const std::vector<T>& operator[](size_t i) const {
        if (i >= rows) {
            throw std::out_of_range("Matrix row index out of range");
        }
        return data[i];
    }
    
    // Addition
    Matrix operator+(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for addition");
        }
        
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = data[i][j] + other.data[i][j];
            }
        }
        return result;
    }
    
    Matrix& operator+=(const Matrix& other) {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for addition");
        }
        
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                data[i][j] += other.data[i][j];
            }
        }
        return *this;
    }
    
    // Subtraction
    Matrix operator-(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for subtraction");
        }
        
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = data[i][j] - other.data[i][j];
            }
        }
        return result;
    }
    
    Matrix& operator-=(const Matrix& other) {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match for subtraction");
        }
        
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                data[i][j] -= other.data[i][j];
            }
        }
        return *this;
    }
    
    // Unary minus
    Matrix operator-() const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = -data[i][j];
            }
        }
        return result;
    }
    
    // Scalar multiplication
    Matrix operator*(const T& scalar) const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = data[i][j] * scalar;
            }
        }
        return result;
    }
    
    Matrix& operator*=(const T& scalar) {
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                data[i][j] *= scalar;
            }
        }
        return *this;
    }
    
    // Matrix multiplication
    Matrix operator*(const Matrix& other) const {
        if (cols != other.rows) {
            throw std::invalid_argument("Matrix dimensions incompatible for multiplication");
        }
        
        Matrix result(rows, other.cols, T());
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < other.cols; j++) {
                for (size_t k = 0; k < cols; k++) {
                    result.data[i][j] += data[i][k] * other.data[k][j];
                }
            }
        }
        return result;
    }
    
    Matrix& operator*=(const Matrix& other) {
        *this = *this * other;
        return *this;
    }
    
    // Scalar division
    Matrix operator/(const T& scalar) const {
        if (scalar == T()) {
            throw std::invalid_argument("Division by zero");
        }
        
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = data[i][j] / scalar;
            }
        }
        return result;
    }
    
    Matrix& operator/=(const T& scalar) {
        if (scalar == T()) {
            throw std::invalid_argument("Division by zero");
        }
        
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                data[i][j] /= scalar;
            }
        }
        return *this;
    }
    
    // Comparison operators
    bool operator==(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            return false;
        }
        
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                if (data[i][j] != other.data[i][j]) {
                    return false;
                }
            }
        }
        return true;
    }
    
    bool operator!=(const Matrix& other) const {
        return !(*this == other);
    }
    
    // Transpose
    Matrix transpose() const {
        Matrix result(cols, rows);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[j][i] = data[i][j];
            }
        }
        return result;
    }
    
    // Determinant (for square matrices)
    T determinant() const {
        if (rows != cols) {
            throw std::invalid_argument("Determinant only defined for square matrices");
        }
        
        if (rows == 1) {
            return data[0][0];
        }
        
        if (rows == 2) {
            return data[0][0] * data[1][1] - data[0][1] * data[1][0];
        }
        
        // Use LU decomposition for larger matrices
        Matrix<T> lu = *this;
        T det = T(1);
        
        for (size_t i = 0; i < rows; i++) {
            // Find pivot
            size_t pivot = i;
            for (size_t j = i + 1; j < rows; j++) {
                if (std::abs(lu.data[j][i]) > std::abs(lu.data[pivot][i])) {
                    pivot = j;
                }
            }
            
            if (pivot != i) {
                std::swap(lu.data[i], lu.data[pivot]);
                det = -det;
            }
            
            if (lu.data[i][i] == T()) {
                return T();
            }
            
            det *= lu.data[i][i];
            
            for (size_t j = i + 1; j < rows; j++) {
                T factor = lu.data[j][i] / lu.data[i][i];
                for (size_t k = i; k < cols; k++) {
                    lu.data[j][k] -= factor * lu.data[i][k];
                }
            }
        }
        
        return det;
    }
    
    // Trace (sum of diagonal elements)
    T trace() const {
        if (rows != cols) {
            throw std::invalid_argument("Trace only defined for square matrices");
        }
        
        T sum = T();
        for (size_t i = 0; i < rows; i++) {
            sum += data[i][i];
        }
        return sum;
    }
    
    // Element-wise operations
    Matrix elementWiseMultiply(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match");
        }
        
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = data[i][j] * other.data[i][j];
            }
        }
        return result;
    }
    
    Matrix elementWiseDivide(const Matrix& other) const {
        if (rows != other.rows || cols != other.cols) {
            throw std::invalid_argument("Matrix dimensions must match");
        }
        
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                if (other.data[i][j] == T()) {
                    throw std::invalid_argument("Division by zero");
                }
                result.data[i][j] = data[i][j] / other.data[i][j];
            }
        }
        return result;
    }
    
    // Apply function to all elements
    Matrix apply(std::function<T(T)> func) const {
        Matrix result(rows, cols);
        for (size_t i = 0; i < rows; i++) {
            for (size_t j = 0; j < cols; j++) {
                result.data[i][j] = func(data[i][j]);
            }
        }
        return result;
    }
    
    // Get row
    std::vector<T> getRow(size_t i) const {
        if (i >= rows) {
            throw std::out_of_range("Row index out of range");
        }
        return data[i];
    }
    
    // Get column
    std::vector<T> getColumn(size_t j) const {
        if (j >= cols) {
            throw std::out_of_range("Column index out of range");
        }
        
        std::vector<T> column(rows);
        for (size_t i = 0; i < rows; i++) {
            column[i] = data[i][j];
        }
        return column;
    }
    
    // Set row
    void setRow(size_t i, const std::vector<T>& row) {
        if (i >= rows) {
            throw std::out_of_range("Row index out of range");
        }
        if (row.size() != cols) {
            throw std::invalid_argument("Row size must match matrix columns");
        }
        data[i] = row;
    }
    
    // Set column
    void setColumn(size_t j, const std::vector<T>& column) {
        if (j >= cols) {
            throw std::out_of_range("Column index out of range");
        }
        if (column.size() != rows) {
            throw std::invalid_argument("Column size must match matrix rows");
        }
        for (size_t i = 0; i < rows; i++) {
            data[i][j] = column[i];
        }
    }
    
    // Submatrix
    Matrix submatrix(size_t startRow, size_t startCol, size_t numRows, size_t numCols) const {
        if (startRow + numRows > rows || startCol + numCols > cols) {
            throw std::out_of_range("Submatrix out of bounds");
        }
        
        Matrix result(numRows, numCols);
        for (size_t i = 0; i < numRows; i++) {
            for (size_t j = 0; j < numCols; j++) {
                result.data[i][j] = data[startRow + i][startCol + j];
            }
        }
        return result;
    }
    
    // Static factory methods
    static Matrix identity(size_t n) {
        Matrix result(n, n, T());
        for (size_t i = 0; i < n; i++) {
            result.data[i][i] = T(1);
        }
        return result;
    }
    
    static Matrix zeros(size_t rows, size_t cols) {
        return Matrix(rows, cols, T());
    }
    
    static Matrix ones(size_t rows, size_t cols) {
        return Matrix(rows, cols, T(1));
    }
    
    static Matrix random(size_t rows, size_t cols, T min = T(), T max = T(1)) {
        Matrix result(rows, cols);
        std::random_device rd;
        std::mt19937 gen(rd());
        
        if constexpr (std::is_integral<T>::value) {
            std::uniform_int_distribution<T> dis(min, max);
            for (size_t i = 0; i < rows; i++) {
                for (size_t j = 0; j < cols; j++) {
                    result.data[i][j] = dis(gen);
                }
            }
        } else {
            std::uniform_real_distribution<T> dis(min, max);
            for (size_t i = 0; i < rows; i++) {
                for (size_t j = 0; j < cols; j++) {
                    result.data[i][j] = dis(gen);
                }
            }
        }
        
        return result;
    }
    
    // Print matrix
    void print(std::ostream& os = std::cout, int width = 10, int precision = 3) const {
        os << std::fixed << std::setprecision(precision);
        for (size_t i = 0; i < rows; i++) {
            os << "[ ";
            for (size_t j = 0; j < cols; j++) {
                os << std::setw(width) << data[i][j];
                if (j < cols - 1) os << " ";
            }
            os << " ]" << std::endl;
        }
    }
    
    std::string toString(int width = 10, int precision = 3) const {
        std::ostringstream oss;
        print(oss, width, precision);
        return oss.str();
    }
    
    // Friend function for scalar * matrix
    friend Matrix operator*(const T& scalar, const Matrix& mat) {
        return mat * scalar;
    }
    
    // Stream operators
    friend std::ostream& operator<<(std::ostream& os, const Matrix& mat) {
        mat.print(os);
        return os;
    }
};

// Demonstration functions
void demonstrateBasicOperations() {
    std::cout << "=== Basic Matrix Operations ===" << std::endl;
    
    Matrix<double> A = {{1, 2, 3},
                        {4, 5, 6},
                        {7, 8, 9}};
    
    Matrix<double> B = {{9, 8, 7},
                        {6, 5, 4},
                        {3, 2, 1}};
    
    std::cout << "Matrix A:" << std::endl;
    A.print();
    
    std::cout << "\nMatrix B:" << std::endl;
    B.print();
    
    std::cout << "\nA + B:" << std::endl;
    (A + B).print();
    
    std::cout << "\nA - B:" << std::endl;
    (A - B).print();
    
    std::cout << "\nA * 2:" << std::endl;
    (A * 2.0).print();
    
    std::cout << "\n3 * B:" << std::endl;
    (3.0 * B).print();
    
    std::cout << "\nA / 2:" << std::endl;
    (A / 2.0).print();
}

void demonstrateMatrixMultiplication() {
    std::cout << "\n=== Matrix Multiplication ===" << std::endl;
    
    Matrix<int> A = {{1, 2, 3},
                     {4, 5, 6}};
    
    Matrix<int> B = {{7, 8},
                     {9, 10},
                     {11, 12}};
    
    std::cout << "Matrix A (2x3):" << std::endl;
    A.print();
    
    std::cout << "\nMatrix B (3x2):" << std::endl;
    B.print();
    
    std::cout << "\nA * B:" << std::endl;
    (A * B).print();
    
    std::cout << "\nB * A:" << std::endl;
    (B * A).print();
}

void demonstrateTranspose() {
    std::cout << "\n=== Matrix Transpose ===" << std::endl;
    
    Matrix<int> A = {{1, 2, 3},
                     {4, 5, 6}};
    
    std::cout << "Original Matrix A:" << std::endl;
    A.print();
    
    std::cout << "\nTranspose of A:" << std::endl;
    A.transpose().print();
    
    std::cout << "\nA * A^T:" << std::endl;
    (A * A.transpose()).print();
    
    std::cout << "\nA^T * A:" << std::endl;
    (A.transpose() * A).print();
}

void demonstrateDeterminant() {
    std::cout << "\n=== Determinant Calculation ===" << std::endl;
    
    Matrix<double> A = {{1, 2},
                        {3, 4}};
    
    std::cout << "Matrix A:" << std::endl;
    A.print();
    std::cout << "Determinant: " << A.determinant() << std::endl;
    
    Matrix<double> B = {{1, 2, 3},
                        {4, 5, 6},
                        {7, 8, 9}};
    
    std::cout << "\nMatrix B:" << std::endl;
    B.print();
    std::cout << "Determinant: " << B.determinant() << std::endl;
    
    Matrix<double> C = {{2, -1, 0},
                        {-1, 2, -1},
                        {0, -1, 2}};
    
    std::cout << "\nMatrix C:" << std::endl;
    C.print();
    std::cout << "Determinant: " << C.determinant() << std::endl;
}

void demonstrateIdentityMatrix() {
    std::cout << "\n=== Identity Matrix ===" << std::endl;
    
    auto I = Matrix<double>::identity(4);
    std::cout << "4x4 Identity Matrix:" << std::endl;
    I.print();
    
    Matrix<double> A = {{1, 2, 3, 4},
                        {5, 6, 7, 8},
                        {9, 10, 11, 12},
                        {13, 14, 15, 16}};
    
    std::cout << "\nMatrix A:" << std::endl;
    A.print();
    
    std::cout << "\nA * I:" << std::endl;
    (A * I).print();
    
    std::cout << "\nI * A:" << std::endl;
    (I * A).print();
}

void demonstrateElementWiseOperations() {
    std::cout << "\n=== Element-wise Operations ===" << std::endl;
    
    Matrix<double> A = {{1, 2, 3},
                        {4, 5, 6}};
    
    Matrix<double> B = {{2, 2, 2},
                        {3, 3, 3}};
    
    std::cout << "Matrix A:" << std::endl;
    A.print();
    
    std::cout << "\nMatrix B:" << std::endl;
    B.print();
    
    std::cout << "\nElement-wise A .* B:" << std::endl;
    A.elementWiseMultiply(B).print();
    
    std::cout << "\nElement-wise A ./ B:" << std::endl;
    A.elementWiseDivide(B).print();
}

void demonstrateApplyFunction() {
    std::cout << "\n=== Apply Function ===" << std::endl;
    
    Matrix<double> A = {{1, 2, 3},
                        {4, 5, 6}};
    
    std::cout << "Original Matrix:" << std::endl;
    A.print();
    
    std::cout << "\nSquare each element:" << std::endl;
    A.apply([](double x) { return x * x; }).print();
    
    std::cout << "\nSquare root of each element:" << std::endl;
    A.apply([](double x) { return std::sqrt(x); }).print();
    
    std::cout << "\nNegate each element:" << std::endl;
    A.apply([](double x) { return -x; }).print();
}

void demonstrateRandomMatrix() {
    std::cout << "\n=== Random Matrix Generation ===" << std::endl;
    
    auto R1 = Matrix<int>::random(3, 3, 0, 10);
    std::cout << "Random 3x3 Integer Matrix (0-10):" << std::endl;
    R1.print();
    
    auto R2 = Matrix<double>::random(3, 3, 0.0, 1.0);
    std::cout << "\nRandom 3x3 Double Matrix (0.0-1.0):" << std::endl;
    R2.print();
}

void demonstrateSubmatrix() {
    std::cout << "\n=== Submatrix Operations ===" << std::endl;
    
    Matrix<int> A = {{1, 2, 3, 4},
                     {5, 6, 7, 8},
                     {9, 10, 11, 12},
                     {13, 14, 15, 16}};
    
    std::cout << "Original 4x4 Matrix:" << std::endl;
    A.print();
    
    std::cout << "\nSubmatrix (1,1) 2x2:" << std::endl;
    A.submatrix(1, 1, 2, 2).print();
    
    std::cout << "\nSubmatrix (0,2) 3x2:" << std::endl;
    A.submatrix(0, 2, 3, 2).print();
}

int main() {
    std::cout << "=== Templated Matrix Library Demonstration ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl;
    
    try {
        demonstrateBasicOperations();
        demonstrateMatrixMultiplication();
        demonstrateTranspose();
        demonstrateDeterminant();
        demonstrateIdentityMatrix();
        demonstrateElementWiseOperations();
        demonstrateApplyFunction();
        demonstrateRandomMatrix();
        demonstrateSubmatrix();
        
        std::cout << "\n=== All demonstrations completed successfully! ===" << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}