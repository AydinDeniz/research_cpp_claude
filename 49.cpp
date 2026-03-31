// ============================================
// MULTI-THREADED FILE DOWNLOADER
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <chrono>
#include <iomanip>

#ifdef _WIN32
    #include <windows.h>
    #include <wininet.h>
    #pragma comment(lib, "wininet.lib")
#else
    #include <curl/curl.h>
#endif

// ============================================
// DOWNLOAD CHUNK
// ============================================

struct DownloadChunk {
    int id;
    size_t startByte;
    size_t endByte;
    std::vector<char> data;
    bool completed;
    double downloadTime;
    
    DownloadChunk(int chunkId, size_t start, size_t end)
        : id(chunkId), startByte(start), endByte(end), 
          completed(false), downloadTime(0.0) {}
    
    size_t getSize() const {
        return endByte - startByte + 1;
    }
};

// ============================================
// DOWNLOAD STATISTICS
// ============================================

class DownloadStats {
private:
    std::mutex mutex;
    std::atomic<size_t> totalBytesDownloaded{0};
    std::atomic<int> chunksCompleted{0};
    std::chrono::system_clock::time_point startTime;
    size_t totalFileSize;
    int totalChunks;
    
public:
    DownloadStats(size_t fileSize, int chunks) 
        : totalFileSize(fileSize), totalChunks(chunks) {
        startTime = std::chrono::system_clock::now();
    }
    
    void updateProgress(size_t bytes) {
        totalBytesDownloaded += bytes;
    }
    
    void chunkCompleted() {
        chunksCompleted++;
    }
    
    void displayProgress() {
        size_t downloaded = totalBytesDownloaded.load();
        int completed = chunksCompleted.load();
        
        double percentage = (downloaded * 100.0) / totalFileSize;
        
        auto now = std::chrono::system_clock::now();
        auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);
        
        double speed = 0.0;
        if (elapsed.count() > 0) {
            speed = downloaded / (1024.0 * 1024.0 * elapsed.count()); // MB/s
        }
        
        std::cout << "\r📥 Progress: " << std::fixed << std::setprecision(1) 
                  << percentage << "% "
                  << "(" << completed << "/" << totalChunks << " chunks) "
                  << "Speed: " << std::setprecision(2) << speed << " MB/s "
                  << std::flush;
    }
    
    void printFinalStats(double totalTime) {
        std::cout << "\n\n╔════════════════════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║                  DOWNLOAD STATISTICS                           ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📊 Summary:" << std::endl;
        std::cout << "  Total size: " << (totalFileSize / (1024.0 * 1024.0)) << " MB" << std::endl;
        std::cout << "  Total chunks: " << totalChunks << std::endl;
        std::cout << "  Download time: " << std::fixed << std::setprecision(2) 
                  << totalTime << " seconds" << std::endl;
        std::cout << "  Average speed: " << (totalFileSize / (1024.0 * 1024.0 * totalTime)) 
                  << " MB/s" << std::endl;
        std::cout << std::endl;
    }
};

// ============================================
// MULTI-THREADED DOWNLOADER
// ============================================

class MultiThreadedDownloader {
private:
    std::string url;
    std::string outputFile;
    int numThreads;
    size_t fileSize;
    
