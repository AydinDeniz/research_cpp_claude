#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <iomanip>
#include <sstream>
#include <map>
#include <chrono>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #define SOCKET int
    #define INVALID_SOCKET -1
    #define SOCKET_ERROR -1
    #define closesocket close
#endif

// DNS Header Structure (12 bytes)
struct DNSHeader {
    uint16_t id;           // Identification number
    uint16_t flags;        // DNS flags
    uint16_t qdcount;      // Number of questions
    uint16_t ancount;      // Number of answers
    uint16_t nscount;      // Number of authority records
    uint16_t arcount;      // Number of additional records
};

// DNS Question Structure
struct DNSQuestion {
    std::string qname;     // Query name
    uint16_t qtype;        // Query type
    uint16_t qclass;       // Query class
};

// DNS Resource Record
struct DNSResourceRecord {
    std::string name;      // Domain name
    uint16_t type;         // Record type
    uint16_t rclass;       // Record class
    uint32_t ttl;          // Time to live
    uint16_t rdlength;     // Resource data length
    std::vector<uint8_t> rdata;  // Resource data
};

// DNS Query Types
enum DNSType {
    A = 1,          // IPv4 address
    NS = 2,         // Name server
    CNAME = 5,      // Canonical name
    SOA = 6,        // Start of authority
    PTR = 12,       // Pointer record
    MX = 15,        // Mail exchange
    TXT = 16,       // Text record
    AAAA = 28,      // IPv6 address
    SRV = 33,       // Service record
    ANY = 255       // All records
};

// DNS Response Codes
enum DNSResponseCode {
    NOERROR = 0,    // No error
    FORMERR = 1,    // Format error
    SERVFAIL = 2,   // Server failure
    NXDOMAIN = 3,   // Non-existent domain
    NOTIMP = 4,     // Not implemented
    REFUSED = 5     // Query refused
};

class DNSClient {
private:
    SOCKET sock;
    std::string dnsServer;
    int dnsPort;
    int timeout;
    
    std::string typeToString(uint16_t type) {
        static std::map<uint16_t, std::string> typeMap = {
            {1, "A"}, {2, "NS"}, {5, "CNAME"}, {6, "SOA"},
            {12, "PTR"}, {15, "MX"}, {16, "TXT"}, {28, "AAAA"},
            {33, "SRV"}, {255, "ANY"}
        };
        
        auto it = typeMap.find(type);
        if (it != typeMap.end()) {
            return it->second;
        }
        return "UNKNOWN(" + std::to_string(type) + ")";
    }
    
    std::string rcodeToString(uint8_t rcode) {
        static std::map<uint8_t, std::string> rcodeMap = {
            {0, "NOERROR"}, {1, "FORMERR"}, {2, "SERVFAIL"},
            {3, "NXDOMAIN"}, {4, "NOTIMP"}, {5, "REFUSED"}
        };
        
        auto it = rcodeMap.find(rcode);
        if (it != rcodeMap.end()) {
            return it->second;
        }
        return "UNKNOWN(" + std::to_string(rcode) + ")";
    }
    
    void encodeDomainName(const std::string& domain, std::vector<uint8_t>& buffer) {
        std::istringstream iss(domain);
        std::string label;
        
        while (std::getline(iss, label, '.')) {
            if (label.length() > 63) {
                throw std::runtime_error("Label too long: " + label);
            }
            
            buffer.push_back(static_cast<uint8_t>(label.length()));
            for (char c : label) {
                buffer.push_back(static_cast<uint8_t>(c));
            }
        }
        
        buffer.push_back(0);  // Null terminator
    }
    
