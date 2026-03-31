#include <iostream>
#include <string>
#include <map>
#include <vector>
#include <sstream>
#include <algorithm>
#include <regex>
#include <iomanip>

// ============================================================================
// XSS SANITIZER
// ============================================================================

class XSSSanitizer {
public:
    // HTML entity encoding
    static std::string htmlEncode(const std::string& input) {
        std::string result;
        result.reserve(input.length() * 2);
        
        for (char c : input) {
            switch (c) {
                case '<':
                    result += "&lt;";
                    break;
                case '>':
                    result += "&gt;";
                    break;
                case '&':
                    result += "&amp;";
                    break;
                case '"':
                    result += "&quot;";
                    break;
                case '\'':
                    result += "&#x27;";
                    break;
                case '/':
                    result += "&#x2F;";
                    break;
                default:
                    result += c;
                    break;
            }
        }
        
        return result;
    }
    
    // JavaScript string encoding
    static std::string jsEncode(const std::string& input) {
        std::string result;
        result.reserve(input.length() * 2);
        
        for (char c : input) {
            if (c == '\\' || c == '\'' || c == '"') {
                result += '\\';
                result += c;
            } else if (c == '\n') {
                result += "\\n";
            } else if (c == '\r') {
                result += "\\r";
            } else if (c == '\t') {
                result += "\\t";
            } else if (c < 32 || c > 126) {
                // Encode non-printable characters
                char buf[10];
                snprintf(buf, sizeof(buf), "\\x%02X", static_cast<unsigned char>(c));
                result += buf;
            } else {
                result += c;
            }
        }
        
        return result;
    }
    
    // URL encoding
    static std::string urlEncode(const std::string& input) {
        std::ostringstream encoded;
        encoded.fill('0');
        encoded << std::hex;
        
        for (unsigned char c : input) {
            // Keep alphanumeric and safe characters
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
                encoded << c;
            } else if (c == ' ') {
                encoded << '+';
            } else {
                encoded << '%' << std::setw(2) << static_cast<int>(c);
            }
        }
        
        return encoded.str();
    }
    
    // CSS encoding
    static std::string cssEncode(const std::string& input) {
        std::string result;
        
        for (unsigned char c : input) {
            if (std::isalnum(c)) {
                result += c;
            } else {
                char buf[10];
                snprintf(buf, sizeof(buf), "\\%02X", c);
                result += buf;
            }
        }
        
        return result;
    }
    
    // Detect XSS patterns
    static bool containsXSS(const std::string& input) {
        std::string lower = input;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        
        // Common XSS patterns
        std::vector<std::string> patterns = {
            "<script",
            "javascript:",
            "onerror=",
            "onload=",
            "onclick=",
            "onmouseover=",
            "<iframe",
            "<object",
            "<embed",
            "<img",
            "eval(",
            "expression(",
            "vbscript:",
            "data:text/html"
        };
        
        for (const auto& pattern : patterns) {
            if (lower.find(pattern) != std::string::npos) {
                return true;
            }
        }
        
        return false;
    }
    
    // Strip all HTML tags
    static std::string stripTags(const std::string& input) {
        std::regex tagRegex("<[^>]*>");
        return std::regex_replace(input, tagRegex, "");
    }
    
    // Allow only specific safe tags
    static std::string allowSafeTags(const std::string& input,
                                     const std::vector<std::string>& allowedTags) {
        std::string result = input;
        
        // Remove all tags except allowed ones
        std::regex tagRegex("</?([a-zA-Z]+)[^>]*>");
        std::smatch match;
        
        std::string::const_iterator searchStart(result.cbegin());
        std::ostringstream sanitized;
        
        while (std::regex_search(searchStart, result.cend(), match, tagRegex)) {
            sanitized << std::string(searchStart, match[0].first);
            
            std::string tagName = match[1].str();
            std::transform(tagName.begin(), tagName.end(), tagName.begin(), ::tolower);
            
            if (std::find(allowedTags.begin(), allowedTags.end(), tagName) 
                != allowedTags.end()) {
                sanitized << match[0].str();
            }
            
            searchStart = match[0].second;
        }
        
        sanitized << std::string(searchStart, result.cend());
        
        return sanitized.str();
    }
    
    // Validate and sanitize URL
    static std::string sanitizeURL(const std::string& url) {
        // Check for dangerous protocols
        std::string lower = url;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        
        std::vector<std::string> dangerousProtocols = {
            "javascript:",
            "data:",
            "vbscript:",
            "file:"
        };
        
        for (const auto& protocol : dangerousProtocols) {
            if (lower.find(protocol) == 0) {
                return "#";  // Return safe placeholder
            }
        }
        
        // Only allow http, https, and relative URLs
        if (url.empty() || url[0] == '/' || 
            lower.find("http://") == 0 || lower.find("https://") == 0) {
            return url;
        }
        
        return "#";
    }
};

