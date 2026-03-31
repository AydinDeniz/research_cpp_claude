#include <iostream>
#include <fstream>
#include <string>
#include <map>
#include <vector>
#include <memory>
#include <sstream>
#include <cctype>

enum class JSONType {
    Null,
    Boolean,
    Number,
    String,
    Array,
    Object
};

class JSONValue {
public:
    JSONType type;
    
    std::string stringValue;
    double numberValue;
    bool boolValue;
    std::map<std::string, std::shared_ptr<JSONValue>> objectValue;
    std::vector<std::shared_ptr<JSONValue>> arrayValue;
    
    JSONValue() : type(JSONType::Null), numberValue(0), boolValue(false) {}
    
    JSONType getType() const { return type; }
    
    std::string asString() const {
        if (type == JSONType::String) return stringValue;
        return "";
    }
    
    double asNumber() const {
        if (type == JSONType::Number) return numberValue;
        return 0.0;
    }
    
    bool asBoolean() const {
        if (type == JSONType::Boolean) return boolValue;
        return false;
    }
    
    std::shared_ptr<JSONValue> get(const std::string& key) const {
        if (type == JSONType::Object) {
            auto it = objectValue.find(key);
            if (it != objectValue.end()) {
                return it->second;
            }
        }
        return nullptr;
    }
    
    std::shared_ptr<JSONValue> get(size_t index) const {
        if (type == JSONType::Array && index < arrayValue.size()) {
            return arrayValue[index];
        }
        return nullptr;
    }
    
    size_t size() const {
        if (type == JSONType::Array) return arrayValue.size();
        if (type == JSONType::Object) return objectValue.size();
        return 0;
    }
    
    void print(int indent = 0) const {
        std::string indentStr(indent * 2, ' ');
        
        switch (type) {
            case JSONType::Null:
                std::cout << "null";
                break;
            case JSONType::Boolean:
                std::cout << (boolValue ? "true" : "false");
                break;
            case JSONType::Number:
                std::cout << numberValue;
                break;
            case JSONType::String:
                std::cout << "\"" << stringValue << "\"";
                break;
            case JSONType::Array:
                std::cout << "[\n";
                for (size_t i = 0; i < arrayValue.size(); i++) {
                    std::cout << indentStr << "  ";
                    arrayValue[i]->print(indent + 1);
                    if (i < arrayValue.size() - 1) std::cout << ",";
                    std::cout << "\n";
                }
                std::cout << indentStr << "]";
                break;
            case JSONType::Object:
                std::cout << "{\n";
                size_t count = 0;
                for (const auto& pair : objectValue) {
                    std::cout << indentStr << "  \"" << pair.first << "\": ";
                    pair.second->print(indent + 1);
                    if (++count < objectValue.size()) std::cout << ",";
                    std::cout << "\n";
                }
                std::cout << indentStr << "}";
                break;
        }
    }
};

class JSONParser {
private:
    std::string json;
    size_t pos;
    
    void skipWhitespace() {
        while (pos < json.length() && std::isspace(json[pos])) {
            pos++;
        }
    }
    
    char peek() {
        skipWhitespace();
        if (pos < json.length()) {
            return json[pos];
        }
        return '\0';
    }
    
    char next() {
        skipWhitespace();
        if (pos < json.length()) {
            return json[pos++];
        }
        return '\0';
    }
    
    bool expect(char c) {
        skipWhitespace();
        if (pos < json.length() && json[pos] == c) {
            pos++;
            return true;
        }
        return false;
    }
    
    std::string parseString() {
        std::string result;
        
        if (!expect('"')) {
            throw std::runtime_error("Expected '\"' at position " + std::to_string(pos));
        }
        
        while (pos < json.length() && json[pos] != '"') {
            if (json[pos] == '\\') {
                pos++;
                if (pos >= json.length()) break;
                
                switch (json[pos]) {
                    case '"': result += '"'; break;
                    case '\\': result += '\\'; break;
                    case '/': result += '/'; break;
                    case 'b': result += '\b'; break;
                    case 'f': result += '\f'; break;
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    case 'u': {
                        pos++;
                        std::string hex;
                        for (int i = 0; i < 4 && pos < json.length(); i++, pos++) {
                            hex += json[pos];
                        }
                        pos--;
                        int codePoint = std::stoi(hex, nullptr, 16);
                        result += static_cast<char>(codePoint);
                        break;
                    }
                    default:
                        result += json[pos];
                }
                pos++;
            } else {
                result += json[pos++];
            }
        }
        
        if (!expect('"')) {
            throw std::runtime_error("Expected closing '\"' at position " + std::to_string(pos));
        }
        
        return result;
    }
    