    std::vector<DownloadChunk> chunks;
    DownloadStats* stats;
    
#ifdef _WIN32
    bool downloadChunkWindows(DownloadChunk& chunk) {
        HINTERNET hInternet = InternetOpenA("Downloader", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (!hInternet) return false;
        
        HINTERNET hUrl = InternetOpenUrlA(hInternet, url.c_str(), NULL, 0, 
                                          INTERNET_FLAG_RELOAD, 0);
        if (!hUrl) {
            InternetCloseHandle(hInternet);
            return false;
        }
        
        // Set range header
        std::string range = "Range: bytes=" + std::to_string(chunk.startByte) + 
                           "-" + std::to_string(chunk.endByte);
        HttpAddRequestHeadersA(hUrl, range.c_str(), range.length(), 
                              HTTP_ADDREQ_FLAG_ADD | HTTP_ADDREQ_FLAG_REPLACE);
        
        chunk.data.resize(chunk.getSize());
        DWORD bytesRead = 0;
        size_t totalRead = 0;
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        while (totalRead < chunk.getSize()) {
            if (!InternetReadFile(hUrl, &chunk.data[totalRead], 
                                 chunk.getSize() - totalRead, &bytesRead)) {
                break;
            }
            
            if (bytesRead == 0) break;
            
            totalRead += bytesRead;
            stats->updateProgress(bytesRead);
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        chunk.downloadTime = std::chrono::duration<double>(endTime - startTime).count();
        
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hInternet);
        
        chunk.completed = (totalRead == chunk.getSize());
        return chunk.completed;
    }
#else
    static size_t writeCallback(void* contents, size_t size, size_t nmemb, void* userp) {
        size_t totalSize = size * nmemb;
        DownloadChunk* chunk = static_cast<DownloadChunk*>(userp);
        
        size_t currentSize = chunk->data.size();
        chunk->data.insert(chunk->data.end(), 
                          (char*)contents, 
                          (char*)contents + totalSize);
        
        return totalSize;
    }
    
    bool downloadChunkCurl(DownloadChunk& chunk) {
        CURL* curl = curl_easy_init();
        if (!curl) return false;
        
        std::string range = std::to_string(chunk.startByte) + "-" + 
                           std::to_string(chunk.endByte);
        
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_RANGE, range.c_str());
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &chunk);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        CURLcode res = curl_easy_perform(curl);
        
        auto endTime = std::chrono::high_resolution_clock::now();
        chunk.downloadTime = std::chrono::duration<double>(endTime - startTime).count();
        
        curl_easy_cleanup(curl);
        
        chunk.completed = (res == CURLE_OK);
        return chunk.completed;
    }
#endif
    
    void downloadWorker(int threadId, std::vector<int> chunkIds) {
        std::cout << "🔧 Thread " << threadId << " started (handling " 
                  << chunkIds.size() << " chunks)" << std::endl;
        
        for (int chunkId : chunkIds) {
            DownloadChunk& chunk = chunks[chunkId];
            
            std::cout << "📥 Thread " << threadId << " downloading chunk " 
                      << chunk.id << " (" << (chunk.getSize() / 1024) << " KB)" << std::endl;
            
#ifdef _WIN32
            bool success = downloadChunkWindows(chunk);
#else
            bool success = downloadChunkCurl(chunk);
#endif
            
            if (success) {
                stats->chunkCompleted();
                std::cout << "✅ Thread " << threadId << " completed chunk " 
                          << chunk.id << std::endl;
            } else {
                std::cerr << "❌ Thread " << threadId << " failed chunk " 
                          << chunk.id << std::endl;
            }
        }
        
        std::cout << "✅ Thread " << threadId << " finished" << std::endl;
    }
    
    bool mergeChunks() {
        std::cout << "\n🔄 Merging chunks..." << std::endl;
        
        std::ofstream output(outputFile, std::ios::binary);
        if (!output.is_open()) {
            std::cerr << "❌ Failed to create output file" << std::endl;
            return false;
        }
        
        for (const auto& chunk : chunks) {
            if (!chunk.completed) {
                std::cerr << "❌ Chunk " << chunk.id << " not completed" << std::endl;
                output.close();
                return false;
            }
            
            output.write(chunk.data.data(), chunk.data.size());
        }
        
        output.close();
        
        std::cout << "✅ Chunks merged successfully" << std::endl;
        return true;
    }
    