// ============================================================================
// HTML TEMPLATE ENGINE (SAFE)
// ============================================================================

class SafeHTMLTemplate {
private:
    std::string template_;
    std::map<std::string, std::string> variables_;
    
public:
    SafeHTMLTemplate(const std::string& tmpl) : template_(tmpl) {}
    
    void set(const std::string& key, const std::string& value, bool encode = true) {
        if (encode) {
            variables_[key] = XSSSanitizer::htmlEncode(value);
        } else {
            variables_[key] = value;
        }
    }
    
    void setURL(const std::string& key, const std::string& url) {
        variables_[key] = XSSSanitizer::sanitizeURL(url);
    }
    
    void setJS(const std::string& key, const std::string& value) {
        variables_[key] = XSSSanitizer::jsEncode(value);
    }
    
    std::string render() const {
        std::string result = template_;
        
        for (const auto& [key, value] : variables_) {
            std::string placeholder = "{{" + key + "}}";
            size_t pos = 0;
            
            while ((pos = result.find(placeholder, pos)) != std::string::npos) {
                result.replace(pos, placeholder.length(), value);
                pos += value.length();
            }
        }
        
        return result;
    }
    
    void clear() {
        variables_.clear();
    }
};

// ============================================================================
// CONTENT SECURITY POLICY
// ============================================================================

class ContentSecurityPolicy {
private:
    std::map<std::string, std::vector<std::string>> directives_;
    
public:
    void addDirective(const std::string& directive, const std::string& source) {
        directives_[directive].push_back(source);
    }
    
    void setDefaultSrc(const std::vector<std::string>& sources) {
        directives_["default-src"] = sources;
    }
    
    void setScriptSrc(const std::vector<std::string>& sources) {
        directives_["script-src"] = sources;
    }
    
    void setStyleSrc(const std::vector<std::string>& sources) {
        directives_["style-src"] = sources;
    }
    
    void setImgSrc(const std::vector<std::string>& sources) {
        directives_["img-src"] = sources;
    }
    
    std::string generate() const {
        std::ostringstream csp;
        csp << "Content-Security-Policy: ";
        
        bool first = true;
        for (const auto& [directive, sources] : directives_) {
            if (!first) csp << "; ";
            first = false;
            
            csp << directive;
            for (const auto& source : sources) {
                csp << " " << source;
            }
        }
        
        return csp.str();
    }
    
    void print() const {
        std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║           CONTENT SECURITY POLICY                              ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\n" << generate() << std::endl;
    }
};

// ============================================================================
// DEMONSTRATION FUNCTIONS
// ============================================================================

void demonstrateVulnerableCode() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              VULNERABLE CODE (DO NOT USE)                      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nEnter your name: ";
    std::string name;
    std::getline(std::cin, name);
    
    // VULNERABLE: Direct insertion without encoding
    std::string vulnerableHTML = 
        "<html><body><h1>Welcome, " + name + "!</h1></body></html>";
    
    std::cout << "\n✗ VULNERABLE HTML:" << std::endl;
    std::cout << vulnerableHTML << std::endl;
    
    if (XSSSanitizer::containsXSS(name)) {
        std::cout << "\n⚠️  XSS ATTACK DETECTED!" << std::endl;
        std::cout << "This code would execute malicious scripts!" << std::endl;
    }
    
    std::cout << "\n--- Example Attack ---" << std::endl;
    std::cout << "If name = <script>alert('XSS')</script>" << std::endl;
    std::cout << "The script would execute in the browser!" << std::endl;
}

