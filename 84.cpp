#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <functional>
#include <map>

// Simple Image class supporting PPM format
class Image {
private:
    int width;
    int height;
    int maxColor;
    std::vector<std::vector<std::vector<int>>> pixels; // [height][width][RGB]
    
public:
    Image() : width(0), height(0), maxColor(255) {}
    
    Image(int w, int h, int max = 255) 
        : width(w), height(h), maxColor(max) {
        pixels.resize(height, std::vector<std::vector<int>>(
            width, std::vector<int>(3, 0)));
    }
    
    // Getters
    int getWidth() const { return width; }
    int getHeight() const { return height; }
    int getMaxColor() const { return maxColor; }
    
    // Pixel access
    void setPixel(int x, int y, int r, int g, int b) {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            pixels[y][x][0] = std::clamp(r, 0, maxColor);
            pixels[y][x][1] = std::clamp(g, 0, maxColor);
            pixels[y][x][2] = std::clamp(b, 0, maxColor);
        }
    }
    
    void getPixel(int x, int y, int& r, int& g, int& b) const {
        if (x >= 0 && x < width && y >= 0 && y < height) {
            r = pixels[y][x][0];
            g = pixels[y][x][1];
            b = pixels[y][x][2];
        } else {
            r = g = b = 0;
        }
    }
    
    // Load PPM image (P3 format - ASCII)
    bool loadPPM(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Cannot open file " << filename << std::endl;
            return false;
        }
        
        std::string magic;
        file >> magic;
        
        if (magic != "P3") {
            std::cerr << "Error: Only P3 PPM format supported" << std::endl;
            return false;
        }
        
        // Skip comments
        char c;
        file >> std::ws;
        while (file.peek() == '#') {
            file.ignore(256, '\n');
            file >> std::ws;
        }
        
        file >> width >> height >> maxColor;
        
        pixels.resize(height, std::vector<std::vector<int>>(
            width, std::vector<int>(3, 0)));
        
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                int r, g, b;
                file >> r >> g >> b;
                setPixel(x, y, r, g, b);
            }
        }
        
        file.close();
        std::cout << "Loaded image: " << width << "x" << height << std::endl;
        return true;
    }
    
    // Save PPM image (P3 format - ASCII)
    bool savePPM(const std::string& filename) const {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Cannot create file " << filename << std::endl;
            return false;
        }
        
        file << "P3\n";
        file << "# Created by Image Filter Program\n";
        file << width << " " << height << "\n";
        file << maxColor << "\n";
        
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width; x++) {
                file << pixels[y][x][0] << " "
                     << pixels[y][x][1] << " "
                     << pixels[y][x][2];
                if (x < width - 1) file << "  ";
            }
            file << "\n";
        }
        
        file.close();
        std::cout << "Saved image: " << filename << std::endl;
        return true;
    }
    
    // Create a copy
    Image clone() const {
        Image copy(width, height, maxColor);
        copy.pixels = pixels;
        return copy;
    }
    
    // Generate test pattern
    static Image createTestPattern(int w, int h) {
        Image img(w, h);
        
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int r = (x * 255) / w;
                int g = (y * 255) / h;
                int b = ((x + y) * 255) / (w + h);
                img.setPixel(x, y, r, g, b);
            }
        }
        
        return img;
    }
    
    // Generate gradient
    static Image createGradient(int w, int h) {
        Image img(w, h);
        
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                int value = (x * 255) / w;
                img.setPixel(x, y, value, value, value);
            }
        }
        
        return img;
    }
    
    // Generate checkerboard
    static Image createCheckerboard(int w, int h, int squareSize = 32) {
        Image img(w, h);
        
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                bool isWhite = ((x / squareSize) + (y / squareSize)) % 2 == 0;
                int value = isWhite ? 255 : 0;
                img.setPixel(x, y, value, value, value);
            }
        }
        
        return img;
    }
};

// Filter base class
class Filter {
public:
    virtual ~Filter() {}
    virtual Image apply(const Image& input) const = 0;
    virtual std::string getName() const = 0;
};

// Grayscale filter
class GrayscaleFilter : public Filter {
public:
    Image apply(const Image& input) const override {
        Image output = input.clone();
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                int r, g, b;
                input.getPixel(x, y, r, g, b);
                
                // Use luminosity method
                int gray = static_cast<int>(0.299 * r + 0.587 * g + 0.114 * b);
                
                output.setPixel(x, y, gray, gray, gray);
            }
        }
        
        return output;
    }
    
    std::string getName() const override {
        return "Grayscale";
    }
};