    std::string decodeDomainName(const uint8_t* buffer, size_t bufferSize, 
                                 size_t& offset, size_t startOffset = 0) {
        std::string domain;
        bool jumped = false;
        size_t jumpOffset = offset;
        int jumps = 0;
        const int MAX_JUMPS = 10;  // Prevent infinite loops
        
        while (offset < bufferSize) {
            uint8_t length = buffer[offset];
            
            // Check for compression (pointer)
            if ((length & 0xC0) == 0xC0) {
                if (offset + 1 >= bufferSize) {
                    throw std::runtime_error("Invalid compression pointer");
                }
                
                if (!jumped) {
                    jumpOffset = offset + 2;
                }
                
                uint16_t pointer = ((length & 0x3F) << 8) | buffer[offset + 1];
                offset = pointer;
                jumped = true;
                
                if (++jumps > MAX_JUMPS) {
                    throw std::runtime_error("Too many compression jumps");
                }
                continue;
            }
            
            if (length == 0) {
                offset++;
                break;
            }
            
            if (length > 63) {
                throw std::runtime_error("Invalid label length");
            }
            
            offset++;
            
            if (offset + length > bufferSize) {
                throw std::runtime_error("Label extends beyond buffer");
            }
            
            if (!domain.empty()) {
                domain += ".";
            }
            
            domain.append(reinterpret_cast<const char*>(buffer + offset), length);
            offset += length;
        }
        
        if (jumped) {
            offset = jumpOffset;
        }
        
        return domain;
    }
    
    std::vector<uint8_t> buildQuery(const std::string& domain, uint16_t queryType) {
        std::vector<uint8_t> query;
        
        // DNS Header
        DNSHeader header;
        header.id = htons(static_cast<uint16_t>(rand() % 65536));
        header.flags = htons(0x0100);  // Standard query, recursion desired
        header.qdcount = htons(1);     // One question
        header.ancount = 0;
        header.nscount = 0;
        header.arcount = 0;
        
        // Add header to query
        query.insert(query.end(), reinterpret_cast<uint8_t*>(&header), 
                    reinterpret_cast<uint8_t*>(&header) + sizeof(DNSHeader));
        
        // Add question
        encodeDomainName(domain, query);
        
        // Add query type
        uint16_t qtype = htons(queryType);
        query.push_back(qtype >> 8);
        query.push_back(qtype & 0xFF);
        
        // Add query class (IN = Internet)
        uint16_t qclass = htons(1);
        query.push_back(qclass >> 8);
        query.push_back(qclass & 0xFF);
        
        return query;
    }
    
    DNSHeader parseHeader(const uint8_t* buffer) {
        DNSHeader header;
        memcpy(&header, buffer, sizeof(DNSHeader));
        
        header.id = ntohs(header.id);
        header.flags = ntohs(header.flags);
        header.qdcount = ntohs(header.qdcount);
        header.ancount = ntohs(header.ancount);
        header.nscount = ntohs(header.nscount);
        header.arcount = ntohs(header.arcount);
        
        return header;
    }
    
    DNSQuestion parseQuestion(const uint8_t* buffer, size_t bufferSize, size_t& offset) {
        DNSQuestion question;
        
        question.qname = decodeDomainName(buffer, bufferSize, offset);
        
        if (offset + 4 > bufferSize) {
            throw std::runtime_error("Question extends beyond buffer");
        }
        
        question.qtype = (buffer[offset] << 8) | buffer[offset + 1];
        offset += 2;
        
        question.qclass = (buffer[offset] << 8) | buffer[offset + 1];
        offset += 2;
        
        return question;
    }
    
    DNSResourceRecord parseResourceRecord(const uint8_t* buffer, size_t bufferSize, 
                                         size_t& offset) {
        DNSResourceRecord rr;
        
        rr.name = decodeDomainName(buffer, bufferSize, offset);
        
        if (offset + 10 > bufferSize) {
            throw std::runtime_error("Resource record extends beyond buffer");
        }
        
        rr.type = (buffer[offset] << 8) | buffer[offset + 1];
        offset += 2;
        
        rr.rclass = (buffer[offset] << 8) | buffer[offset + 1];
        offset += 2;
        
        rr.ttl = (buffer[offset] << 24) | (buffer[offset + 1] << 16) |
                 (buffer[offset + 2] << 8) | buffer[offset + 3];
        offset += 4;
        
        rr.rdlength = (buffer[offset] << 8) | buffer[offset + 1];
        offset += 2;
        
        if (offset + rr.rdlength > bufferSize) {
            throw std::runtime_error("Resource data extends beyond buffer");
        }
        
        rr.rdata.assign(buffer + offset, buffer + offset + rr.rdlength);
        offset += rr.rdlength;
        
        return rr;
    }
    