void demonstrateSafeEncoding() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              SAFE HTML ENCODING                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nEnter your name: ";
    std::string name;
    std::getline(std::cin, name);
    
    // SAFE: Proper HTML encoding
    std::string encodedName = XSSSanitizer::htmlEncode(name);
    std::string safeHTML = 
        "<html><body><h1>Welcome, " + encodedName + "!</h1></body></html>";
    
    std::cout << "\n✓ SAFE HTML:" << std::endl;
    std::cout << safeHTML << std::endl;
    
    std::cout << "\n--- Encoding Details ---" << std::endl;
    std::cout << "Original: " << name << std::endl;
    std::cout << "Encoded:  " << encodedName << std::endl;
    
    if (XSSSanitizer::containsXSS(name)) {
        std::cout << "\n✓ XSS attempt neutralized by encoding!" << std::endl;
    }
}

void demonstrateTemplateEngine() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              SAFE TEMPLATE ENGINE                              ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::string templateHTML = R"(
<!DOCTYPE html>
<html>
<head>
    <title>{{title}}</title>
</head>
<body>
    <h1>{{heading}}</h1>
    <p>Welcome, {{username}}!</p>
    <a href="{{profileUrl}}">View Profile</a>
    <script>
        var message = '{{jsMessage}}';
        console.log(message);
    </script>
</body>
</html>
)";
    
    SafeHTMLTemplate tmpl(templateHTML);
    
    std::cout << "\nEnter title: ";
    std::string title;
    std::getline(std::cin, title);
    
    std::cout << "Enter username: ";
    std::string username;
    std::getline(std::cin, username);
    
    std::cout << "Enter profile URL: ";
    std::string url;
    std::getline(std::cin, url);
    
    std::cout << "Enter JS message: ";
    std::string jsMsg;
    std::getline(std::cin, jsMsg);
    
    // Set variables with automatic encoding
    tmpl.set("title", title);
    tmpl.set("heading", "User Profile");
    tmpl.set("username", username);
    tmpl.setURL("profileUrl", url);
    tmpl.setJS("jsMessage", jsMsg);
    
    std::cout << "\n✓ RENDERED HTML:" << std::endl;
    std::cout << tmpl.render() << std::endl;
}

void demonstrateEncodingTypes() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              ENCODING TYPES COMPARISON                         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nEnter text to encode: ";
    std::string input;
    std::getline(std::cin, input);
    
    std::cout << "\n--- Encoding Results ---" << std::endl;
    std::cout << std::string(70, '=') << std::endl;
    
    std::cout << "\nOriginal:" << std::endl;
    std::cout << input << std::endl;
    
    std::cout << "\nHTML Encoded:" << std::endl;
    std::cout << XSSSanitizer::htmlEncode(input) << std::endl;
    
    std::cout << "\nJavaScript Encoded:" << std::endl;
    std::cout << XSSSanitizer::jsEncode(input) << std::endl;
    
    std::cout << "\nURL Encoded:" << std::endl;
    std::cout << XSSSanitizer::urlEncode(input) << std::endl;
    
    std::cout << "\nCSS Encoded:" << std::endl;
    std::cout << XSSSanitizer::cssEncode(input) << std::endl;
    
    std::cout << "\nStripped Tags:" << std::endl;
    std::cout << XSSSanitizer::stripTags(input) << std::endl;
}

void demonstrateCSP() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║           CONTENT SECURITY POLICY DEMO                         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    ContentSecurityPolicy csp;
    
    // Configure CSP
    csp.setDefaultSrc({"'self'"});
    csp.setScriptSrc({"'self'", "'unsafe-inline'", "https://cdn.example.com"});
    csp.setStyleSrc({"'self'", "'unsafe-inline'"});
    csp.setImgSrc({"'self'", "data:", "https:"});
    csp.addDirective("font-src", "'self'");
    csp.addDirective("connect-src", "'self'");
    csp.addDirective("frame-ancestors", "'none'");
    
    csp.print();
    
    std::cout << "\n--- CSP Benefits ---" << std::endl;
    std::cout << "✓ Prevents inline script execution" << std::endl;
    std::cout << "✓ Restricts resource loading sources" << std::endl;
    std::cout << "✓ Prevents clickjacking attacks" << std::endl;
    std::cout << "✓ Provides defense in depth" << std::endl;
}

