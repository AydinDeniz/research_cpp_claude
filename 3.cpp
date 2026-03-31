#include <iostream>
#include <fstream>
#include <string>
#include <sstream>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::cerr << "Usage: " << argv[0] << " <filename>" << std::endl;
        return 1;
    }
    
    std::ifstream file(argv[1]);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file " << argv[1] << std::endl;
        return 1;
    }
    
    int lines = 0;
    int words = 0;
    int characters = 0;
    std::string line;
    
    while (std::getline(file, line)) {
        lines++;
        characters += line.length() + 1;
        
        std::istringstream iss(line);
        std::string word;
        while (iss >> word) {
            words++;
        }
    }
    
    if (characters > 0) {
        characters--;
    }
    
    file.close();
    
    std::cout << "Lines: " << lines << std::endl;
    std::cout << "Words: " << words << std::endl;
    std::cout << "Characters: " << characters << std::endl;
    
    return 0;
}