    std::string formatIPv4(const std::vector<uint8_t>& data) {
        if (data.size() != 4) {
            return "Invalid IPv4";
        }
        
        std::ostringstream oss;
        oss << static_cast<int>(data[0]) << "."
            << static_cast<int>(data[1]) << "."
            << static_cast<int>(data[2]) << "."
            << static_cast<int>(data[3]);
        return oss.str();
    }
    
    std::string formatIPv6(const std::vector<uint8_t>& data) {
        if (data.size() != 16) {
            return "Invalid IPv6";
        }
        
        std::ostringstream oss;
        oss << std::hex;
        for (size_t i = 0; i < 16; i += 2) {
            if (i > 0) oss << ":";
            oss << ((data[i] << 8) | data[i + 1]);
        }
        return oss.str();
    }
    
    std::string formatMX(const std::vector<uint8_t>& data, const uint8_t* buffer, 
                        size_t bufferSize) {
        if (data.size() < 2) {
            return "Invalid MX";
        }
        
        uint16_t preference = (data[0] << 8) | data[1];
        
        size_t offset = 0;
        // Create a temporary buffer for the MX name
        std::vector<uint8_t> tempBuffer(data.begin() + 2, data.end());
        std::string exchange = decodeDomainName(tempBuffer.data(), tempBuffer.size(), offset);
        
        std::ostringstream oss;
        oss << preference << " " << exchange;
        return oss.str();
    }
    
    std::string formatTXT(const std::vector<uint8_t>& data) {
        std::string result;
        size_t offset = 0;
        
        while (offset < data.size()) {
            uint8_t length = data[offset++];
            if (offset + length > data.size()) {
                break;
            }
            
            result.append(reinterpret_cast<const char*>(data.data() + offset), length);
            offset += length;
        }
        
        return result;
    }
    
    void printResourceRecord(const DNSResourceRecord& rr, const uint8_t* buffer, 
                            size_t bufferSize) {
        std::cout << "  " << std::left << std::setw(30) << rr.name;
        std::cout << std::setw(8) << rr.ttl;
        std::cout << std::setw(8) << typeToString(rr.type);
        
        switch (rr.type) {
            case A:
                std::cout << formatIPv4(rr.rdata);
                break;
                
            case AAAA:
                std::cout << formatIPv6(rr.rdata);
                break;
                
            case CNAME:
            case NS:
            case PTR: {
                size_t offset = 0;
                std::string name = decodeDomainName(rr.rdata.data(), rr.rdata.size(), offset);
                std::cout << name;
                break;
            }
                
            case MX:
                std::cout << formatMX(rr.rdata, buffer, bufferSize);
                break;
                
            case TXT:
                std::cout << "\"" << formatTXT(rr.rdata) << "\"";
                break;
                
            default:
                std::cout << "[" << rr.rdlength << " bytes]";
                break;
        }
        
        std::cout << std::endl;
    }
    
public:
    DNSClient(const std::string& server = "8.8.8.8", int port = 53, int timeoutMs = 5000)
        : dnsServer(server), dnsPort(port), timeout(timeoutMs), sock(INVALID_SOCKET) {
#ifdef _WIN32
        WSADATA wsaData;
        WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif
    }
    
    ~DNSClient() {
        if (sock != INVALID_SOCKET) {
            closesocket(sock);
        }
#ifdef _WIN32
        WSACleanup();
#endif
    }
    