public:
    MultiThreadedDownloader(const std::string& downloadUrl, 
                           const std::string& output, 
                           int threads = 4)
        : url(downloadUrl), outputFile(output), numThreads(threads), 
          fileSize(0), stats(nullptr) {}
    
    ~MultiThreadedDownloader() {
        delete stats;
    }
    
    bool getFileSize() {
        std::cout << "🔍 Getting file size..." << std::endl;
        
#ifdef _WIN32
        HINTERNET hInternet = InternetOpenA("Downloader", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (!hInternet) return false;
        
        HINTERNET hUrl = InternetOpenUrlA(hInternet, url.c_str(), NULL, 0, 
                                          INTERNET_FLAG_RELOAD, 0);
        if (!hUrl) {
            InternetCloseHandle(hInternet);
            return false;
        }
        
        char buffer[32];
        DWORD bufferSize = sizeof(buffer);
        DWORD index = 0;
        
        if (HttpQueryInfoA(hUrl, HTTP_QUERY_CONTENT_LENGTH, buffer, &bufferSize, &index)) {
            fileSize = std::stoull(buffer);
        }
        
        InternetCloseHandle(hUrl);
        InternetCloseHandle(hInternet);
#else
        CURL* curl = curl_easy_init();
        if (!curl) return false;
        
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        
        CURLcode res = curl_easy_perform(curl);
        
        if (res == CURLE_OK) {
            double contentLength;
            curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD, &contentLength);
            fileSize = static_cast<size_t>(contentLength);
        }
        
        curl_easy_cleanup(curl);
#endif
        
        if (fileSize > 0) {
            std::cout << "✅ File size: " << (fileSize / (1024.0 * 1024.0)) 
                      << " MB" << std::endl;
            return true;
        }
        
        std::cerr << "❌ Failed to get file size" << std::endl;
        return false;
    }
    
    bool download() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      MULTI-THREADED DOWNLOADER                 ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        
        if (!getFileSize()) {
            return false;
        }
        
        // Create chunks
        size_t chunkSize = fileSize / numThreads;
        
        std::cout << "📦 Creating " << numThreads << " chunks..." << std::endl;
        
        for (int i = 0; i < numThreads; i++) {
            size_t start = i * chunkSize;
            size_t end = (i == numThreads - 1) ? fileSize - 1 : (start + chunkSize - 1);
            
            chunks.emplace_back(i, start, end);
            
            std::cout << "  Chunk " << i << ": " << start << " - " << end 
                      << " (" << ((end - start + 1) / 1024) << " KB)" << std::endl;
        }
        
        stats = new DownloadStats(fileSize, numThreads);
        
        // Start download
        auto startTime = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        
        // Distribute chunks among threads
        for (int i = 0; i < numThreads; i++) {
            std::vector<int> chunkIds = {i};
            threads.emplace_back(&MultiThreadedDownloader::downloadWorker, 
                               this, i, chunkIds);
        }
        
        // Monitor progress
        std::thread monitor([this]() {
            while (stats->chunksCompleted < numThreads) {
                stats->displayProgress();
                std::this_thread::sleep_for(std::chrono::milliseconds(500));
            }
            stats->displayProgress();
        });
        
        // Wait for all threads
        for (auto& thread : threads) {
            thread.join();
        }
        
        monitor.join();
        
        auto endTime = std::chrono::high_resolution_clock::now();
        double totalTime = std::chrono::duration<double>(endTime - startTime).count();
        
        std::cout << "\n\n✅ All chunks downloaded" << std::endl;
        
        // Merge chunks
        bool success = mergeChunks();
        
        if (success) {
            stats->printFinalStats(totalTime);
            std::cout << "✅ Download completed: " << outputFile << std::endl;
        }
        
        return success;
    }
};

// ============================================
// DEMO WITH SIMULATED DOWNLOAD
// ============================================

class SimulatedDownloader {
private:
    size_t fileSize;
    int numThreads;
    std::string outputFile;
    
