#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <chrono>
#include <thread>
#include <mutex>
#include <algorithm>
#include <cmath>
#include <stack>
#include <cctype>
#include <iomanip>
#include <memory>
#include <functional>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    #define close closesocket
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
#endif

using namespace std::chrono;

// ============================================================================
// MATHEMATICAL EXPRESSION EVALUATOR
// ============================================================================

class ExpressionEvaluator {
private:
    std::map<std::string, double> variables;
    std::map<std::string, std::function<double(double)>> unaryFunctions;
    std::map<std::string, std::function<double(double, double)>> binaryFunctions;
    
    void initializeFunctions() {
        // Unary functions
        unaryFunctions["sin"] = [](double x) { return std::sin(x); };
        unaryFunctions["cos"] = [](double x) { return std::cos(x); };
        unaryFunctions["tan"] = [](double x) { return std::tan(x); };
        unaryFunctions["sqrt"] = [](double x) { return std::sqrt(x); };
        unaryFunctions["abs"] = [](double x) { return std::abs(x); };
        unaryFunctions["ln"] = [](double x) { return std::log(x); };
        unaryFunctions["log"] = [](double x) { return std::log10(x); };
        unaryFunctions["exp"] = [](double x) { return std::exp(x); };
        unaryFunctions["floor"] = [](double x) { return std::floor(x); };
        unaryFunctions["ceil"] = [](double x) { return std::ceil(x); };
        
        // Binary functions
        binaryFunctions["pow"] = [](double x, double y) { return std::pow(x, y); };
        binaryFunctions["max"] = [](double x, double y) { return std::max(x, y); };
        binaryFunctions["min"] = [](double x, double y) { return std::min(x, y); };
        
        // Constants
        variables["pi"] = M_PI;
        variables["e"] = M_E;
    }
    
    bool isOperator(char c) {
        return c == '+' || c == '-' || c == '*' || c == '/' || 
               c == '^' || c == '%';
    }
    
    int getPrecedence(char op) {
        if (op == '+' || op == '-') return 1;
        if (op == '*' || op == '/' || op == '%') return 2;
        if (op == '^') return 3;
        return 0;
    }
    
    bool isRightAssociative(char op) {
        return op == '^';
    }
    
    double applyOperator(char op, double left, double right) {
        switch (op) {
            case '+': return left + right;
            case '-': return left - right;
            case '*': return left * right;
            case '/': 
                if (right == 0) throw std::runtime_error("Division by zero");
                return left / right;
            case '%': 
                if (right == 0) throw std::runtime_error("Modulo by zero");
                return std::fmod(left, right);
            case '^': return std::pow(left, right);
            default: throw std::runtime_error("Unknown operator");
        }
    }
    
    std::string removeSpaces(const std::string& expr) {
        std::string result;
        for (char c : expr) {
            if (!std::isspace(c)) {
                result += c;
            }
        }
        return result;
    }
    
    std::vector<std::string> tokenize(const std::string& expr) {
        std::vector<std::string> tokens;
        std::string current;
        
        for (size_t i = 0; i < expr.length(); i++) {
            char c = expr[i];
            
            if (std::isdigit(c) || c == '.') {
                current += c;
            } else if (std::isalpha(c)) {
                current += c;
            } else if (isOperator(c) || c == '(' || c == ')' || c == ',') {
                if (!current.empty()) {
                    tokens.push_back(current);
                    current.clear();
                }
                tokens.push_back(std::string(1, c));
            }
        }
        
        if (!current.empty()) {
            tokens.push_back(current);
        }
        
        return tokens;
    }
    