    bool query(const std::string& domain, uint16_t queryType = A) {
        try {
            // Create UDP socket
            sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (sock == INVALID_SOCKET) {
                std::cerr << "Failed to create socket" << std::endl;
                return false;
            }
            
            // Set timeout
            struct timeval tv;
            tv.tv_sec = timeout / 1000;
            tv.tv_usec = (timeout % 1000) * 1000;
            setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv, sizeof(tv));
            
            // Setup DNS server address
            struct sockaddr_in serverAddr;
            memset(&serverAddr, 0, sizeof(serverAddr));
            serverAddr.sin_family = AF_INET;
            serverAddr.sin_port = htons(dnsPort);
            serverAddr.sin_addr.s_addr = inet_addr(dnsServer.c_str());
            
            // Build and send query
            std::vector<uint8_t> queryPacket = buildQuery(domain, queryType);
            
            std::cout << "Querying DNS server " << dnsServer << ":" << dnsPort 
                     << " for " << domain << " (type: " << typeToString(queryType) << ")" 
                     << std::endl;
            
            auto startTime = std::chrono::high_resolution_clock::now();
            
            int sent = sendto(sock, reinterpret_cast<const char*>(queryPacket.data()),
                            queryPacket.size(), 0,
                            reinterpret_cast<struct sockaddr*>(&serverAddr),
                            sizeof(serverAddr));
            
            if (sent == SOCKET_ERROR) {
                std::cerr << "Failed to send query" << std::endl;
                return false;
            }
            
            // Receive response
            uint8_t responseBuffer[512];
            struct sockaddr_in fromAddr;
            socklen_t fromLen = sizeof(fromAddr);
            
            int received = recvfrom(sock, reinterpret_cast<char*>(responseBuffer),
                                   sizeof(responseBuffer), 0,
                                   reinterpret_cast<struct sockaddr*>(&fromAddr),
                                   &fromLen);
            
            auto endTime = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
                endTime - startTime);
            
            if (received == SOCKET_ERROR) {
                std::cerr << "Failed to receive response (timeout or error)" << std::endl;
                return false;
            }
            
            std::cout << "Received " << received << " bytes in " 
                     << duration.count() << " ms" << std::endl;
            
            // Parse response
            parseResponse(responseBuffer, received);
            
            closesocket(sock);
            sock = INVALID_SOCKET;
            
            return true;
            
        } catch (const std::exception& e) {
            std::cerr << "Error: " << e.what() << std::endl;
            if (sock != INVALID_SOCKET) {
                closesocket(sock);
                sock = INVALID_SOCKET;
            }
            return false;
        }
    }
    
    void parseResponse(const uint8_t* buffer, size_t bufferSize) {
        if (bufferSize < sizeof(DNSHeader)) {
            throw std::runtime_error("Response too small");
        }
        
        // Parse header
        DNSHeader header = parseHeader(buffer);
        
        std::cout << "\n=== DNS Response ===" << std::endl;
        std::cout << "Transaction ID: 0x" << std::hex << header.id << std::dec << std::endl;
        
        uint8_t rcode = header.flags & 0x000F;
        bool isResponse = (header.flags & 0x8000) != 0;
        bool isAuthoritative = (header.flags & 0x0400) != 0;
        bool isTruncated = (header.flags & 0x0200) != 0;
        bool recursionDesired = (header.flags & 0x0100) != 0;
        bool recursionAvailable = (header.flags & 0x0080) != 0;
        
        std::cout << "Flags: " 
                 << (isResponse ? "Response" : "Query") << ", "
                 << (isAuthoritative ? "Authoritative" : "Non-authoritative") << ", "
                 << (isTruncated ? "Truncated" : "Not truncated") << std::endl;
        std::cout << "Response Code: " << rcodeToString(rcode) << std::endl;
        std::cout << "Questions: " << header.qdcount << std::endl;
        std::cout << "Answers: " << header.ancount << std::endl;
        std::cout << "Authority: " << header.nscount << std::endl;
        std::cout << "Additional: " << header.arcount << std::endl;
        
        size_t offset = sizeof(DNSHeader);
        
        // Parse questions
        if (header.qdcount > 0) {
            std::cout << "\n=== Questions ===" << std::endl;
            for (int i = 0; i < header.qdcount; i++) {
                DNSQuestion question = parseQuestion(buffer, bufferSize, offset);
                std::cout << "  " << question.qname << " (Type: " 
                         << typeToString(question.qtype) << ")" << std::endl;
            }
        }
        
        // Parse answers
        if (header.ancount > 0) {
            std::cout << "\n=== Answers ===" << std::endl;
            std::cout << "  " << std::left << std::setw(30) << "NAME"
                     << std::setw(8) << "TTL"
                     << std::setw(8) << "TYPE"
                     << "VALUE" << std::endl;
            std::cout << "  " << std::string(70, '-') << std::endl;
            
            for (int i = 0; i < header.ancount; i++) {
                DNSResourceRecord rr = parseResourceRecord(buffer, bufferSize, offset);
                printResourceRecord(rr, buffer, bufferSize);
            }
        }
        
        // Parse authority records
        if (header.nscount > 0) {
            std::cout << "\n=== Authority Records ===" << std::endl;
            for (int i = 0; i < header.nscount; i++) {
                DNSResourceRecord rr = parseResourceRecord(buffer, bufferSize, offset);
                printResourceRecord(rr, buffer, bufferSize);
            }
        }
        
        // Parse additional records
        if (header.arcount > 0) {
            std::cout << "\n=== Additional Records ===" << std::endl;
            for (int i = 0; i < header.arcount; i++) {
                DNSResourceRecord rr = parseResourceRecord(buffer, bufferSize, offset);
                printResourceRecord(rr, buffer, bufferSize);
            }
        }
        
        std::cout << std::endl;
    }
};

