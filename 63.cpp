#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <cstring>
#include <typeinfo>
#include <ctime>
#include <iomanip>
#include <algorithm>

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

// ============================================================================
// JSON PARSER (Simple Implementation)
// ============================================================================

class JSONValue {
public:
    enum Type { NULL_TYPE, BOOL, NUMBER, STRING, ARRAY, OBJECT };
    
private:
    Type type_;
    bool boolValue_;
    double numberValue_;
    std::string stringValue_;
    std::vector<std::shared_ptr<JSONValue>> arrayValue_;
    std::map<std::string, std::shared_ptr<JSONValue>> objectValue_;
    
public:
    JSONValue() : type_(NULL_TYPE), boolValue_(false), numberValue_(0.0) {}
    
    static std::shared_ptr<JSONValue> createNull() {
        return std::make_shared<JSONValue>();
    }
    
    static std::shared_ptr<JSONValue> createBool(bool value) {
        auto json = std::make_shared<JSONValue>();
        json->type_ = BOOL;
        json->boolValue_ = value;
        return json;
    }
    
    static std::shared_ptr<JSONValue> createNumber(double value) {
        auto json = std::make_shared<JSONValue>();
        json->type_ = NUMBER;
        json->numberValue_ = value;
        return json;
    }
    
    static std::shared_ptr<JSONValue> createString(const std::string& value) {
        auto json = std::make_shared<JSONValue>();
        json->type_ = STRING;
        json->stringValue_ = value;
        return json;
    }
    
    static std::shared_ptr<JSONValue> createArray() {
        auto json = std::make_shared<JSONValue>();
        json->type_ = ARRAY;
        return json;
    }
    
    static std::shared_ptr<JSONValue> createObject() {
        auto json = std::make_shared<JSONValue>();
        json->type_ = OBJECT;
        return json;
    }
    
    Type getType() const { return type_; }
    
    bool asBool() const { return boolValue_; }
    double asNumber() const { return numberValue_; }
    int asInt() const { return static_cast<int>(numberValue_); }
    std::string asString() const { return stringValue_; }
    
    void addArrayElement(std::shared_ptr<JSONValue> value) {
        if (type_ == ARRAY) {
            arrayValue_.push_back(value);
        }
    }
    
    void setObjectProperty(const std::string& key, std::shared_ptr<JSONValue> value) {
        if (type_ == OBJECT) {
            objectValue_[key] = value;
        }
    }
    
    std::shared_ptr<JSONValue> getArrayElement(size_t index) const {
        if (type_ == ARRAY && index < arrayValue_.size()) {
            return arrayValue_[index];
        }
        return nullptr;
    }
    
    std::shared_ptr<JSONValue> getObjectProperty(const std::string& key) const {
        if (type_ == OBJECT) {
            auto it = objectValue_.find(key);
            if (it != objectValue_.end()) {
                return it->second;
            }
        }
        return nullptr;
    }
    
    size_t getArraySize() const {
        return type_ == ARRAY ? arrayValue_.size() : 0;
    }
    
    std::vector<std::string> getObjectKeys() const {
        std::vector<std::string> keys;
        if (type_ == OBJECT) {
            for (const auto& pair : objectValue_) {
                keys.push_back(pair.first);
            }
        }
        return keys;
    }
    
    std::string toString(int indent = 0) const {
        std::ostringstream oss;
        std::string indentStr(indent * 2, ' ');
        
        switch (type_) {
            case NULL_TYPE:
                oss << "null";
                break;
                
            case BOOL:
                oss << (boolValue_ ? "true" : "false");
                break;
                
            case NUMBER:
                oss << numberValue_;
                break;
                
            case STRING:
                oss << "\"" << stringValue_ << "\"";
                break;
                
            case ARRAY:
                oss << "[\n";
                for (size_t i = 0; i < arrayValue_.size(); i++) {
                    oss << std::string((indent + 1) * 2, ' ');
                    oss << arrayValue_[i]->toString(indent + 1);
                    if (i < arrayValue_.size() - 1) oss << ",";
                    oss << "\n";
                }
                oss << indentStr << "]";
                break;
                
            case OBJECT:
                oss << "{\n";
                size_t count = 0;
                for (const auto& pair : objectValue_) {
                    oss << std::string((indent + 1) * 2, ' ');
                    oss << "\"" << pair.first << "\": ";
                    oss << pair.second->toString(indent + 1);
                    if (++count < objectValue_.size()) oss << ",";
                    oss << "\n";
                }
                oss << indentStr << "}";
                break;
        }
        
        return oss.str();
    }
};

