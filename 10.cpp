#include <iostream>
#include <fstream>
#include <vector>
#include <cstdint>
#include <cstring>
#include <memory>

// BMP File Header (14 bytes)
#pragma pack(push, 1)
struct BMPFileHeader {
    uint16_t fileType{0x4D42};  // File type always BM (0x4D42)
    uint32_t fileSize{0};        // Size of the file in bytes
    uint16_t reserved1{0};       // Always 0
    uint16_t reserved2{0};       // Always 0
    uint32_t offsetData{0};      // Start position of pixel data
};

// BMP Info Header (40 bytes)
struct BMPInfoHeader {
    uint32_t size{0};            // Size of this header (40 bytes)
    int32_t width{0};            // Width of bitmap in pixels
    int32_t height{0};           // Height of bitmap in pixels
    uint16_t planes{1};          // Number of color planes (must be 1)
    uint16_t bitCount{0};        // Bits per pixel (1, 4, 8, 24, or 32)
    uint32_t compression{0};     // Compression type (0 = uncompressed)
    uint32_t sizeImage{0};       // Image size (can be 0 for uncompressed)
    int32_t xPixelsPerMeter{0};  // Horizontal resolution
    int32_t yPixelsPerMeter{0};  // Vertical resolution
    uint32_t colorsUsed{0};      // Number of colors in palette
    uint32_t colorsImportant{0}; // Important colors
};
#pragma pack(pop)

class GrayscaleImage {
private:
    uint8_t* pixels;     // Dynamically allocated grayscale pixel data
    int32_t width;
    int32_t height;
    
public:
    GrayscaleImage() : pixels(nullptr), width(0), height(0) {}
    
    GrayscaleImage(int32_t w, int32_t h) 
        : width(w), height(h) {
        pixels = new uint8_t[width * height];
        std::memset(pixels, 0, width * height);
    }
    
    ~GrayscaleImage() {
        delete[] pixels;
    }
    
    // Copy constructor
    GrayscaleImage(const GrayscaleImage& other) 
        : width(other.width), height(other.height) {
        pixels = new uint8_t[width * height];
        std::memcpy(pixels, other.pixels, width * height);
    }
    
    // Copy assignment operator
    GrayscaleImage& operator=(const GrayscaleImage& other) {
        if (this != &other) {
            delete[] pixels;
            width = other.width;
            height = other.height;
            pixels = new uint8_t[width * height];
            std::memcpy(pixels, other.pixels, width * height);
        }
        return *this;
    }
    
    // Load BMP image and convert to grayscale
    bool loadFromBMP(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        
        if (!file.is_open()) {
            std::cerr << "Error: Could not open file " << filename << std::endl;
            return false;
        }
        
        // Read file header
        BMPFileHeader fileHeader;
        file.read(reinterpret_cast<char*>(&fileHeader), sizeof(fileHeader));
        
        if (fileHeader.fileType != 0x4D42) {
            std::cerr << "Error: Not a valid BMP file" << std::endl;
            return false;
        }
        
        // Read info header
        BMPInfoHeader infoHeader;
        file.read(reinterpret_cast<char*>(&infoHeader), sizeof(infoHeader));
        
        width = infoHeader.width;
        height = infoHeader.height;
        
        std::cout << "Loading BMP: " << width << "x" << height 
                  << " (" << infoHeader.bitCount << " bits per pixel)" << std::endl;
        
        // Only support 24-bit BMP for simplicity
        if (infoHeader.bitCount != 24) {
            std::cerr << "Error: Only 24-bit BMP files are supported" << std::endl;
            return false;
        }
        
        // Allocate memory for grayscale pixels
        delete[] pixels;
        pixels = new uint8_t[width * height];
        
        // Move to pixel data
        file.seekg(fileHeader.offsetData, std::ios::beg);
        
        // BMP rows are padded to multiples of 4 bytes
        int rowPadding = (4 - (width * 3) % 4) % 4;
        
        // Read pixel data (BMP stores from bottom to top)
        for (int32_t y = height - 1; y >= 0; y--) {
            for (int32_t x = 0; x < width; x++) {
                uint8_t bgr[3];
                file.read(reinterpret_cast<char*>(bgr), 3);
                
                // Convert BGR to grayscale using luminosity method
                // Gray = 0.299*R + 0.587*G + 0.114*B
                uint8_t gray = static_cast<uint8_t>(
                    0.114 * bgr[0] +  // Blue
                    0.587 * bgr[1] +  // Green
                    0.299 * bgr[2]    // Red
                );
                
                pixels[y * width + x] = gray;
            }
            // Skip padding bytes
            file.seekg(rowPadding, std::ios::cur);
        }
        
        file.close();
        std::cout << "Image loaded successfully!" << std::endl;
        return true;
    }
    