void demonstrateQueries() {
    DNSClient client;
    
    std::cout << "=== DNS Client Demonstration ===" << std::endl;
    std::cout << std::string(50, '=') << std::endl << std::endl;
    
    // A record query
    std::cout << "1. Querying A record for google.com" << std::endl;
    std::cout << std::string(50, '-') << std::endl;
    client.query("google.com", A);
    
    std::cout << "\n\n";
    
    // MX record query
    std::cout << "2. Querying MX records for gmail.com" << std::endl;
    std::cout << std::string(50, '-') << std::endl;
    client.query("gmail.com", MX);
    
    std::cout << "\n\n";
    
    // NS record query
    std::cout << "3. Querying NS records for example.com" << std::endl;
    std::cout << std::string(50, '-') << std::endl;
    client.query("example.com", NS);
    
    std::cout << "\n\n";
    
    // AAAA record query
    std::cout << "4. Querying AAAA record for google.com" << std::endl;
    std::cout << std::string(50, '-') << std::endl;
    client.query("google.com", AAAA);
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cout << "DNS Client - Query DNS servers and parse responses" << std::endl;
        std::cout << "Usage: " << argv[0] << " <domain> [type] [dns-server]" << std::endl;
        std::cout << "\nTypes: A, AAAA, MX, NS, CNAME, TXT, SOA, PTR, SRV, ANY" << std::endl;
        std::cout << "\nExamples:" << std::endl;
        std::cout << "  " << argv[0] << " google.com" << std::endl;
        std::cout << "  " << argv[0] << " google.com AAAA" << std::endl;
        std::cout << "  " << argv[0] << " gmail.com MX 1.1.1.1" << std::endl;
        
        std::cout << "\n--- Running demonstration mode ---\n" << std::endl;
        demonstrateQueries();
        
        return 0;
    }
    
    std::string domain = argv[1];
    uint16_t queryType = A;
    std::string dnsServer = "8.8.8.8";
    
    if (argc >= 3) {
        std::string typeStr = argv[2];
        std::transform(typeStr.begin(), typeStr.end(), typeStr.begin(), ::toupper);
        
        if (typeStr == "A") queryType = A;
        else if (typeStr == "AAAA") queryType = AAAA;
        else if (typeStr == "MX") queryType = MX;
        else if (typeStr == "NS") queryType = NS;
        else if (typeStr == "CNAME") queryType = CNAME;
        else if (typeStr == "TXT") queryType = TXT;
        else if (typeStr == "SOA") queryType = SOA;
        else if (typeStr == "PTR") queryType = PTR;
        else if (typeStr == "SRV") queryType = SRV;
        else if (typeStr == "ANY") queryType = ANY;
        else {
            std::cerr << "Unknown query type: " << typeStr << std::endl;
            return 1;
        }
    }
    
    if (argc >= 4) {
        dnsServer = argv[3];
    }
    
    DNSClient client(dnsServer);
    client.query(domain, queryType);
    
    return 0;
}