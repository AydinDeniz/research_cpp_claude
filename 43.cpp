// ============================================
// HTTP FORM PARSER
// ============================================

#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <iomanip>
#include <algorithm>

// ============================================
// URL ENCODING/DECODING
// ============================================

class URLEncoder {
public:
    static std::string decode(const std::string& str) {
        std::string result;
        
        for (size_t i = 0; i < str.length(); i++) {
            if (str[i] == '%' && i + 2 < str.length()) {
                std::string hex = str.substr(i + 1, 2);
                int value = std::stoi(hex, nullptr, 16);
                result += static_cast<char>(value);
                i += 2;
            } else if (str[i] == '+') {
                result += ' ';
            } else {
                result += str[i];
            }
        }
        
        return result;
    }
    
    static std::string encode(const std::string& str) {
        std::ostringstream encoded;
        encoded.fill('0');
        encoded << std::hex;
        
        for (char c : str) {
            if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                encoded << c;
            } else if (c == ' ') {
                encoded << '+';
            } else {
                encoded << '%' << std::setw(2) << int((unsigned char)c);
            }
        }
        
        return encoded.str();
    }
};

// ============================================
// FORM FIELD STRUCTURE
// ============================================

struct FormField {
    std::string name;
    std::string value;
    std::string contentType;
    
    FormField() {}
    
    FormField(const std::string& n, const std::string& v) 
        : name(n), value(v), contentType("text/plain") {}
    
    void print() const {
        std::cout << "  📝 " << name << " = \"" << value << "\"";
        if (!contentType.empty() && contentType != "text/plain") {
            std::cout << " [" << contentType << "]";
        }
        std::cout << std::endl;
    }
};

// ============================================
// HTTP FORM PARSER CLASS
// ============================================

class HTTPFormParser {
private:
    std::map<std::string, FormField> fields;
    std::string contentType;
    std::string boundary;
    
    void parseURLEncoded(const std::string& body) {
        std::istringstream stream(body);
        std::string pair;
        
        while (std::getline(stream, pair, '&')) {
            size_t equalPos = pair.find('=');
            
            if (equalPos != std::string::npos) {
                std::string name = pair.substr(0, equalPos);
                std::string value = pair.substr(equalPos + 1);
                
                name = URLEncoder::decode(name);
                value = URLEncoder::decode(value);
                
                fields[name] = FormField(name, value);
            }
        }
    }
    
    void parseMultipartFormData(const std::string& body) {
        if (boundary.empty()) {
            std::cerr << "❌ No boundary found for multipart/form-data" << std::endl;
            return;
        }
        
        std::string delimiter = "--" + boundary;
        size_t pos = 0;
        
        while (pos < body.length()) {
            // Find next boundary
            size_t boundaryPos = body.find(delimiter, pos);
            if (boundaryPos == std::string::npos) break;
            
            pos = boundaryPos + delimiter.length();
            
            // Skip CRLF
            if (pos < body.length() && body[pos] == '\r') pos++;
            if (pos < body.length() && body[pos] == '\n') pos++;
            
            // Check for end boundary
            if (pos + 2 < body.length() && body.substr(pos, 2) == "--") {
                break;
            }
            
            // Find end of headers (double CRLF)
            size_t headersEnd = body.find("\r\n\r\n", pos);
            if (headersEnd == std::string::npos) break;
            
            std::string headers = body.substr(pos, headersEnd - pos);
            pos = headersEnd + 4;
            
            // Find next boundary to get content
            size_t nextBoundary = body.find(delimiter, pos);
            if (nextBoundary == std::string::npos) break;
            
            std::string content = body.substr(pos, nextBoundary - pos);
            
            // Remove trailing CRLF from content
            if (content.length() >= 2 && content.substr(content.length() - 2) == "\r\n") {
                content = content.substr(0, content.length() - 2);
            }
            
            // Parse headers
            FormField field = parseMultipartHeaders(headers);
            field.value = content;
            
            if (!field.name.empty()) {
                fields[field.name] = field;
            }
            
            pos = nextBoundary;
        }
    }
    
