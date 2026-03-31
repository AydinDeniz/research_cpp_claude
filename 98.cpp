#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

struct LocalFileHeader {
    uint32_t signature = 0x04034b50;
    uint16_t versionNeeded = 20;
    uint16_t flags = 0;
    uint16_t compressionMethod = 0;
    uint16_t lastModTime = 0;
    uint16_t lastModDate = 0;
    uint32_t crc32 = 0;
    uint32_t compressedSize = 0;
    uint32_t uncompressedSize = 0;
    uint16_t filenameLength = 0;
    uint16_t extraFieldLength = 0;
};

struct CentralDirectoryHeader {
    uint32_t signature = 0x02014b50;
    uint16_t versionMadeBy = 20;
    uint16_t versionNeeded = 20;
    uint16_t flags = 0;
    uint16_t compressionMethod = 0;
    uint16_t lastModTime = 0;
    uint16_t lastModDate = 0;
    uint32_t crc32 = 0;
    uint32_t compressedSize = 0;
    uint32_t uncompressedSize = 0;
    uint16_t filenameLength = 0;
    uint16_t extraFieldLength = 0;
    uint16_t commentLength = 0;
    uint16_t diskNumberStart = 0;
    uint16_t internalFileAttributes = 0;
    uint32_t externalFileAttributes = 0;
    uint32_t relativeOffsetOfLocalHeader = 0;
};

struct EndOfCentralDirectory {
    uint32_t signature = 0x06054b50;
    uint16_t diskNumber = 0;
    uint16_t centralDirDisk = 0;
    uint16_t numEntriesThisDisk = 0;
    uint16_t numEntries = 0;
    uint32_t centralDirSize = 0;
    uint32_t centralDirOffset = 0;
    uint16_t commentLength = 0;
};

class CRC32 {
private:
    static uint32_t crcTable[256];
    static bool tableInitialized;

    static void initTable() {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t crc = i;
            for (int j = 0; j < 8; j++) {
                if (crc & 1) {
                    crc = (crc >> 1) ^ 0xEDB88320;
                } else {
                    crc >>= 1;
                }
            }
            crcTable[i] = crc;
        }
        tableInitialized = true;
    }

public:
    static uint32_t calculate(const std::vector<char>& data) {
        if (!tableInitialized) {
            initTable();
        }

        uint32_t crc = 0xFFFFFFFF;
        for (char byte : data) {
            crc = (crc >> 8) ^ crcTable[(crc ^ byte) & 0xFF];
        }
        return crc ^ 0xFFFFFFFF;
    }
};

uint32_t CRC32::crcTable[256];
bool CRC32::tableInitialized = false;

class ZipArchive {
private:
    std::ofstream output;
    std::vector<std::pair<CentralDirectoryHeader, std::string>> centralDirectory;
    fs::path basePath;

    void getDOSDateTime(uint16_t& date, uint16_t& time) {
        std::time_t now = std::time(nullptr);
        std::tm* tm = std::localtime(&now);
        
        date = ((tm->tm_year - 80) << 9) | ((tm->tm_mon + 1) << 5) | tm->tm_mday;
        time = (tm->tm_hour << 11) | (tm->tm_min << 5) | (tm->tm_sec / 2);
    }

    std::string getRelativePath(const fs::path& path) {
        std::string relative = fs::relative(path, basePath).string();
        std::replace(relative.begin(), relative.end(), '\\', '/');
        return relative;
    }

public:
    bool open(const std::string& filename) {
        output.open(filename, std::ios::binary);
        return output.is_open();
    }

    void setBasePath(const fs::path& path) {
        basePath = path;
    }

    void addFile(const fs::path& filepath) {
        std::ifstream file(filepath, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file: " << filepath << std::endl;
            return;
        }

        std::vector<char> fileData((std::istreambuf_iterator<char>(file)),
                                    std::istreambuf_iterator<char>());
        file.close();

        std::string relativePath = getRelativePath(filepath);

        LocalFileHeader lfh;
        getDOSDateTime(lfh.lastModDate, lfh.lastModTime);
        lfh.crc32 = CRC32::calculate(fileData);
        lfh.compressedSize = fileData.size();
        lfh.uncompressedSize = fileData.size();
        lfh.filenameLength = relativePath.length();

        uint32_t headerOffset = output.tellp();

        output.write(reinterpret_cast<char*>(&lfh.signature), 4);
        output.write(reinterpret_cast<char*>(&lfh.versionNeeded), 2);
        output.write(reinterpret_cast<char*>(&lfh.flags), 2);
        output.write(reinterpret_cast<char*>(&lfh.compressionMethod), 2);
        output.write(reinterpret_cast<char*>(&lfh.lastModTime), 2);
        output.write(reinterpret_cast<char*>(&lfh.lastModDate), 2);
        output.write(reinterpret_cast<char*>(&lfh.crc32), 4);
        output.write(reinterpret_cast<char*>(&lfh.compressedSize), 4);
        output.write(reinterpret_cast<char*>(&lfh.uncompressedSize), 4);
        output.write(reinterpret_cast<char*>(&lfh.filenameLength), 2);
        output.write(reinterpret_cast<char*>(&lfh.extraFieldLength), 2);
        output.write(relativePath.c_str(), relativePath.length());
        output.write(fileData.data(), fileData.size());

        CentralDirectoryHeader cdh;
        cdh.compressionMethod = lfh.compressionMethod;
        cdh.lastModTime = lfh.lastModTime;
        cdh.lastModDate = lfh.lastModDate;
        cdh.crc32 = lfh.crc32;
        cdh.compressedSize = lfh.compressedSize;
        cdh.uncompressedSize = lfh.uncompressedSize;
        cdh.filenameLength = lfh.filenameLength;
        cdh.relativeOffsetOfLocalHeader = headerOffset;

        centralDirectory.push_back({cdh, relativePath});

        std::cout << "Added: " << relativePath << " (" << fileData.size() << " bytes)" << std::endl;
    }