    // Save grayscale image as BMP
    bool saveToBMP(const std::string& filename) const {
        if (pixels == nullptr) {
            std::cerr << "Error: No image data to save" << std::endl;
            return false;
        }
        
        std::ofstream file(filename, std::ios::binary);
        
        if (!file.is_open()) {
            std::cerr << "Error: Could not create file " << filename << std::endl;
            return false;
        }
        
        // Calculate padding
        int rowPadding = (4 - (width * 3) % 4) % 4;
        int rowSize = width * 3 + rowPadding;
        
        // Prepare headers
        BMPFileHeader fileHeader;
        fileHeader.fileSize = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader) + rowSize * height;
        fileHeader.offsetData = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader);
        
        BMPInfoHeader infoHeader;
        infoHeader.size = sizeof(BMPInfoHeader);
        infoHeader.width = width;
        infoHeader.height = height;
        infoHeader.bitCount = 24;
        infoHeader.sizeImage = rowSize * height;
        
        // Write headers
        file.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
        file.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
        
        // Write pixel data
        uint8_t padding[3] = {0, 0, 0};
        
        for (int32_t y = height - 1; y >= 0; y--) {
            for (int32_t x = 0; x < width; x++) {
                uint8_t gray = pixels[y * width + x];
                uint8_t bgr[3] = {gray, gray, gray};
                file.write(reinterpret_cast<const char*>(bgr), 3);
            }
            file.write(reinterpret_cast<const char*>(padding), rowPadding);
        }
        
        file.close();
        std::cout << "Image saved to " << filename << std::endl;
        return true;
    }
    
    // Get pixel value at (x, y)
    uint8_t getPixel(int32_t x, int32_t y) const {
        if (x < 0 || x >= width || y < 0 || y >= height) {
            return 0;
        }
        return pixels[y * width + x];
    }
    
    // Set pixel value at (x, y)
    void setPixel(int32_t x, int32_t y, uint8_t value) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            pixels[y * width + x] = value;
        }
    }
    
    // Get image dimensions
    int32_t getWidth() const { return width; }
    int32_t getHeight() const { return height; }
    
    // Get raw pixel data
    const uint8_t* getData() const { return pixels; }
    
    // Print image statistics
    void printStats() const {
        if (pixels == nullptr) {
            std::cout << "No image loaded" << std::endl;
            return;
        }
        
        uint32_t sum = 0;
        uint8_t minVal = 255;
        uint8_t maxVal = 0;
        
        for (int32_t i = 0; i < width * height; i++) {
            sum += pixels[i];
            if (pixels[i] < minVal) minVal = pixels[i];
            if (pixels[i] > maxVal) maxVal = pixels[i];
        }
        
        double average = static_cast<double>(sum) / (width * height);
        
        std::cout << "\n--- Image Statistics ---" << std::endl;
        std::cout << "Dimensions: " << width << "x" << height << std::endl;
        std::cout << "Total Pixels: " << (width * height) << std::endl;
        std::cout << "Min Intensity: " << static_cast<int>(minVal) << std::endl;
        std::cout << "Max Intensity: " << static_cast<int>(maxVal) << std::endl;
        std::cout << "Average Intensity: " << average << std::endl;
        std::cout << "Memory Used: " << (width * height) << " bytes" << std::endl;
        std::cout << "------------------------\n" << std::endl;
    }
    
    // Print a small ASCII representation
    void printASCII(int scale = 8) const {
        if (pixels == nullptr) return;
        
        const char* grayChars = " .:-=+*#%@";
        int numChars = 10;
        
        std::cout << "\nASCII Preview (scaled " << scale << "x):" << std::endl;
        
        for (int32_t y = 0; y < height; y += scale) {
            for (int32_t x = 0; x < width; x += scale) {
                uint8_t gray = pixels[y * width + x];
                int charIndex = (gray * numChars) / 256;
                std::cout << grayChars[charIndex];
            }
            std::cout << std::endl;
        }
    }
    
    // Apply simple threshold
    void threshold(uint8_t thresholdValue) {
        for (int32_t i = 0; i < width * height; i++) {
            pixels[i] = (pixels[i] >= thresholdValue) ? 255 : 0;
        }
    }
    
    // Invert colors
    void invert() {
        for (int32_t i = 0; i < width * height; i++) {
            pixels[i] = 255 - pixels[i];
        }
    }
    
    // Adjust brightness
    void adjustBrightness(int adjustment) {
        for (int32_t i = 0; i < width * height; i++) {
            int newValue = pixels[i] + adjustment;
            pixels[i] = static_cast<uint8_t>(
                std::max(0, std::min(255, newValue))
            );
        }
    }
};