    FormField parseMultipartHeaders(const std::string& headers) {
        FormField field;
        std::istringstream stream(headers);
        std::string line;
        
        while (std::getline(stream, line)) {
            // Remove trailing \r
            if (!line.empty() && line[line.length() - 1] == '\r') {
                line = line.substr(0, line.length() - 1);
            }
            
            if (line.find("Content-Disposition:") == 0) {
                // Extract name
                size_t namePos = line.find("name=\"");
                if (namePos != std::string::npos) {
                    namePos += 6;
                    size_t nameEnd = line.find("\"", namePos);
                    field.name = line.substr(namePos, nameEnd - namePos);
                }
                
                // Extract filename if present
                size_t filenamePos = line.find("filename=\"");
                if (filenamePos != std::string::npos) {
                    filenamePos += 10;
                    size_t filenameEnd = line.find("\"", filenamePos);
                    field.value = "[FILE: " + line.substr(filenamePos, filenameEnd - filenamePos) + "]";
                }
            } else if (line.find("Content-Type:") == 0) {
                field.contentType = line.substr(14);
                // Trim whitespace
                field.contentType.erase(0, field.contentType.find_first_not_of(" \t"));
            }
        }
        
        return field;
    }
    
public:
    HTTPFormParser() {}
    
    bool parse(const std::string& requestBody, const std::string& contentTypeHeader) {
        fields.clear();
        contentType = contentTypeHeader;
        
        std::cout << "🔍 Parsing form data..." << std::endl;
        std::cout << "📋 Content-Type: " << contentType << std::endl;
        
        if (contentType.find("application/x-www-form-urlencoded") != std::string::npos) {
            parseURLEncoded(requestBody);
        } else if (contentType.find("multipart/form-data") != std::string::npos) {
            // Extract boundary
            size_t boundaryPos = contentType.find("boundary=");
            if (boundaryPos != std::string::npos) {
                boundary = contentType.substr(boundaryPos + 9);
                // Remove quotes if present
                if (!boundary.empty() && boundary[0] == '"') {
                    boundary = boundary.substr(1, boundary.length() - 2);
                }
            }
            
            parseMultipartFormData(requestBody);
        } else {
            std::cerr << "❌ Unsupported content type" << std::endl;
            return false;
        }
        
        std::cout << "✅ Parsed " << fields.size() << " field(s)" << std::endl;
        return true;
    }
    
    const FormField* getField(const std::string& name) const {
        auto it = fields.find(name);
        return (it != fields.end()) ? &it->second : nullptr;
    }
    
    std::string getValue(const std::string& name, const std::string& defaultValue = "") const {
        const FormField* field = getField(name);
        return field ? field->value : defaultValue;
    }
    
    bool hasField(const std::string& name) const {
        return fields.find(name) != fields.end();
    }
    
    const std::map<std::string, FormField>& getAllFields() const {
        return fields;
    }
    
    void printFields() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    PARSED FORM FIELDS                          ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (fields.empty()) {
            std::cout << "  (no fields)" << std::endl;
        } else {
            for (const auto& pair : fields) {
                pair.second.print();
            }
        }
        
        std::cout << "\nTotal fields: " << fields.size() << std::endl;
    }
    
    void printAsJSON() const {
        std::cout << "\n📄 JSON Representation:" << std::endl;
        std::cout << "{" << std::endl;
        
        auto it = fields.begin();
        while (it != fields.end()) {
            std::cout << "  \"" << it->second.name << "\": \"" << it->second.value << "\"";
            
            if (++it != fields.end()) {
                std::cout << ",";
            }
            std::cout << std::endl;
        }
        
        std::cout << "}" << std::endl;
    }
};

// ============================================
// HTTP REQUEST PARSER
// ============================================

