#include <iostream>

template<typename T>
struct Node {
    T data;
    Node* next;
    
    Node(const T& value) : data(value), next(nullptr) {}
};

template<typename T>
class LinkedList {
private:
    Node<T>* head;
    
public:
    LinkedList() : head(nullptr) {}
    
    ~LinkedList() {
        while (head != nullptr) {
            Node<T>* temp = head;
            head = head->next;
            delete temp;
        }
    }
    
    void push_back(const T& value) {
        Node<T>* newNode = new Node<T>(value);
        
        if (head == nullptr) {
            head = newNode;
            return;
        }
        
        Node<T>* current = head;
        while (current->next != nullptr) {
            current = current->next;
        }
        current->next = newNode;
    }
    
    void push_front(const T& value) {
        Node<T>* newNode = new Node<T>(value);
        newNode->next = head;
        head = newNode;
    }
    
    // Iterative approach to reverse the linked list
    void reverse() {
        Node<T>* prev = nullptr;
        Node<T>* current = head;
        Node<T>* next = nullptr;
        
        while (current != nullptr) {
            next = current->next;    // Store next node
            current->next = prev;    // Reverse the link
            prev = current;          // Move prev forward
            current = next;          // Move current forward
        }
        
        head = prev;  // Update head to the new first node
    }
    
    // Recursive approach to reverse the linked list
    void reverseRecursive() {
        head = reverseRecursiveHelper(head);
    }
    
    void print() const {
        Node<T>* current = head;
        while (current != nullptr) {
            std::cout << current->data;
            if (current->next != nullptr) {
                std::cout << " -> ";
            }
            current = current->next;
        }
        std::cout << std::endl;
    }
    
    bool empty() const {
        return head == nullptr;
    }
    
private:
    Node<T>* reverseRecursiveHelper(Node<T>* node) {
        // Base case: empty list or last node
        if (node == nullptr || node->next == nullptr) {
            return node;
        }
        
        // Recursively reverse the rest of the list
        Node<T>* newHead = reverseRecursiveHelper(node->next);
        
        // Reverse the link
        node->next->next = node;
        node->next = nullptr;
        
        return newHead;
    }
};

// Standalone function to reverse a linked list (given head pointer)
template<typename T>
Node<T>* reverseLinkedList(Node<T>* head) {
    Node<T>* prev = nullptr;
    Node<T>* current = head;
    Node<T>* next = nullptr;
    
    while (current != nullptr) {
        next = current->next;
        current->next = prev;
        prev = current;
        current = next;
    }
    
    return prev;
}

// Recursive standalone function
template<typename T>
Node<T>* reverseLinkedListRecursive(Node<T>* head) {
    if (head == nullptr || head->next == nullptr) {
        return head;
    }
    
    Node<T>* newHead = reverseLinkedListRecursive(head->next);
    head->next->next = head;
    head->next = nullptr;
    
    return newHead;
}

int main() {
    LinkedList<int> list;
    
    std::cout << "Building linked list: 1 -> 2 -> 3 -> 4 -> 5" << std::endl;
    for (int i = 1; i <= 5; i++) {
        list.push_back(i);
    }
    
    std::cout << "Original list: ";
    list.print();
    
    std::cout << "\nReversing list (iterative)..." << std::endl;
    list.reverse();
    std::cout << "Reversed list: ";
    list.print();
    
    std::cout << "\nReversing list again (recursive)..." << std::endl;
    list.reverseRecursive();
    std::cout << "Reversed list: ";
    list.print();
    
    // Demonstrate standalone function
    std::cout << "\n--- Using standalone function ---" << std::endl;
    Node<int>* head = new Node<int>(10);
    head->next = new Node<int>(20);
    head->next->next = new Node<int>(30);
    head->next->next->next = new Node<int>(40);
    
    std::cout << "Original: ";
    Node<int>* temp = head;
    while (temp != nullptr) {
        std::cout << temp->data;
        if (temp->next != nullptr) std::cout << " -> ";
        temp = temp->next;
    }
    std::cout << std::endl;
    
    head = reverseLinkedList(head);
    
    std::cout << "Reversed: ";
    temp = head;
    while (temp != nullptr) {
        std::cout << temp->data;
        if (temp->next != nullptr) std::cout << " -> ";
        temp = temp->next;
    }
    std::cout << std::endl;
    
    // Clean up standalone list
    while (head != nullptr) {
        Node<int>* toDelete = head;
        head = head->next;
        delete toDelete;
    }
    
    return 0;
}