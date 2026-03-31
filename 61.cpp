#include <iostream>
#include <string>
#include <vector>
#include <memory>
#include <map>
#include <sstream>
#include <iomanip>
#include <cstring>
#include <functional>
#include <stdexcept>
#include <ctime>

// ============================================================================
// SIMPLE PROTOBUF-STYLE SERIALIZER (Custom Implementation)
// ============================================================================

class ProtobufSerializer {
public:
    enum WireType {
        VARINT = 0,
        FIXED64 = 1,
        LENGTH_DELIMITED = 2,
        START_GROUP = 3,
        END_GROUP = 4,
        FIXED32 = 5
    };
    
private:
    std::vector<uint8_t> buffer_;
    size_t readPos_;
    
    void encodeVarint(uint64_t value) {
        while (value >= 0x80) {
            buffer_.push_back(static_cast<uint8_t>((value & 0x7F) | 0x80));
            value >>= 7;
        }
        buffer_.push_back(static_cast<uint8_t>(value & 0x7F));
    }
    
    uint64_t decodeVarint() {
        uint64_t result = 0;
        int shift = 0;
        
        while (readPos_ < buffer_.size()) {
            uint8_t byte = buffer_[readPos_++];
            result |= static_cast<uint64_t>(byte & 0x7F) << shift;
            
            if ((byte & 0x80) == 0) {
                break;
            }
            
            shift += 7;
        }
        
        return result;
    }
    
    void encodeTag(uint32_t fieldNumber, WireType wireType) {
        uint32_t tag = (fieldNumber << 3) | wireType;
        encodeVarint(tag);
    }
    
    std::pair<uint32_t, WireType> decodeTag() {
        uint64_t tag = decodeVarint();
        uint32_t fieldNumber = tag >> 3;
        WireType wireType = static_cast<WireType>(tag & 0x7);
        return {fieldNumber, wireType};
    }
    
public:
    ProtobufSerializer() : readPos_(0) {}
    
    void clear() {
        buffer_.clear();
        readPos_ = 0;
    }
    
    // Write methods
    void writeInt32(uint32_t fieldNumber, int32_t value) {
        encodeTag(fieldNumber, VARINT);
        encodeVarint(static_cast<uint64_t>(value));
    }
    
    void writeInt64(uint32_t fieldNumber, int64_t value) {
        encodeTag(fieldNumber, VARINT);
        encodeVarint(static_cast<uint64_t>(value));
    }
    
    void writeUInt32(uint32_t fieldNumber, uint32_t value) {
        encodeTag(fieldNumber, VARINT);
        encodeVarint(value);
    }
    
    void writeUInt64(uint32_t fieldNumber, uint64_t value) {
        encodeTag(fieldNumber, VARINT);
        encodeVarint(value);
    }
    
    void writeBool(uint32_t fieldNumber, bool value) {
        encodeTag(fieldNumber, VARINT);
        encodeVarint(value ? 1 : 0);
    }
    
    void writeString(uint32_t fieldNumber, const std::string& value) {
        encodeTag(fieldNumber, LENGTH_DELIMITED);
        encodeVarint(value.length());
        buffer_.insert(buffer_.end(), value.begin(), value.end());
    }
    
    void writeBytes(uint32_t fieldNumber, const std::vector<uint8_t>& value) {
        encodeTag(fieldNumber, LENGTH_DELIMITED);
        encodeVarint(value.size());
        buffer_.insert(buffer_.end(), value.begin(), value.end());
    }
    
    void writeDouble(uint32_t fieldNumber, double value) {
        encodeTag(fieldNumber, FIXED64);
        uint64_t bits;
        std::memcpy(&bits, &value, sizeof(double));
        
        for (int i = 0; i < 8; i++) {
            buffer_.push_back(static_cast<uint8_t>(bits & 0xFF));
            bits >>= 8;
        }
    }
    
    void writeFloat(uint32_t fieldNumber, float value) {
        encodeTag(fieldNumber, FIXED32);
        uint32_t bits;
        std::memcpy(&bits, &value, sizeof(float));
        
        for (int i = 0; i < 4; i++) {
            buffer_.push_back(static_cast<uint8_t>(bits & 0xFF));
            bits >>= 8;
        }
    }
    
    // Nested message support
    void writeMessage(uint32_t fieldNumber, const ProtobufSerializer& message) {
        writeBytes(fieldNumber, message.buffer_);
    }
    
    // Read methods
    void startReading(const std::vector<uint8_t>& data) {
        buffer_ = data;
        readPos_ = 0;
    }
    
    bool hasMore() const {
        return readPos_ < buffer_.size();
    }
    
    std::pair<uint32_t, WireType> readTag() {
        return decodeTag();
    }
    
