#include <iostream>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <stdexcept>

class MemoryPool {
private:
    struct Block {
        Block* next;
    };
    
    size_t blockSize;        // Size of each block
    size_t poolSize;         // Total number of blocks
    char* memoryPool;        // Pointer to the memory pool
    Block* freeList;         // Pointer to the first free block
    size_t allocatedBlocks;  // Number of currently allocated blocks
    
public:
    MemoryPool(size_t blockSize, size_t poolSize) 
        : blockSize(blockSize < sizeof(Block*) ? sizeof(Block*) : blockSize),
          poolSize(poolSize),
          allocatedBlocks(0) {
        
        // Allocate the entire memory pool
        memoryPool = new char[this->blockSize * poolSize];
        
        // Initialize the free list
        freeList = reinterpret_cast<Block*>(memoryPool);
        
        // Link all blocks together
        Block* current = freeList;
        for (size_t i = 0; i < poolSize - 1; i++) {
            Block* next = reinterpret_cast<Block*>(
                memoryPool + (i + 1) * this->blockSize
            );
            current->next = next;
            current = next;
        }
        current->next = nullptr;
        
        std::cout << "Memory Pool created: " 
                  << poolSize << " blocks of " 
                  << this->blockSize << " bytes each" << std::endl;
    }
    
    ~MemoryPool() {
        delete[] memoryPool;
        std::cout << "Memory Pool destroyed" << std::endl;
    }
    
    // Allocate a block from the pool
    void* allocate() {
        if (freeList == nullptr) {
            throw std::bad_alloc();
        }
        
        // Get the first free block
        Block* block = freeList;
        
        // Update the free list to point to the next free block
        freeList = freeList->next;
        
        allocatedBlocks++;
        
        return reinterpret_cast<void*>(block);
    }
    
    // Deallocate a block and return it to the pool
    void deallocate(void* ptr) {
        if (ptr == nullptr) {
            return;
        }
        
        // Check if the pointer is within the pool bounds
        char* charPtr = reinterpret_cast<char*>(ptr);
        if (charPtr < memoryPool || 
            charPtr >= memoryPool + (blockSize * poolSize)) {
            throw std::invalid_argument("Pointer not from this pool");
        }
        
        // Add the block back to the free list
        Block* block = reinterpret_cast<Block*>(ptr);
        block->next = freeList;
        freeList = block;
        
        allocatedBlocks--;
    }
    
    // Get statistics
    size_t getBlockSize() const {
        return blockSize;
    }
    
    size_t getTotalBlocks() const {
        return poolSize;
    }
    
    size_t getAllocatedBlocks() const {
        return allocatedBlocks;
    }
    
    size_t getFreeBlocks() const {
        return poolSize - allocatedBlocks;
    }
    
    void printStats() const {
        std::cout << "\n--- Memory Pool Statistics ---" << std::endl;
        std::cout << "Block Size: " << blockSize << " bytes" << std::endl;
        std::cout << "Total Blocks: " << poolSize << std::endl;
        std::cout << "Allocated Blocks: " << allocatedBlocks << std::endl;
        std::cout << "Free Blocks: " << getFreeBlocks() << std::endl;
        std::cout << "Memory Usage: " 
                  << (allocatedBlocks * 100.0 / poolSize) << "%" << std::endl;
        std::cout << "------------------------------\n" << std::endl;
    }
};

// Template wrapper for type-safe allocation
template<typename T>
class TypedMemoryPool {
private:
    MemoryPool pool;
    
public:
    TypedMemoryPool(size_t poolSize) 
        : pool(sizeof(T), poolSize) {}
    
    T* allocate() {
        void* ptr = pool.allocate();
        return reinterpret_cast<T*>(ptr);
    }
    
    void deallocate(T* ptr) {
        pool.deallocate(reinterpret_cast<void*>(ptr));
    }
    
    template<typename... Args>
    T* construct(Args&&... args) {
        T* ptr = allocate();
        new (ptr) T(std::forward<Args>(args)...);  // Placement new
        return ptr;
    }
    
    void destroy(T* ptr) {
        if (ptr != nullptr) {
            ptr->~T();  // Call destructor
            deallocate(ptr);
        }
    }
    
    void printStats() const {
        pool.printStats();
    }
};

// Example class to demonstrate the memory pool
class TestObject {
private:
    int id;
    double value;
    
public:
    TestObject(int id = 0, double value = 0.0) 
        : id(id), value(value) {
        std::cout << "TestObject " << id << " constructed" << std::endl;
    }
    
    ~TestObject() {
        std::cout << "TestObject " << id << " destroyed" << std::endl;
    }
    
    void display() const {
        std::cout << "TestObject[id=" << id << ", value=" << value << "]" << std::endl;
    }
};

int main() {
    std::cout << "=== Basic Memory Pool Demo ===" << std::endl;
    
    // Create a memory pool with 10 blocks of 64 bytes each
    MemoryPool pool(64, 10);
    pool.printStats();
    
    // Allocate some blocks
    std::vector<void*> allocations;
    
    std::cout << "Allocating 5 blocks..." << std::endl;
    for (int i = 0; i < 5; i++) {
        void* ptr = pool.allocate();
        allocations.push_back(ptr);
        std::cout << "Allocated block at: " << ptr << std::endl;
    }
    
    pool.printStats();
    
    // Deallocate some blocks
    std::cout << "Deallocating 2 blocks..." << std::endl;
    pool.deallocate(allocations[1]);
    pool.deallocate(allocations[3]);
    
    pool.printStats();
    
    // Allocate again (should reuse deallocated blocks)
    std::cout << "Allocating 2 more blocks (reusing freed blocks)..." << std::endl;
    void* ptr1 = pool.allocate();
    void* ptr2 = pool.allocate();
    std::cout << "Allocated block at: " << ptr1 << std::endl;
    std::cout << "Allocated block at: " << ptr2 << std::endl;
    
    pool.printStats();
    
    std::cout << "\n=== Typed Memory Pool Demo ===" << std::endl;
    
    // Create a typed memory pool for TestObject
    TypedMemoryPool<TestObject> objPool(5);
    
    std::cout << "\nConstructing objects..." << std::endl;
    TestObject* obj1 = objPool.construct(1, 3.14);
    TestObject* obj2 = objPool.construct(2, 2.71);
    TestObject* obj3 = objPool.construct(3, 1.41);
    
    objPool.printStats();
    
    std::cout << "\nDisplaying objects..." << std::endl;
    obj1->display();
    obj2->display();
    obj3->display();
    
    std::cout << "\nDestroying objects..." << std::endl;
    objPool.destroy(obj1);
    objPool.destroy(obj2);
    objPool.destroy(obj3);
    
    objPool.printStats();
    
    // Test exception handling
    std::cout << "\n=== Testing Pool Exhaustion ===" << std::endl;
    TypedMemoryPool<int> smallPool(3);
    
    try {
        int* p1 = smallPool.allocate();
        int* p2 = smallPool.allocate();
        int* p3 = smallPool.allocate();
        smallPool.printStats();
        
        std::cout << "Trying to allocate from exhausted pool..." << std::endl;
        int* p4 = smallPool.allocate();  // This should throw
    } catch (const std::bad_alloc& e) {
        std::cout << "Caught exception: Pool exhausted!" << std::endl;
    }
    
    return 0;
}