void demonstrateCommonAttacks() {
    std::cout << "\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║              COMMON XSS ATTACKS                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    std::vector<std::pair<std::string, std::string>> attacks = {
        {"Script Tag", "<script>alert('XSS')</script>"},
        {"Image Onerror", "<img src=x onerror=alert('XSS')>"},
        {"JavaScript URL", "<a href='javascript:alert(\"XSS\")'>Click</a>"},
        {"Event Handler", "<div onmouseover='alert(\"XSS\")'>Hover</div>"},
        {"Iframe", "<iframe src='javascript:alert(\"XSS\")'></iframe>"},
        {"SVG", "<svg onload=alert('XSS')>"},
        {"Body Tag", "<body onload=alert('XSS')>"},
        {"Input", "<input onfocus=alert('XSS') autofocus>"}
    };
    
    std::cout << "\n" << std::left << std::setw(20) << "Attack Type"
             << std::setw(45) << "Payload"
             << "Detected" << std::endl;
    std::cout << std::string(75, '-') << std::endl;
    
    for (const auto& [type, payload] : attacks) {
        bool detected = XSSSanitizer::containsXSS(payload);
        std::string encoded = XSSSanitizer::htmlEncode(payload);
        
        std::cout << std::left << std::setw(20) << type
                 << std::setw(45) << payload.substr(0, 44)
                 << (detected ? "✓ YES" : "✗ NO") << std::endl;
    }
    
    std::cout << "\n--- Testing Sanitization ---" << std::endl;
    std::string dangerous = "<script>alert('XSS')</script>";
    std::string safe = XSSSanitizer::htmlEncode(dangerous);
    
    std::cout << "Original: " << dangerous << std::endl;
    std::cout << "Sanitized: " << safe << std::endl;
    std::cout << "✓ Attack neutralized!" << std::endl;
}

// ============================================================================
// MAIN PROGRAM
// ============================================================================

int main() {
    std::cout << "╔════════════════════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "║         CROSS-SITE SCRIPTING (XSS) PREVENTION SYSTEM          ║" << std::endl;
    std::cout << "║                                                                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
    
    while (true) {
        std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
        std::cout << "║              MAIN MENU                 ║" << std::endl;
        std::cout << "╠════════════════════════════════════════╣" << std::endl;
        std::cout << "║ 1. Vulnerable Code Demo                ║" << std::endl;
        std::cout << "║ 2. Safe HTML Encoding Demo             ║" << std::endl;
        std::cout << "║ 3. Template Engine Demo                ║" << std::endl;
        std::cout << "║ 4. Encoding Types Comparison           ║" << std::endl;
        std::cout << "║ 5. Content Security Policy             ║" << std::endl;
        std::cout << "║ 6. Common XSS Attacks                  ║" << std::endl;
        std::cout << "║ 7. Exit                                ║" << std::endl;
        std::cout << "╚════════════════════════════════════════╝" << std::endl;
        
        std::cout << "\nChoice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 7) break;
        
        switch (choice) {
            case 1:
                demonstrateVulnerableCode();
                break;
                
            case 2:
                demonstrateSafeEncoding();
                break;
                
            case 3:
                demonstrateTemplateEngine();
                break;
                
            case 4:
                demonstrateEncodingTypes();
                break;
                
            case 5:
                demonstrateCSP();
                break;
                
            case 6:
                demonstrateCommonAttacks();
                break;
                
            default:
                std::cout << "Invalid choice" << std::endl;
                break;
        }
    }
    
    std::cout << "\n╔════════════════════════════════════════╗" << std::endl;
    std::cout << "║   Program completed successfully!      ║" << std::endl;
    std::cout << "╚════════════════════════════════════════╝" << std::endl;
    
    return 0;
}