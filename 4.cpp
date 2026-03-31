#include <iostream>
#include <fstream>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 3) {
        std::cerr << "Usage: " << argv[0] << " <source_file> <destination_file>" << std::endl;
        return 1;
    }
    
    std::ifstream source(argv[1], std::ios::binary);
    if (!source.is_open()) {
        std::cerr << "Error: Could not open source file " << argv[1] << std::endl;
        return 1;
    }
    
    std::ofstream destination(argv[2], std::ios::binary);
    if (!destination.is_open()) {
        std::cerr << "Error: Could not open destination file " << argv[2] << std::endl;
        source.close();
        return 1;
    }
    
    const size_t bufferSize = 8192;
    char buffer[bufferSize];
    
    while (source.read(buffer, bufferSize) || source.gcount() > 0) {
        destination.write(buffer, source.gcount());
        if (!destination) {
            std::cerr << "Error: Failed to write to destination file" << std::endl;
            source.close();
            destination.close();
            return 1;
        }
    }
    
    source.close();
    destination.close();
    
    std::cout << "File copied successfully from " << argv[1] << " to " << argv[2] << std::endl;
    
    return 0;
}