// Brightness filter
class BrightnessFilter : public Filter {
private:
    int adjustment;
    
public:
    BrightnessFilter(int adj) : adjustment(adj) {}
    
    Image apply(const Image& input) const override {
        Image output = input.clone();
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                int r, g, b;
                input.getPixel(x, y, r, g, b);
                
                output.setPixel(x, y, r + adjustment, g + adjustment, b + adjustment);
            }
        }
        
        return output;
    }
    
    std::string getName() const override {
        return "Brightness(" + std::to_string(adjustment) + ")";
    }
};

// Contrast filter
class ContrastFilter : public Filter {
private:
    double factor;
    
public:
    ContrastFilter(double f) : factor(f) {}
    
    Image apply(const Image& input) const override {
        Image output = input.clone();
        double contrast = (259.0 * (factor + 255.0)) / (255.0 * (259.0 - factor));
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                int r, g, b;
                input.getPixel(x, y, r, g, b);
                
                int newR = static_cast<int>(contrast * (r - 128) + 128);
                int newG = static_cast<int>(contrast * (g - 128) + 128);
                int newB = static_cast<int>(contrast * (b - 128) + 128);
                
                output.setPixel(x, y, newR, newG, newB);
            }
        }
        
        return output;
    }
    
    std::string getName() const override {
        return "Contrast(" + std::to_string(factor) + ")";
    }
};

// Convolution filter base
class ConvolutionFilter : public Filter {
protected:
    std::vector<std::vector<double>> kernel;
    double divisor;
    
    Image applyKernel(const Image& input) const {
        Image output = input.clone();
        int kernelSize = kernel.size();
        int offset = kernelSize / 2;
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                double sumR = 0, sumG = 0, sumB = 0;
                
                for (int ky = 0; ky < kernelSize; ky++) {
                    for (int kx = 0; kx < kernelSize; kx++) {
                        int px = x + kx - offset;
                        int py = y + ky - offset;
                        
                        int r, g, b;
                        input.getPixel(px, py, r, g, b);
                        
                        double weight = kernel[ky][kx];
                        sumR += r * weight;
                        sumG += g * weight;
                        sumB += b * weight;
                    }
                }
                
                output.setPixel(x, y, 
                    static_cast<int>(sumR / divisor),
                    static_cast<int>(sumG / divisor),
                    static_cast<int>(sumB / divisor));
            }
        }
        
        return output;
    }
    
public:
    Image apply(const Image& input) const override {
        return applyKernel(input);
    }
};

// Blur filter
class BlurFilter : public ConvolutionFilter {
public:
    BlurFilter() {
        // 3x3 box blur kernel
        kernel = {
            {1, 1, 1},
            {1, 1, 1},
            {1, 1, 1}
        };
        divisor = 9.0;
    }
    
    std::string getName() const override {
        return "Blur";
    }
};

// Gaussian blur filter
class GaussianBlurFilter : public ConvolutionFilter {
public:
    GaussianBlurFilter() {
        // 5x5 Gaussian kernel
        kernel = {
            {1,  4,  6,  4, 1},
            {4, 16, 24, 16, 4},
            {6, 24, 36, 24, 6},
            {4, 16, 24, 16, 4},
            {1,  4,  6,  4, 1}
        };
        divisor = 256.0;
    }
    
    std::string getName() const override {
        return "Gaussian Blur";
    }
};

// Sharpen filter
class SharpenFilter : public ConvolutionFilter {
public:
    SharpenFilter() {
        // 3x3 sharpen kernel
        kernel = {
            { 0, -1,  0},
            {-1,  5, -1},
            { 0, -1,  0}
        };
        divisor = 1.0;
    }
    
    std::string getName() const override {
        return "Sharpen";
    }
};

// Edge detection filter
class EdgeDetectionFilter : public ConvolutionFilter {
public:
    EdgeDetectionFilter() {
        // Laplacian kernel
        kernel = {
            {-1, -1, -1},
            {-1,  8, -1},
            {-1, -1, -1}
        };
        divisor = 1.0;
    }
    
    std::string getName() const override {
        return "Edge Detection";
    }
};

// Emboss filter
class EmbossFilter : public ConvolutionFilter {
public:
    EmbossFilter() {
        kernel = {
            {-2, -1,  0},
            {-1,  1,  1},
            { 0,  1,  2}
        };
        divisor = 1.0;
    }
    
    std::string getName() const override {
        return "Emboss";
    }
};

// Invert filter
class InvertFilter : public Filter {
public:
    Image apply(const Image& input) const override {
        Image output = input.clone();
        int maxColor = input.getMaxColor();
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                int r, g, b;
                input.getPixel(x, y, r, g, b);
                
                output.setPixel(x, y, maxColor - r, maxColor - g, maxColor - b);
            }
        }
        
        return output;
    }
    
    std::string getName() const override {
        return "Invert";
    }
};

