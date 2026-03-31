// ============================================
// LRU CACHE IMPLEMENTATION
// ============================================

#include <iostream>
#include <unordered_map>
#include <list>
#include <string>
#include <stdexcept>
#include <iomanip>
#include <chrono>

// ============================================
// LRU CACHE CLASS
// ============================================

template<typename Key, typename Value>
class LRUCache {
private:
    struct CacheEntry {
        Key key;
        Value value;
        std::chrono::steady_clock::time_point accessTime;
        int accessCount;
        
        CacheEntry(const Key& k, const Value& v) 
            : key(k), value(v), accessTime(std::chrono::steady_clock::now()), 
              accessCount(1) {}
    };
    
    size_t capacity;
    std::list<CacheEntry> cacheList;  // Most recently used at front
    std::unordered_map<Key, typename std::list<CacheEntry>::iterator> cacheMap;
    
    // Statistics
    size_t hits;
    size_t misses;
    size_t evictions;
    
    void moveToFront(typename std::list<CacheEntry>::iterator it) {
        cacheList.splice(cacheList.begin(), cacheList, it);
        it->accessTime = std::chrono::steady_clock::now();
        it->accessCount++;
    }
    
    void evictLRU() {
        if (cacheList.empty()) return;
        
        auto last = cacheList.back();
        cacheMap.erase(last.key);
        cacheList.pop_back();
        evictions++;
        
        std::cout << "  🗑️  Evicted: " << last.key << " (accessed " 
                  << last.accessCount << " times)" << std::endl;
    }
    
public:
    LRUCache(size_t cap) : capacity(cap), hits(0), misses(0), evictions(0) {
        if (capacity == 0) {
            throw std::invalid_argument("Cache capacity must be greater than 0");
        }
    }
    
    // Get value from cache
    Value get(const Key& key) {
        auto it = cacheMap.find(key);
        
        if (it == cacheMap.end()) {
            misses++;
            throw std::runtime_error("Key not found in cache");
        }
        
        hits++;
        moveToFront(it->second);
        return it->second->value;
    }
    
    // Put key-value pair into cache
    void put(const Key& key, const Value& value) {
        auto it = cacheMap.find(key);
        
        if (it != cacheMap.end()) {
            // Key exists, update value and move to front
            it->second->value = value;
            moveToFront(it->second);
            std::cout << "  ✏️  Updated: " << key << std::endl;
        } else {
            // Key doesn't exist
            if (cacheList.size() >= capacity) {
                evictLRU();
            }
            
            cacheList.emplace_front(key, value);
            cacheMap[key] = cacheList.begin();
            std::cout << "  ➕ Added: " << key << std::endl;
        }
    }
    
    // Check if key exists
    bool contains(const Key& key) const {
        return cacheMap.find(key) != cacheMap.end();
    }
    
    // Remove key from cache
    bool remove(const Key& key) {
        auto it = cacheMap.find(key);
        
        if (it == cacheMap.end()) {
            return false;
        }
        
        cacheList.erase(it->second);
        cacheMap.erase(it);
        std::cout << "  ❌ Removed: " << key << std::endl;
        return true;
    }
    
    // Clear cache
    void clear() {
        cacheList.clear();
        cacheMap.clear();
        std::cout << "  🧹 Cache cleared" << std::endl;
    }
    
    // Get current size
    size_t size() const {
        return cacheList.size();
    }
    
    // Get capacity
    size_t getCapacity() const {
        return capacity;
    }
    
    // Check if empty
    bool empty() const {
        return cacheList.empty();
    }
    
    // Get hit rate
    double getHitRate() const {
        size_t total = hits + misses;
        return total > 0 ? (double)hits / total * 100.0 : 0.0;
    }
    
    // Print cache contents (MRU to LRU)
    void print() const {
        std::cout << "\n📦 Cache Contents (MRU → LRU):" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        
        if (cacheList.empty()) {
            std::cout << "  (empty)" << std::endl;
        } else {
            int index = 0;
            for (const auto& entry : cacheList) {
                std::cout << "  [" << index++ << "] "
                          << entry.key << " → " << entry.value
                          << " (accessed: " << entry.accessCount << " times)"
                          << std::endl;
            }
        }
        
        std::cout << std::string(60, '-') << std::endl;
        std::cout << "Size: " << size() << " / " << capacity << std::endl;
    }
    
