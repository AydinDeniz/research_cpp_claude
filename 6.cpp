#include <iostream>
#include <stdexcept>
#include <algorithm>
#include <initializer_list>

template<typename T>
class DynamicArray {
private:
    T* data;
    size_t capacity;
    size_t size;
    
    void resize(size_t newCapacity) {
        T* newData = new T[newCapacity];
        
        for (size_t i = 0; i < size; i++) {
            newData[i] = data[i];
        }
        
        delete[] data;
        data = newData;
        capacity = newCapacity;
    }
    
public:
    DynamicArray() : data(nullptr), capacity(0), size(0) {}
    
    DynamicArray(size_t initialCapacity) 
        : data(new T[initialCapacity]), capacity(initialCapacity), size(0) {}
    
    DynamicArray(std::initializer_list<T> init) 
        : data(new T[init.size()]), capacity(init.size()), size(init.size()) {
        size_t i = 0;
        for (const auto& item : init) {
            data[i++] = item;
        }
    }
    
    DynamicArray(const DynamicArray& other) 
        : data(new T[other.capacity]), capacity(other.capacity), size(other.size) {
        for (size_t i = 0; i < size; i++) {
            data[i] = other.data[i];
        }
    }
    
    DynamicArray& operator=(const DynamicArray& other) {
        if (this != &other) {
            delete[] data;
            capacity = other.capacity;
            size = other.size;
            data = new T[capacity];
            for (size_t i = 0; i < size; i++) {
                data[i] = other.data[i];
            }
        }
        return *this;
    }
    
    ~DynamicArray() {
        delete[] data;
    }
    
    void push_back(const T& value) {
        if (size >= capacity) {
            size_t newCapacity = (capacity == 0) ? 1 : capacity * 2;
            resize(newCapacity);
        }
        data[size++] = value;
    }
    
    void pop_back() {
        if (size > 0) {
            size--;
        } else {
            throw std::out_of_range("Cannot pop from empty array");
        }
    }
    
    T& operator[](size_t index) {
        return data[index];
    }
    
    const T& operator[](size_t index) const {
        return data[index];
    }
    
    T& at(size_t index) {
        if (index >= size) {
            throw std::out_of_range("Index out of range");
        }
        return data[index];
    }
    
    const T& at(size_t index) const {
        if (index >= size) {
            throw std::out_of_range("Index out of range");
        }
        return data[index];
    }
    
    size_t getSize() const {
        return size;
    }
    
    size_t getCapacity() const {
        return capacity;
    }
    
    bool empty() const {
        return size == 0;
    }
    
    void clear() {
        size = 0;
    }
    
    void reserve(size_t newCapacity) {
        if (newCapacity > capacity) {
            resize(newCapacity);
        }
    }
    
    void shrink_to_fit() {
        if (size < capacity) {
            resize(size);
        }
    }
    
    T* begin() {
        return data;
    }
    
    T* end() {
        return data + size;
    }
    
    const T* begin() const {
        return data;
    }
    
    const T* end() const {
        return data + size;
    }
    
    T& front() {
        if (size == 0) {
            throw std::out_of_range("Array is empty");
        }
        return data[0];
    }
    
    T& back() {
        if (size == 0) {
            throw std::out_of_range("Array is empty");
        }
        return data[size - 1];
    }
    
    void insert(size_t index, const T& value) {
        if (index > size) {
            throw std::out_of_range("Index out of range");
        }
        
        if (size >= capacity) {
            size_t newCapacity = (capacity == 0) ? 1 : capacity * 2;
            resize(newCapacity);
        }
        
        for (size_t i = size; i > index; i--) {
            data[i] = data[i - 1];
        }
        
        data[index] = value;
        size++;
    }
    
    void erase(size_t index) {
        if (index >= size) {
            throw std::out_of_range("Index out of range");
        }
        
        for (size_t i = index; i < size - 1; i++) {
            data[i] = data[i + 1];
        }
        
        size--;
    }
    
    void print() const {
        std::cout << "[";
        for (size_t i = 0; i < size; i++) {
            std::cout << data[i];
            if (i < size - 1) std::cout << ", ";
        }
        std::cout << "]" << std::endl;
    }
};

int main() {
    DynamicArray<int> arr;
    
    std::cout << "Pushing elements..." << std::endl;
    for (int i = 1; i <= 10; i++) {
        arr.push_back(i * 10);
    }
    
    std::cout << "Array: ";
    arr.print();
    std::cout << "Size: " << arr.getSize() << ", Capacity: " << arr.getCapacity() << std::endl;
    
    std::cout << "\nAccessing elements:" << std::endl;
    std::cout << "arr[0] = " << arr[0] << std::endl;
    std::cout << "arr.at(5) = " << arr.at(5) << std::endl;
    std::cout << "Front: " << arr.front() << ", Back: " << arr.back() << std::endl;
    
    std::cout << "\nInserting 99 at index 3..." << std::endl;
    arr.insert(3, 99);
    arr.print();
    
    std::cout << "\nErasing element at index 3..." << std::endl;
    arr.erase(3);
    arr.print();
    
    std::cout << "\nPopping back..." << std::endl;
    arr.pop_back();
    arr.print();
    
    std::cout << "\nUsing initializer list:" << std::endl;
    DynamicArray<std::string> strArr = {"Hello", "World", "C++", "Dynamic", "Array"};
    strArr.print();
    
    std::cout << "\nIterating with range-based for loop:" << std::endl;
    for (const auto& str : strArr) {
        std::cout << str << " ";
    }
    std::cout << std::endl;
    
    return 0;
}