    std::vector<std::string> infixToPostfix(const std::vector<std::string>& tokens) {
        std::vector<std::string> output;
        std::stack<std::string> operators;
        
        for (size_t i = 0; i < tokens.size(); i++) {
            const std::string& token = tokens[i];
            
            // Number
            if (std::isdigit(token[0]) || (token[0] == '.' && token.length() > 1)) {
                output.push_back(token);
            }
            // Variable or function
            else if (std::isalpha(token[0])) {
                if (i + 1 < tokens.size() && tokens[i + 1] == "(") {
                    operators.push(token);
                } else {
                    output.push_back(token);
                }
            }
            // Left parenthesis
            else if (token == "(") {
                operators.push(token);
            }
            // Right parenthesis
            else if (token == ")") {
                while (!operators.empty() && operators.top() != "(") {
                    output.push_back(operators.top());
                    operators.pop();
                }
                if (!operators.empty()) operators.pop(); // Remove '('
                
                // Check for function
                if (!operators.empty() && std::isalpha(operators.top()[0])) {
                    output.push_back(operators.top());
                    operators.pop();
                }
            }
            // Comma (function argument separator)
            else if (token == ",") {
                while (!operators.empty() && operators.top() != "(") {
                    output.push_back(operators.top());
                    operators.pop();
                }
            }
            // Operator
            else if (isOperator(token[0])) {
                while (!operators.empty() && operators.top() != "(" &&
                       (getPrecedence(operators.top()[0]) > getPrecedence(token[0]) ||
                        (getPrecedence(operators.top()[0]) == getPrecedence(token[0]) &&
                         !isRightAssociative(token[0])))) {
                    output.push_back(operators.top());
                    operators.pop();
                }
                operators.push(token);
            }
        }
        
        while (!operators.empty()) {
            output.push_back(operators.top());
            operators.pop();
        }
        
        return output;
    }
    
    double evaluatePostfix(const std::vector<std::string>& postfix) {
        std::stack<double> values;
        
        for (const auto& token : postfix) {
            // Number
            if (std::isdigit(token[0]) || (token[0] == '.' && token.length() > 1)) {
                values.push(std::stod(token));
            }
            // Variable
            else if (std::isalpha(token[0]) && variables.find(token) != variables.end()) {
                values.push(variables[token]);
            }
            // Unary function
            else if (unaryFunctions.find(token) != unaryFunctions.end()) {
                if (values.empty()) throw std::runtime_error("Invalid expression");
                double arg = values.top();
                values.pop();
                values.push(unaryFunctions[token](arg));
            }
            // Binary function
            else if (binaryFunctions.find(token) != binaryFunctions.end()) {
                if (values.size() < 2) throw std::runtime_error("Invalid expression");
                double arg2 = values.top(); values.pop();
                double arg1 = values.top(); values.pop();
                values.push(binaryFunctions[token](arg1, arg2));
            }
            // Operator
            else if (isOperator(token[0])) {
                if (values.size() < 2) throw std::runtime_error("Invalid expression");
                double right = values.top(); values.pop();
                double left = values.top(); values.pop();
                values.push(applyOperator(token[0], left, right));
            }
        }
        
        if (values.size() != 1) throw std::runtime_error("Invalid expression");
        return values.top();
    }
    
public:
    ExpressionEvaluator() {
        initializeFunctions();
    }
    
    double evaluate(const std::string& expression) {
        std::string expr = removeSpaces(expression);
        auto tokens = tokenize(expr);
        auto postfix = infixToPostfix(tokens);
        return evaluatePostfix(postfix);
    }
    
    void setVariable(const std::string& name, double value) {
        variables[name] = value;
    }
    
    double getVariable(const std::string& name) {
        auto it = variables.find(name);
        if (it != variables.end()) {
            return it->second;
        }
        throw std::runtime_error("Variable not found: " + name);
    }
    
    void listVariables() {
        std::cout << "\n=== Variables ===" << std::endl;
        for (const auto& pair : variables) {
            std::cout << pair.first << " = " << pair.second << std::endl;
        }
    }
    
    void listFunctions() {
        std::cout << "\n=== Available Functions ===" << std::endl;
        std::cout << "Unary: ";
        for (const auto& pair : unaryFunctions) {
            std::cout << pair.first << " ";
        }
        std::cout << "\nBinary: ";
        for (const auto& pair : binaryFunctions) {
            std::cout << pair.first << " ";
        }
        std::cout << std::endl;
    }
};