// Function to create a simple test BMP image
void createTestBMP(const std::string& filename, int width, int height) {
    std::ofstream file(filename, std::ios::binary);
    
    BMPFileHeader fileHeader;
    BMPInfoHeader infoHeader;
    
    int rowPadding = (4 - (width * 3) % 4) % 4;
    int rowSize = width * 3 + rowPadding;
    
    fileHeader.fileSize = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader) + rowSize * height;
    fileHeader.offsetData = sizeof(BMPFileHeader) + sizeof(BMPInfoHeader);
    
    infoHeader.size = sizeof(BMPInfoHeader);
    infoHeader.width = width;
    infoHeader.height = height;
    infoHeader.bitCount = 24;
    infoHeader.sizeImage = rowSize * height;
    
    file.write(reinterpret_cast<const char*>(&fileHeader), sizeof(fileHeader));
    file.write(reinterpret_cast<const char*>(&infoHeader), sizeof(infoHeader));
    
    uint8_t padding[3] = {0, 0, 0};
    
    // Create a gradient pattern
    for (int y = height - 1; y >= 0; y--) {
        for (int x = 0; x < width; x++) {
            uint8_t r = static_cast<uint8_t>((x * 255) / width);
            uint8_t g = static_cast<uint8_t>((y * 255) / height);
            uint8_t b = 128;
            uint8_t bgr[3] = {b, g, r};
            file.write(reinterpret_cast<const char*>(bgr), 3);
        }
        file.write(reinterpret_cast<const char*>(padding), rowPadding);
    }
    
    file.close();
    std::cout << "Test BMP created: " << filename << std::endl;
}

int main() {
    std::cout << "=== Grayscale Image Loader Demo ===" << std::endl;
    
    // Create a test BMP image
    std::cout << "\nCreating test image..." << std::endl;
    createTestBMP("test_input.bmp", 200, 150);
    
    // Load and convert to grayscale
    std::cout << "\nLoading image..." << std::endl;
    GrayscaleImage image;
    
    if (image.loadFromBMP("test_input.bmp")) {
        // Print statistics
        image.printStats();
        
        // Print ASCII preview
        image.printASCII(4);
        
        // Save grayscale version
        image.saveToBMP("grayscale_output.bmp");
        
        // Apply threshold
        GrayscaleImage thresholded = image;
        thresholded.threshold(128);
        thresholded.saveToBMP("threshold_output.bmp");
        std::cout << "Threshold image saved" << std::endl;
        
        // Invert colors
        GrayscaleImage inverted = image;
        inverted.invert();
        inverted.saveToBMP("inverted_output.bmp");
        std::cout << "Inverted image saved" << std::endl;
        
        // Adjust brightness
        GrayscaleImage brightened = image;
        brightened.adjustBrightness(50);
        brightened.saveToBMP("brightened_output.bmp");
        std::cout << "Brightened image saved" << std::endl;
        
        GrayscaleImage darkened = image;
        darkened.adjustBrightness(-50);
        darkened.saveToBMP("darkened_output.bmp");
        std::cout << "Darkened image saved" << std::endl;
    }
    
    std::cout << "\n=== Demo Complete ===" << std::endl;
    std::cout << "Generated files:" << std::endl;
    std::cout << "  - test_input.bmp (original color image)" << std::endl;
    std::cout << "  - grayscale_output.bmp (grayscale conversion)" << std::endl;
    std::cout << "  - threshold_output.bmp (binary threshold)" << std::endl;
    std::cout << "  - inverted_output.bmp (inverted colors)" << std::endl;
    std::cout << "  - brightened_output.bmp (brightness +50)" << std::endl;
    std::cout << "  - darkened_output.bmp (brightness -50)" << std::endl;
    
    return 0;
}