    void finalize() {
        uint32_t centralDirOffset = output.tellp();

        for (const auto& entry : centralDirectory) {
            const CentralDirectoryHeader& cdh = entry.first;
            const std::string& filename = entry.second;

            output.write(reinterpret_cast<const char*>(&cdh.signature), 4);
            output.write(reinterpret_cast<const char*>(&cdh.versionMadeBy), 2);
            output.write(reinterpret_cast<const char*>(&cdh.versionNeeded), 2);
            output.write(reinterpret_cast<const char*>(&cdh.flags), 2);
            output.write(reinterpret_cast<const char*>(&cdh.compressionMethod), 2);
            output.write(reinterpret_cast<const char*>(&cdh.lastModTime), 2);
            output.write(reinterpret_cast<const char*>(&cdh.lastModDate), 2);
            output.write(reinterpret_cast<const char*>(&cdh.crc32), 4);
            output.write(reinterpret_cast<const char*>(&cdh.compressedSize), 4);
            output.write(reinterpret_cast<const char*>(&cdh.uncompressedSize), 4);
            output.write(reinterpret_cast<const char*>(&cdh.filenameLength), 2);
            output.write(reinterpret_cast<const char*>(&cdh.extraFieldLength), 2);
            output.write(reinterpret_cast<const char*>(&cdh.commentLength), 2);
            output.write(reinterpret_cast<const char*>(&cdh.diskNumberStart), 2);
            output.write(reinterpret_cast<const char*>(&cdh.internalFileAttributes), 2);
            output.write(reinterpret_cast<const char*>(&cdh.externalFileAttributes), 4);
            output.write(reinterpret_cast<const char*>(&cdh.relativeOffsetOfLocalHeader), 4);
            output.write(filename.c_str(), filename.length());
        }

        uint32_t centralDirSize = static_cast<uint32_t>(output.tellp()) - centralDirOffset;

        EndOfCentralDirectory eocd;
        eocd.numEntriesThisDisk = centralDirectory.size();
        eocd.numEntries = centralDirectory.size();
        eocd.centralDirSize = centralDirSize;
        eocd.centralDirOffset = centralDirOffset;

        output.write(reinterpret_cast<char*>(&eocd.signature), 4);
        output.write(reinterpret_cast<char*>(&eocd.diskNumber), 2);
        output.write(reinterpret_cast<char*>(&eocd.centralDirDisk), 2);
        output.write(reinterpret_cast<char*>(&eocd.numEntriesThisDisk), 2);
        output.write(reinterpret_cast<char*>(&eocd.numEntries), 2);
        output.write(reinterpret_cast<char*>(&eocd.centralDirSize), 4);
        output.write(reinterpret_cast<char*>(&eocd.centralDirOffset), 4);
        output.write(reinterpret_cast<char*>(&eocd.commentLength), 2);
    }

    void close() {
        output.close();
    }
};

void zipDirectory(const std::string& dirPath, const std::string& outputZip) {
    if (!fs::exists(dirPath) || !fs::is_directory(dirPath)) {
        std::cerr << "Invalid directory path: " << dirPath << std::endl;
        return;
    }

    ZipArchive archive;
    if (!archive.open(outputZip)) {
        std::cerr << "Failed to create archive: " << outputZip << std::endl;
        return;
    }

    archive.setBasePath(dirPath);

    std::cout << "Zipping directory: " << dirPath << std::endl;

    for (const auto& entry : fs::recursive_directory_iterator(dirPath)) {
        if (fs::is_regular_file(entry)) {
            archive.addFile(entry.path());
        }
    }

    archive.finalize();
    archive.close();

    std::cout << "\nArchive created successfully: " << outputZip << std::endl;
}

int main() {
    std::string dirPath, outputZip;

    std::cout << "Enter directory path to zip: ";
    std::getline(std::cin, dirPath);

    std::cout << "Enter output zip file name: ";
    std::getline(std::cin, outputZip);

    if (outputZip.find(".zip") == std::string::npos) {
        outputZip += ".zip";
    }

    zipDirectory(dirPath, outputZip);

    return 0;
}