    int32_t readInt32() {
        return static_cast<int32_t>(decodeVarint());
    }
    
    int64_t readInt64() {
        return static_cast<int64_t>(decodeVarint());
    }
    
    uint32_t readUInt32() {
        return static_cast<uint32_t>(decodeVarint());
    }
    
    uint64_t readUInt64() {
        return decodeVarint();
    }
    
    bool readBool() {
        return decodeVarint() != 0;
    }
    
    std::string readString() {
        uint64_t length = decodeVarint();
        std::string result(buffer_.begin() + readPos_, 
                          buffer_.begin() + readPos_ + length);
        readPos_ += length;
        return result;
    }
    
    std::vector<uint8_t> readBytes() {
        uint64_t length = decodeVarint();
        std::vector<uint8_t> result(buffer_.begin() + readPos_,
                                   buffer_.begin() + readPos_ + length);
        readPos_ += length;
        return result;
    }
    
    double readDouble() {
        uint64_t bits = 0;
        for (int i = 0; i < 8; i++) {
            bits |= static_cast<uint64_t>(buffer_[readPos_++]) << (i * 8);
        }
        
        double result;
        std::memcpy(&result, &bits, sizeof(double));
        return result;
    }
    
    float readFloat() {
        uint32_t bits = 0;
        for (int i = 0; i < 4; i++) {
            bits |= static_cast<uint32_t>(buffer_[readPos_++]) << (i * 8);
        }
        
        float result;
        std::memcpy(&result, &bits, sizeof(float));
        return result;
    }
    
    ProtobufSerializer readMessage() {
        auto bytes = readBytes();
        ProtobufSerializer message;
        message.startReading(bytes);
        return message;
    }
    
    const std::vector<uint8_t>& getData() const {
        return buffer_;
    }
    
    void printHex() const {
        std::cout << "Serialized data (" << buffer_.size() << " bytes): ";
        for (uint8_t byte : buffer_) {
            std::cout << std::hex << std::setw(2) << std::setfill('0') 
                     << static_cast<int>(byte) << " ";
        }
        std::cout << std::dec << std::endl;
    }
};

// Example message classes
class Address {
public:
    std::string street;
    std::string city;
    std::string zipCode;
    
    void serialize(ProtobufSerializer& serializer) const {
        serializer.writeString(1, street);
        serializer.writeString(2, city);
        serializer.writeString(3, zipCode);
    }
    
    void deserialize(ProtobufSerializer& serializer) {
        while (serializer.hasMore()) {
            auto [fieldNumber, wireType] = serializer.readTag();
            
            switch (fieldNumber) {
                case 1: street = serializer.readString(); break;
                case 2: city = serializer.readString(); break;
                case 3: zipCode = serializer.readString(); break;
                default: break;
            }
        }
    }
    
    void print() const {
        std::cout << "    Street: " << street << std::endl;
        std::cout << "    City: " << city << std::endl;
        std::cout << "    Zip: " << zipCode << std::endl;
    }
};

class Person {
public:
    int32_t id;
    std::string name;
    int32_t age;
    std::string email;
    Address address;
    std::vector<std::string> phoneNumbers;
    
    void serialize(ProtobufSerializer& serializer) const {
        serializer.writeInt32(1, id);
        serializer.writeString(2, name);
        serializer.writeInt32(3, age);
        serializer.writeString(4, email);
        
        // Nested message
        ProtobufSerializer addressSerializer;
        address.serialize(addressSerializer);
        serializer.writeMessage(5, addressSerializer);
        
        // Repeated field
        for (const auto& phone : phoneNumbers) {
            serializer.writeString(6, phone);
        }
    }
    
    void deserialize(ProtobufSerializer& serializer) {
        phoneNumbers.clear();
        
        while (serializer.hasMore()) {
            auto [fieldNumber, wireType] = serializer.readTag();
            
            switch (fieldNumber) {
                case 1: id = serializer.readInt32(); break;
                case 2: name = serializer.readString(); break;
                case 3: age = serializer.readInt32(); break;
                case 4: email = serializer.readString(); break;
                case 5: {
                    auto addrSerializer = serializer.readMessage();
                    address.deserialize(addrSerializer);
                    break;
                }
                case 6: phoneNumbers.push_back(serializer.readString()); break;
                default: break;
            }
        }
    }
    
    void print() const {
        std::cout << "  ID: " << id << std::endl;
        std::cout << "  Name: " << name << std::endl;
        std::cout << "  Age: " << age << std::endl;
        std::cout << "  Email: " << email << std::endl;
        std::cout << "  Address:" << std::endl;
        address.print();
        std::cout << "  Phone Numbers:" << std::endl;
        for (const auto& phone : phoneNumbers) {
            std::cout << "    - " << phone << std::endl;
        }
    }
};