class JSONParser {
private:
    std::string json_;
    size_t pos_;
    
    void skipWhitespace() {
        while (pos_ < json_.length() && std::isspace(json_[pos_])) {
            pos_++;
        }
    }
    
    std::string parseString() {
        std::string result;
        pos_++; // Skip opening quote
        
        while (pos_ < json_.length() && json_[pos_] != '"') {
            if (json_[pos_] == '\\') {
                pos_++;
                if (pos_ < json_.length()) {
                    switch (json_[pos_]) {
                        case 'n': result += '\n'; break;
                        case 't': result += '\t'; break;
                        case 'r': result += '\r'; break;
                        case '\\': result += '\\'; break;
                        case '"': result += '"'; break;
                        default: result += json_[pos_]; break;
                    }
                }
            } else {
                result += json_[pos_];
            }
            pos_++;
        }
        
        pos_++; // Skip closing quote
        return result;
    }
    
    double parseNumber() {
        size_t start = pos_;
        
        if (json_[pos_] == '-') pos_++;
        
        while (pos_ < json_.length() && (std::isdigit(json_[pos_]) || json_[pos_] == '.')) {
            pos_++;
        }
        
        return std::stod(json_.substr(start, pos_ - start));
    }
    
    std::shared_ptr<JSONValue> parseValue() {
        skipWhitespace();
        
        if (pos_ >= json_.length()) {
            return JSONValue::createNull();
        }
        
        char c = json_[pos_];
        
        if (c == '"') {
            return JSONValue::createString(parseString());
        } else if (c == '{') {
            return parseObject();
        } else if (c == '[') {
            return parseArray();
        } else if (c == 't' || c == 'f') {
            return parseBool();
        } else if (c == 'n') {
            return parseNull();
        } else if (c == '-' || std::isdigit(c)) {
            return JSONValue::createNumber(parseNumber());
        }
        
        return JSONValue::createNull();
    }
    
    std::shared_ptr<JSONValue> parseObject() {
        auto obj = JSONValue::createObject();
        pos_++; // Skip '{'
        
        skipWhitespace();
        
        if (json_[pos_] == '}') {
            pos_++;
            return obj;
        }
        
        while (pos_ < json_.length()) {
            skipWhitespace();
            
            if (json_[pos_] != '"') break;
            
            std::string key = parseString();
            
            skipWhitespace();
            
            if (json_[pos_] == ':') pos_++;
            
            auto value = parseValue();
            obj->setObjectProperty(key, value);
            
            skipWhitespace();
            
            if (json_[pos_] == ',') {
                pos_++;
            } else if (json_[pos_] == '}') {
                pos_++;
                break;
            }
        }
        
        return obj;
    }
    
    std::shared_ptr<JSONValue> parseArray() {
        auto arr = JSONValue::createArray();
        pos_++; // Skip '['
        
        skipWhitespace();
        
        if (json_[pos_] == ']') {
            pos_++;
            return arr;
        }
        
        while (pos_ < json_.length()) {
            auto value = parseValue();
            arr->addArrayElement(value);
            
            skipWhitespace();
            
            if (json_[pos_] == ',') {
                pos_++;
            } else if (json_[pos_] == ']') {
                pos_++;
                break;
            }
        }
        
        return arr;
    }
    
    std::shared_ptr<JSONValue> parseBool() {
        if (json_.substr(pos_, 4) == "true") {
            pos_ += 4;
            return JSONValue::createBool(true);
        } else if (json_.substr(pos_, 5) == "false") {
            pos_ += 5;
            return JSONValue::createBool(false);
        }
        return JSONValue::createNull();
    }
    
    std::shared_ptr<JSONValue> parseNull() {
        pos_ += 4; // Skip "null"
        return JSONValue::createNull();
    }
    
public:
    std::shared_ptr<JSONValue> parse(const std::string& json) {
        json_ = json;
        pos_ = 0;
        return parseValue();
    }
};