// Sepia filter
class SepiaFilter : public Filter {
public:
    Image apply(const Image& input) const override {
        Image output = input.clone();
        
        for (int y = 0; y < input.getHeight(); y++) {
            for (int x = 0; x < input.getWidth(); x++) {
                int r, g, b;
                input.getPixel(x, y, r, g, b);
                
                int tr = static_cast<int>(0.393 * r + 0.769 * g + 0.189 * b);
                int tg = static_cast<int>(0.349 * r + 0.686 * g + 0.168 * b);
                int tb = static_cast<int>(0.272 * r + 0.534 * g + 0.131 * b);
                
                output.setPixel(x, y, tr, tg, tb);
            }
        }
        
        return output;
    }
    
    std::string getName() const override {
        return "Sepia";
    }
};

// Filter pipeline
class FilterPipeline {
private:
    std::vector<Filter*> filters;
    
public:
    ~FilterPipeline() {
        for (auto filter : filters) {
            delete filter;
        }
    }
    
    void addFilter(Filter* filter) {
        filters.push_back(filter);
    }
    
    Image apply(const Image& input) const {
        Image result = input.clone();
        
        std::cout << "\nApplying filters:" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        for (size_t i = 0; i < filters.size(); i++) {
            std::cout << "Step " << (i + 1) << ": " 
                     << filters[i]->getName() << "..." << std::flush;
            
            auto start = std::chrono::high_resolution_clock::now();
            result = filters[i]->apply(result);
            auto end = std::chrono::high_resolution_clock::now();
            
            auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
                end - start).count();
            
            std::cout << " Done (" << duration << "ms)" << std::endl;
        }
        
        std::cout << std::string(60, '-') << std::endl;
        
        return result;
    }
    
    void clear() {
        for (auto filter : filters) {
            delete filter;
        }
        filters.clear();
    }
    
    size_t size() const {
        return filters.size();
    }
};

// Interactive menu
void showMenu() {
    std::cout << "\n=== Image Filter Menu ===" << std::endl;
    std::cout << "1.  Grayscale" << std::endl;
    std::cout << "2.  Blur" << std::endl;
    std::cout << "3.  Gaussian Blur" << std::endl;
    std::cout << "4.  Sharpen" << std::endl;
    std::cout << "5.  Edge Detection" << std::endl;
    std::cout << "6.  Emboss" << std::endl;
    std::cout << "7.  Invert" << std::endl;
    std::cout << "8.  Sepia" << std::endl;
    std::cout << "9.  Brightness (adjust)" << std::endl;
    std::cout << "10. Contrast (adjust)" << std::endl;
    std::cout << "11. Show current pipeline" << std::endl;
    std::cout << "12. Clear pipeline" << std::endl;
    std::cout << "13. Apply and save" << std::endl;
    std::cout << "0.  Exit" << std::endl;
    std::cout << "Choice: ";
}

void demonstrateFilters() {
    std::cout << "=== Filter Demonstration ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Create test images
    std::cout << "Creating test images..." << std::endl;
    Image testPattern = Image::createTestPattern(200, 200);
    testPattern.savePPM("test_pattern.ppm");
    
    Image gradient = Image::createGradient(200, 200);
    gradient.savePPM("gradient.ppm");
    
    Image checkerboard = Image::createCheckerboard(200, 200, 25);
    checkerboard.savePPM("checkerboard.ppm");
    
    // Apply various filters
    std::cout << "\nApplying filters to test pattern..." << std::endl;
    
    GrayscaleFilter grayscale;
    Image gray = grayscale.apply(testPattern);
    gray.savePPM("output_grayscale.ppm");
    
    BlurFilter blur;
    Image blurred = blur.apply(testPattern);
    blurred.savePPM("output_blur.ppm");
    
    SharpenFilter sharpen;
    Image sharpened = sharpen.apply(testPattern);
    sharpened.savePPM("output_sharpen.ppm");
    
    EdgeDetectionFilter edge;
    Image edges = edge.apply(testPattern);
    edges.savePPM("output_edges.ppm");
    
    SepiaFilter sepia;
    Image sepiaImg = sepia.apply(testPattern);
    sepiaImg.savePPM("output_sepia.ppm");
    
    InvertFilter invert;
    Image inverted = invert.apply(testPattern);
    inverted.savePPM("output_inverted.ppm");
    
    // Apply filter pipeline
    std::cout << "\nApplying filter pipeline..." << std::endl;
    FilterPipeline pipeline;
    pipeline.addFilter(new BlurFilter());
    pipeline.addFilter(new SharpenFilter());
    pipeline.addFilter(new SepiaFilter());
    
    Image result = pipeline.apply(testPattern);
    result.savePPM("output_pipeline.ppm");
    
    std::cout << "\nAll demonstration images saved!" << std::endl;
}