    double parseNumber() {
        size_t start = pos;
        
        if (json[pos] == '-') pos++;
        
        if (!std::isdigit(json[pos])) {
            throw std::runtime_error("Invalid number at position " + std::to_string(pos));
        }
        
        while (pos < json.length() && std::isdigit(json[pos])) {
            pos++;
        }
        
        if (pos < json.length() && json[pos] == '.') {
            pos++;
            while (pos < json.length() && std::isdigit(json[pos])) {
                pos++;
            }
        }
        
        if (pos < json.length() && (json[pos] == 'e' || json[pos] == 'E')) {
            pos++;
            if (pos < json.length() && (json[pos] == '+' || json[pos] == '-')) {
                pos++;
            }
            while (pos < json.length() && std::isdigit(json[pos])) {
                pos++;
            }
        }
        
        std::string numStr = json.substr(start, pos - start);
        return std::stod(numStr);
    }
    
    std::shared_ptr<JSONValue> parseValue() {
        skipWhitespace();
        
        auto value = std::make_shared<JSONValue>();
        
        if (pos >= json.length()) {
            throw std::runtime_error("Unexpected end of JSON");
        }
        
        char c = json[pos];
        
        if (c == '"') {
            value->type = JSONType::String;
            value->stringValue = parseString();
        } else if (c == '{') {
            value->type = JSONType::Object;
            parseObject(value);
        } else if (c == '[') {
            value->type = JSONType::Array;
            parseArray(value);
        } else if (c == 't' || c == 'f') {
            value->type = JSONType::Boolean;
            value->boolValue = parseBoolean();
        } else if (c == 'n') {
            parseNull();
            value->type = JSONType::Null;
        } else if (c == '-' || std::isdigit(c)) {
            value->type = JSONType::Number;
            value->numberValue = parseNumber();
        } else {
            throw std::runtime_error("Unexpected character '" + std::string(1, c) + 
                                   "' at position " + std::to_string(pos));
        }
        
        return value;
    }
    
    void parseObject(std::shared_ptr<JSONValue> value) {
        if (!expect('{')) {
            throw std::runtime_error("Expected '{' at position " + std::to_string(pos));
        }
        
        skipWhitespace();
        
        if (peek() == '}') {
            expect('}');
            return;
        }
        
        while (true) {
            skipWhitespace();
            
            std::string key = parseString();
            
            if (!expect(':')) {
                throw std::runtime_error("Expected ':' after key at position " + std::to_string(pos));
            }
            
            auto val = parseValue();
            value->objectValue[key] = val;
            
            skipWhitespace();
            
            if (peek() == '}') {
                expect('}');
                break;
            }
            
            if (!expect(',')) {
                throw std::runtime_error("Expected ',' or '}' at position " + std::to_string(pos));
            }
        }
    }
    
    void parseArray(std::shared_ptr<JSONValue> value) {
        if (!expect('[')) {
            throw std::runtime_error("Expected '[' at position " + std::to_string(pos));
        }
        
        skipWhitespace();
        
        if (peek() == ']') {
            expect(']');
            return;
        }
        
        while (true) {
            auto val = parseValue();
            value->arrayValue.push_back(val);
            
            skipWhitespace();
            
            if (peek() == ']') {
                expect(']');
                break;
            }
            
            if (!expect(',')) {
                throw std::runtime_error("Expected ',' or ']' at position " + std::to_string(pos));
            }
        }
    }
    
    bool parseBoolean() {
        if (json.substr(pos, 4) == "true") {
            pos += 4;
            return true;
        } else if (json.substr(pos, 5) == "false") {
            pos += 5;
            return false;
        }
        throw std::runtime_error("Invalid boolean at position " + std::to_string(pos));
    }
    
    void parseNull() {
        if (json.substr(pos, 4) == "null") {
            pos += 4;
        } else {
            throw std::runtime_error("Invalid null at position " + std::to_string(pos));
        }
    }
    
public:
    JSONParser(const std::string& jsonStr) : json(jsonStr), pos(0) {}
    
    std::shared_ptr<JSONValue> parse() {
        pos = 0;
        return parseValue();
    }
    
    static std::shared_ptr<JSONValue> parseFromFile(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            throw std::runtime_error("Failed to open file: " + filename);
        }
        