class HTTPRequestParser {
private:
    std::string method;
    std::string path;
    std::map<std::string, std::string> headers;
    std::string body;
    
public:
    bool parse(const std::string& request) {
        std::istringstream stream(request);
        std::string line;
        
        // Parse request line
        if (std::getline(stream, line)) {
            std::istringstream requestLine(line);
            requestLine >> method >> path;
        }
        
        // Parse headers
        while (std::getline(stream, line) && line != "\r") {
            size_t colonPos = line.find(':');
            if (colonPos != std::string::npos) {
                std::string key = line.substr(0, colonPos);
                std::string value = line.substr(colonPos + 1);
                
                // Trim whitespace
                value.erase(0, value.find_first_not_of(" \t"));
                value.erase(value.find_last_not_of(" \t\r\n") + 1);
                
                headers[key] = value;
            }
        }
        
        // Parse body
        std::ostringstream bodyStream;
        while (std::getline(stream, line)) {
            bodyStream << line << "\n";
        }
        body = bodyStream.str();
        
        return true;
    }
    
    std::string getMethod() const { return method; }
    std::string getPath() const { return path; }
    std::string getHeader(const std::string& name) const {
        auto it = headers.find(name);
        return (it != headers.end()) ? it->second : "";
    }
    std::string getBody() const { return body; }
    
    void print() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                    HTTP REQUEST                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📨 Method: " << method << std::endl;
        std::cout << "🔗 Path: " << path << std::endl;
        std::cout << "\n📋 Headers:" << std::endl;
        for (const auto& header : headers) {
            std::cout << "  " << header.first << ": " << header.second << std::endl;
        }
        std::cout << "\n📄 Body (" << body.length() << " bytes):" << std::endl;
        std::cout << std::string(70, '─') << std::endl;
        std::cout << body;
        std::cout << std::string(70, '─') << std::endl;
    }
};

// ============================================
// DEMO REQUESTS
// ============================================

std::string getURLEncodedRequest() {
    return R"(POST /submit HTTP/1.1
Host: example.com
Content-Type: application/x-www-form-urlencoded
Content-Length: 85

username=john_doe&email=john%40example.com&password=SecurePass123&age=25&subscribe=on)";
}

std::string getMultipartRequest() {
    return R"(POST /upload HTTP/1.1
Host: example.com
Content-Type: multipart/form-data; boundary=----WebKitFormBoundary7MA4YWxkTrZu0gW
Content-Length: 428

------WebKitFormBoundary7MA4YWxkTrZu0gW
Content-Disposition: form-data; name="username"

alice_smith
------WebKitFormBoundary7MA4YWxkTrZu0gW
Content-Disposition: form-data; name="email"

alice@example.com
------WebKitFormBoundary7MA4YWxkTrZu0gW
Content-Disposition: form-data; name="avatar"; filename="profile.jpg"
Content-Type: image/jpeg

[Binary image data would be here]
------WebKitFormBoundary7MA4YWxkTrZu0gW
Content-Disposition: form-data; name="bio"

Software developer and tech enthusiast
------WebKitFormBoundary7MA4YWxkTrZu0gW--
)";
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║          HTTP FORM PARSER                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nSelect demo:" << std::endl;
    std::cout << "  1. URL-encoded form (application/x-www-form-urlencoded)" << std::endl;
    std::cout << "  2. Multipart form (multipart/form-data)" << std::endl;
    std::cout << "  3. Both" << std::endl;
    std::cout << "\nChoice: ";
    
    int choice;
    std::cin >> choice;
    
    if (choice == 1 || choice == 3) {
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO 1: URL-ENCODED FORM" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        HTTPRequestParser requestParser;
        requestParser.parse(getURLEncodedRequest());
        requestParser.print();
        
        HTTPFormParser formParser;
        formParser.parse(requestParser.getBody(), requestParser.getHeader("Content-Type"));
        formParser.printFields();
        formParser.printAsJSON();
    }
    
    if (choice == 2 || choice == 3) {
        std::cout << "\n" << std::string(80, '═') << std::endl;
        std::cout << "DEMO 2: MULTIPART FORM DATA" << std::endl;
        std::cout << std::string(80, '═') << std::endl;
        
        HTTPRequestParser requestParser;
        requestParser.parse(getMultipartRequest());
        requestParser.print();
        
        HTTPFormParser formParser;
        formParser.parse(requestParser.getBody(), requestParser.getHeader("Content-Type"));
        formParser.printFields();
        formParser.printAsJSON();
    }
    
    std::cout << "\n";
    return 0;
}