    void simulateChunkDownload(DownloadChunk& chunk, DownloadStats& stats) {
        chunk.data.resize(chunk.getSize());
        
        // Simulate download with random data
        for (size_t i = 0; i < chunk.data.size(); i++) {
            chunk.data[i] = 'A' + (rand() % 26);
            
            if (i % 1024 == 0) {
                stats.updateProgress(1024);
                std::this_thread::sleep_for(std::chrono::microseconds(100));
            }
        }
        
        chunk.completed = true;
        stats.chunkCompleted();
    }
    
public:
    SimulatedDownloader(size_t size, int threads, const std::string& output)
        : fileSize(size), numThreads(threads), outputFile(output) {}
    
    void download() {
        std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
        std::cout << "║      SIMULATED MULTI-THREADED DOWNLOAD         ║" << std::endl;
        std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
        std::cout << "\n";
        std::cout << "📊 Simulating download of " << (fileSize / (1024.0 * 1024.0)) 
                  << " MB file" << std::endl;
        
        std::vector<DownloadChunk> chunks;
        size_t chunkSize = fileSize / numThreads;
        
        for (int i = 0; i < numThreads; i++) {
            size_t start = i * chunkSize;
            size_t end = (i == numThreads - 1) ? fileSize - 1 : (start + chunkSize - 1);
            chunks.emplace_back(i, start, end);
        }
        
        DownloadStats stats(fileSize, numThreads);
        
        auto startTime = std::chrono::high_resolution_clock::now();
        
        std::vector<std::thread> threads;
        
        for (int i = 0; i < numThreads; i++) {
            threads.emplace_back([this, &chunks, &stats, i]() {
                simulateChunkDownload(chunks[i], stats);
            });
        }
        
        // Monitor
        std::thread monitor([&stats, this]() {
            while (stats.chunksCompleted < numThreads) {
                stats.displayProgress();
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
            stats.displayProgress();
        });
        
        for (auto& thread : threads) {
            thread.join();
        }
        
        monitor.join();
        
        auto endTime = std::chrono::high_resolution_clock::now();
        double totalTime = std::chrono::duration<double>(endTime - startTime).count();
        
        // Merge
        std::ofstream output(outputFile, std::ios::binary);
        for (const auto& chunk : chunks) {
            output.write(chunk.data.data(), chunk.data.size());
        }
        output.close();
        
        std::cout << "\n\n";
        stats.printFinalStats(totalTime);
        std::cout << "✅ Simulated download completed: " << outputFile << std::endl;
    }
};

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║      MULTI-THREADED DOWNLOADER                 ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    std::cout << "\nSelect mode:" << std::endl;
    std::cout << "  1. Real download (requires URL)" << std::endl;
    std::cout << "  2. Simulated download (demo)" << std::endl;
    std::cout << "\nChoice: ";
    
    int choice;
    std::cin >> choice;
    std::cin.ignore();
    
    if (choice == 1) {
        std::cout << "\n🌐 Enter URL: ";
        std::string url;
        std::getline(std::cin, url);
        
        std::cout << "📁 Enter output filename: ";
        std::string output;
        std::getline(std::cin, output);
        
        std::cout << "🔧 Number of threads (default 4): ";
        std::string threadsStr;
        std::getline(std::cin, threadsStr);
        int threads = threadsStr.empty() ? 4 : std::stoi(threadsStr);
        
        MultiThreadedDownloader downloader(url, output, threads);
        downloader.download();
        
    } else {
        std::cout << "\n📊 File size in MB (default 10): ";
        std::string sizeStr;
        std::getline(std::cin, sizeStr);
        size_t sizeMB = sizeStr.empty() ? 10 : std::stoull(sizeStr);
        
        std::cout << "🔧 Number of threads (default 4): ";
        std::string threadsStr;
        std::getline(std::cin, threadsStr);
        int threads = threadsStr.empty() ? 4 : std::stoi(threadsStr);
        
        SimulatedDownloader downloader(sizeMB * 1024 * 1024, threads, "simulated_download.dat");
        downloader.download();
    }
    
    return 0;
}