    // Print statistics
    void printStatistics() const {
        std::cout << "\n📊 Cache Statistics:" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
        std::cout << "  Capacity: " << capacity << std::endl;
        std::cout << "  Current Size: " << size() << std::endl;
        std::cout << "  Hits: " << hits << std::endl;
        std::cout << "  Misses: " << misses << std::endl;
        std::cout << "  Evictions: " << evictions << std::endl;
        std::cout << "  Hit Rate: " << std::fixed << std::setprecision(2) 
                  << getHitRate() << "%" << std::endl;
        std::cout << std::string(60, '-') << std::endl;
    }
    
    // Get all keys (MRU to LRU)
    std::vector<Key> getKeys() const {
        std::vector<Key> keys;
        for (const auto& entry : cacheList) {
            keys.push_back(entry.key);
        }
        return keys;
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicOperations() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic LRU Cache Operations           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    LRUCache<int, std::string> cache(3);
    
    std::cout << "Adding items to cache (capacity: 3):" << std::endl;
    cache.put(1, "One");
    cache.put(2, "Two");
    cache.put(3, "Three");
    
    cache.print();
    
    std::cout << "\nAccessing key 1:" << std::endl;
    std::cout << "  Value: " << cache.get(1) << std::endl;
    
    cache.print();
    
    std::cout << "\nAdding key 4 (will evict LRU):" << std::endl;
    cache.put(4, "Four");
    
    cache.print();
}

void demo2_evictionPolicy() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: LRU Eviction Policy                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    LRUCache<std::string, int> cache(4);
    
    std::cout << "Filling cache:" << std::endl;
    cache.put("A", 1);
    cache.put("B", 2);
    cache.put("C", 3);
    cache.put("D", 4);
    
    cache.print();
    
    std::cout << "\nAccessing B and D:" << std::endl;
    cache.get("B");
    cache.get("D");
    
    cache.print();
    
    std::cout << "\nAdding E and F (will evict A and C):" << std::endl;
    cache.put("E", 5);
    cache.put("F", 6);
    
    cache.print();
    cache.printStatistics();
}

void demo3_updateExisting() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Updating Existing Keys               ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    LRUCache<std::string, std::string> cache(3);
    
    cache.put("user1", "Alice");
    cache.put("user2", "Bob");
    cache.put("user3", "Charlie");
    
    cache.print();
    
    std::cout << "\nUpdating user2:" << std::endl;
    cache.put("user2", "Robert");
    
    cache.print();
}

void demo4_hitMissRatio() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Hit/Miss Ratio Analysis              ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    LRUCache<int, std::string> cache(5);
    
    // Populate cache
    for (int i = 1; i <= 5; i++) {
        cache.put(i, "Value" + std::to_string(i));
    }
    
    std::cout << "\nSimulating access pattern:" << std::endl;
    
    // Access pattern: some hits, some misses
    std::vector<int> accessPattern = {1, 2, 6, 3, 7, 1, 4, 8, 2, 5};
    
    for (int key : accessPattern) {
        try {
            std::string value = cache.get(key);
            std::cout << "  ✅ Hit: " << key << " → " << value << std::endl;
        } catch (const std::runtime_error&) {
            std::cout << "  ❌ Miss: " << key << std::endl;
            cache.put(key, "Value" + std::to_string(key));
        }
    }
    
    cache.print();
    cache.printStatistics();
}

void demo5_realWorldScenario() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: Real-World Scenario (Page Cache)     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    struct PageData {
        std::string url;
        std::string content;
        size_t size;
        
        friend std::ostream& operator<<(std::ostream& os, const PageData& page) {
            os << page.url << " (" << page.size << " bytes)";
            return os;
        }
    };
    
    LRUCache<std::string, PageData> pageCache(3);
    
    std::cout << "Simulating web page cache:" << std::endl;
    
    pageCache.put("home", {"https://example.com/", "Home page content", 1024});
    pageCache.put("about", {"https://example.com/about", "About page content", 2048});
    pageCache.put("contact", {"https://example.com/contact", "Contact page content", 1536});
    
    pageCache.print();
    
    std::cout << "\nAccessing home page:" << std::endl;
    auto homePage = pageCache.get("home");
    std::cout << "  Loaded: " << homePage << std::endl;
    
    std::cout << "\nAdding products page (will evict about):" << std::endl;
    pageCache.put("products", {"https://example.com/products", "Products page content", 3072});
    
    pageCache.print();
    pageCache.printStatistics();
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║        LRU CACHE IMPLEMENTATION                ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicOperations();
    demo2_evictionPolicy();
    demo3_updateExisting();
    demo4_hitMissRatio();
    demo5_realWorldScenario();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}