void interactiveMode() {
    std::cout << "\n=== Interactive Filter Mode ===" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    // Load or create image
    std::cout << "1. Load existing image (PPM)" << std::endl;
    std::cout << "2. Create test pattern" << std::endl;
    std::cout << "Choice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    Image image;
    
    if (choice == 1) {
        std::cout << "Enter filename: ";
        std::string filename;
        std::getline(std::cin, filename);
        
        if (!image.loadPPM(filename)) {
            std::cerr << "Failed to load image. Creating test pattern instead." << std::endl;
            image = Image::createTestPattern(200, 200);
        }
    } else {
        std::cout << "Enter width: ";
        int w;
        std::cin >> w;
        std::cout << "Enter height: ";
        int h;
        std::cin >> h;
        std::cin.ignore();
        
        image = Image::createTestPattern(w, h);
    }
    
    FilterPipeline pipeline;
    
    while (true) {
        showMenu();
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 0) {
            break;
        }
        
        switch (choice) {
            case 1:
                pipeline.addFilter(new GrayscaleFilter());
                std::cout << "Added Grayscale filter" << std::endl;
                break;
                
            case 2:
                pipeline.addFilter(new BlurFilter());
                std::cout << "Added Blur filter" << std::endl;
                break;
                
            case 3:
                pipeline.addFilter(new GaussianBlurFilter());
                std::cout << "Added Gaussian Blur filter" << std::endl;
                break;
                
            case 4:
                pipeline.addFilter(new SharpenFilter());
                std::cout << "Added Sharpen filter" << std::endl;
                break;
                
            case 5:
                pipeline.addFilter(new EdgeDetectionFilter());
                std::cout << "Added Edge Detection filter" << std::endl;
                break;
                
            case 6:
                pipeline.addFilter(new EmbossFilter());
                std::cout << "Added Emboss filter" << std::endl;
                break;
                
            case 7:
                pipeline.addFilter(new InvertFilter());
                std::cout << "Added Invert filter" << std::endl;
                break;
                
            case 8:
                pipeline.addFilter(new SepiaFilter());
                std::cout << "Added Sepia filter" << std::endl;
                break;
                
            case 9: {
                std::cout << "Enter brightness adjustment (-255 to 255): ";
                int adj;
                std::cin >> adj;
                std::cin.ignore();
                pipeline.addFilter(new BrightnessFilter(adj));
                std::cout << "Added Brightness filter" << std::endl;
                break;
            }
                
            case 10: {
                std::cout << "Enter contrast factor (-255 to 255): ";
                double factor;
                std::cin >> factor;
                std::cin.ignore();
                pipeline.addFilter(new ContrastFilter(factor));
                std::cout << "Added Contrast filter" << std::endl;
                break;
            }
                
            case 11:
                std::cout << "\nCurrent pipeline (" << pipeline.size() 
                         << " filters):" << std::endl;
                break;
                
            case 12:
                pipeline.clear();
                std::cout << "Pipeline cleared" << std::endl;
                break;
                
            case 13: {
                if (pipeline.size() == 0) {
                    std::cout << "No filters in pipeline!" << std::endl;
                    break;
                }
                
                Image result = pipeline.apply(image);
                
                std::cout << "\nEnter output filename: ";
                std::string filename;
                std::getline(std::cin, filename);
                
                result.savePPM(filename);
                std::cout << "Image saved successfully!" << std::endl;
                break;
            }
                
            default:
                std::cout << "Invalid choice!" << std::endl;
                break;
        }
    }
}

int main(int argc, char* argv[]) {
    std::cout << "=== Image Filter Program ===" << std::endl;
    std::cout << "Supports PPM (P3) image format" << std::endl;
    std::cout << std::string(60, '=') << std::endl << std::endl;
    
    if (argc > 1 && std::string(argv[1]) == "demo") {
        demonstrateFilters();
    } else {
        std::cout << "1. Interactive mode" << std::endl;
        std::cout << "2. Demonstration mode" << std::endl;
        std::cout << "Choice: ";
        
        int choice;
        std::cin >> choice;
        std::cin.ignore();
        
        if (choice == 1) {
            interactiveMode();
        } else {
            demonstrateFilters();
        }
    }
    
    std::cout << "\n=== Program completed! ===" << std::endl;
    
    return 0;
}