        std::stringstream buffer;
        buffer << file.rdbuf();
        std::string content = buffer.str();
        file.close();
        
        JSONParser parser(content);
        return parser.parse();
    }
    
    static std::shared_ptr<JSONValue> parseFromString(const std::string& jsonStr) {
        JSONParser parser(jsonStr);
        return parser.parse();
    }
};

void demonstrateParser() {
    std::cout << "=== JSON Parser Demo ===" << std::endl;
    
    std::string jsonData = R"({
        "name": "John Doe",
        "age": 30,
        "isStudent": false,
        "address": {
            "street": "123 Main St",
            "city": "New York",
            "zipCode": "10001"
        },
        "phoneNumbers": [
            {
                "type": "home",
                "number": "555-1234"
            },
            {
                "type": "work",
                "number": "555-5678"
            }
        ],
        "hobbies": ["reading", "gaming", "coding"],
        "salary": 75000.50,
        "spouse": null
    })";
    
    try {
        auto root = JSONParser::parseFromString(jsonData);
        
        std::cout << "\n--- Parsed JSON ---" << std::endl;
        root->print();
        std::cout << "\n\n";
        
        std::cout << "--- Extracting Fields ---" << std::endl;
        std::cout << "Name: " << root->get("name")->asString() << std::endl;
        std::cout << "Age: " << root->get("age")->asNumber() << std::endl;
        std::cout << "Is Student: " << (root->get("isStudent")->asBoolean() ? "Yes" : "No") << std::endl;
        
        auto address = root->get("address");
        std::cout << "\nAddress:" << std::endl;
        std::cout << "  Street: " << address->get("street")->asString() << std::endl;
        std::cout << "  City: " << address->get("city")->asString() << std::endl;
        std::cout << "  Zip: " << address->get("zipCode")->asString() << std::endl;
        
        auto phones = root->get("phoneNumbers");
        std::cout << "\nPhone Numbers:" << std::endl;
        for (size_t i = 0; i < phones->size(); i++) {
            auto phone = phones->get(i);
            std::cout << "  " << phone->get("type")->asString() << ": " 
                     << phone->get("number")->asString() << std::endl;
        }
        
        auto hobbies = root->get("hobbies");
        std::cout << "\nHobbies:" << std::endl;
        for (size_t i = 0; i < hobbies->size(); i++) {
            std::cout << "  - " << hobbies->get(i)->asString() << std::endl;
        }
        
        std::cout << "\nSalary: $" << root->get("salary")->asNumber() << std::endl;
        
        auto spouse = root->get("spouse");
        std::cout << "Spouse: " << (spouse->getType() == JSONType::Null ? "null" : "not null") << std::endl;
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

void demonstrateFileParser() {
    std::cout << "\n\n=== File Parser Demo ===" << std::endl;
    
    std::string filename = "test.json";
    std::ofstream outFile(filename);
    outFile << R"({
    "company": "TechCorp",
    "employees": [
        {
            "id": 1,
            "name": "Alice Johnson",
            "position": "Software Engineer",
            "skills": ["C++", "Python", "JavaScript"]
        },
        {
            "id": 2,
            "name": "Bob Smith",
            "position": "Data Scientist",
            "skills": ["Python", "R", "SQL"]
        }
    ],
    "founded": 2010,
    "active": true
})";
    outFile.close();
    
    try {
        auto root = JSONParser::parseFromFile(filename);
        
        std::cout << "\nCompany: " << root->get("company")->asString() << std::endl;
        std::cout << "Founded: " << root->get("founded")->asNumber() << std::endl;
        std::cout << "Active: " << (root->get("active")->asBoolean() ? "Yes" : "No") << std::endl;
        
        auto employees = root->get("employees");
        std::cout << "\nEmployees (" << employees->size() << "):" << std::endl;
        
        for (size_t i = 0; i < employees->size(); i++) {
            auto emp = employees->get(i);
            std::cout << "\n  Employee #" << emp->get("id")->asNumber() << std::endl;
            std::cout << "  Name: " << emp->get("name")->asString() << std::endl;
            std::cout << "  Position: " << emp->get("position")->asString() << std::endl;
            
            auto skills = emp->get("skills");
            std::cout << "  Skills: ";
            for (size_t j = 0; j < skills->size(); j++) {
                std::cout << skills->get(j)->asString();
                if (j < skills->size() - 1) std::cout << ", ";
            }
            std::cout << std::endl;
        }
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
    }
}

int main() {
    demonstrateParser();
    demonstrateFileParser();
    
    return 0;
}