#include <iostream>
#include <initializer_list>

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
    
    LinkedList(std::initializer_list<T> init) : head(nullptr) {
        for (const auto& value : init) {
            push_back(value);
        }
    }
    
    ~LinkedList() {
        clear();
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
    
    void clear() {
        while (head != nullptr) {
            Node<T>* temp = head;
            head = head->next;
            delete temp;
        }
    }
    
    void print() const {
        if (head == nullptr) {
            std::cout << "Empty list" << std::endl;
            return;
        }
        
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
    
    Node<T>* getHead() const {
        return head;
    }
    
    void setHead(Node<T>* newHead) {
        head = newHead;
    }
    
    // Release ownership of the list (for merging)
    Node<T>* release() {
        Node<T>* temp = head;
        head = nullptr;
        return temp;
    }
};

// Iterative approach to merge two sorted linked lists
template<typename T>
Node<T>* mergeSortedLists(Node<T>* list1, Node<T>* list2) {
    // Handle empty lists
    if (list1 == nullptr) return list2;
    if (list2 == nullptr) return list1;
    
    // Create a dummy node to simplify the logic
    Node<T> dummy(T());
    Node<T>* tail = &dummy;
    
    // Merge the lists
    while (list1 != nullptr && list2 != nullptr) {
        if (list1->data <= list2->data) {
            tail->next = list1;
            list1 = list1->next;
        } else {
            tail->next = list2;
            list2 = list2->next;
        }
        tail = tail->next;
    }
    
    // Attach the remaining nodes
    if (list1 != nullptr) {
        tail->next = list1;
    } else {
        tail->next = list2;
    }
    
    return dummy.next;
}

// Recursive approach to merge two sorted linked lists
template<typename T>
Node<T>* mergeSortedListsRecursive(Node<T>* list1, Node<T>* list2) {
    // Base cases
    if (list1 == nullptr) return list2;
    if (list2 == nullptr) return list1;
    
    // Recursive merge
    if (list1->data <= list2->data) {
        list1->next = mergeSortedListsRecursive(list1->next, list2);
        return list1;
    } else {
        list2->next = mergeSortedListsRecursive(list1, list2->next);
        return list2;
    }
}

// In-place merge without dummy node (more efficient)
template<typename T>
Node<T>* mergeSortedListsInPlace(Node<T>* list1, Node<T>* list2) {
    if (list1 == nullptr) return list2;
    if (list2 == nullptr) return list1;
    
    // Determine the head of the merged list
    Node<T>* head;
    if (list1->data <= list2->data) {
        head = list1;
        list1 = list1->next;
    } else {
        head = list2;
        list2 = list2->next;
    }
    
    Node<T>* current = head;
    
    // Merge the rest
    while (list1 != nullptr && list2 != nullptr) {
        if (list1->data <= list2->data) {
            current->next = list1;
            list1 = list1->next;
        } else {
            current->next = list2;
            list2 = list2->next;
        }
        current = current->next;
    }
    
    // Attach remaining nodes
    current->next = (list1 != nullptr) ? list1 : list2;
    
    return head;
}

// Helper function to print a linked list from head pointer
template<typename T>
void printList(Node<T>* head, const std::string& label = "") {
    if (!label.empty()) {
        std::cout << label << ": ";
    }
    
    if (head == nullptr) {
        std::cout << "Empty list" << std::endl;
        return;
    }
    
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

// Helper function to create a linked list from array
template<typename T>
Node<T>* createList(const T* arr, size_t size) {
    if (size == 0) return nullptr;
    
    Node<T>* head = new Node<T>(arr[0]);
    Node<T>* current = head;
    
    for (size_t i = 1; i < size; i++) {
        current->next = new Node<T>(arr[i]);
        current = current->next;
    }
    
    return head;
}

// Helper function to delete a linked list
template<typename T>
void deleteList(Node<T>* head) {
    while (head != nullptr) {
        Node<T>* temp = head;
        head = head->next;
        delete temp;
    }
}

int main() {
    std::cout << "=== Merge Sorted Linked Lists Demo ===" << std::endl;
    
    // Test 1: Basic merge with iterative approach
    std::cout << "\n--- Test 1: Iterative Merge ---" << std::endl;
    int arr1[] = {1, 3, 5, 7, 9};
    int arr2[] = {2, 4, 6, 8, 10};
    
    Node<int>* list1 = createList(arr1, 5);
    Node<int>* list2 = createList(arr2, 5);
    
    printList(list1, "List 1");
    printList(list2, "List 2");
    
    Node<int>* merged = mergeSortedLists(list1, list2);
    printList(merged, "Merged");
    deleteList(merged);
    
    // Test 2: Recursive merge
    std::cout << "\n--- Test 2: Recursive Merge ---" << std::endl;
    int arr3[] = {1, 2, 4};
    int arr4[] = {1, 3, 4};
    
    Node<int>* list3 = createList(arr3, 3);
    Node<int>* list4 = createList(arr4, 3);
    
    printList(list3, "List 1");
    printList(list4, "List 2");
    
    Node<int>* merged2 = mergeSortedListsRecursive(list3, list4);
    printList(merged2, "Merged");
    deleteList(merged2);
    
    // Test 3: One empty list
    std::cout << "\n--- Test 3: One Empty List ---" << std::endl;
    int arr5[] = {1, 3, 5};
    
    Node<int>* list5 = createList(arr5, 3);
    Node<int>* list6 = nullptr;
    
    printList(list5, "List 1");
    printList(list6, "List 2");
    
    Node<int>* merged3 = mergeSortedListsInPlace(list5, list6);
    printList(merged3, "Merged");
    deleteList(merged3);
    
    // Test 4: Lists with different lengths
    std::cout << "\n--- Test 4: Different Lengths ---" << std::endl;
    int arr7[] = {1, 2, 3, 4, 5, 6, 7};
    int arr8[] = {0, 8, 9};
    
    Node<int>* list7 = createList(arr7, 7);
    Node<int>* list8 = createList(arr8, 3);
    
    printList(list7, "List 1");
    printList(list8, "List 2");
    
    Node<int>* merged4 = mergeSortedListsInPlace(list7, list8);
    printList(merged4, "Merged");
    deleteList(merged4);
    
    // Test 5: Using LinkedList class wrapper
    std::cout << "\n--- Test 5: Using LinkedList Class ---" << std::endl;
    LinkedList<int> listA = {1, 4, 7, 10};
    LinkedList<int> listB = {2, 3, 5, 8, 9};
    
    std::cout << "List A: ";
    listA.print();
    std::cout << "List B: ";
    listB.print();
    
    Node<int>* headA = listA.release();
    Node<int>* headB = listB.release();
    
    Node<int>* mergedAB = mergeSortedLists(headA, headB);
    
    LinkedList<int> resultList;
    resultList.setHead(mergedAB);
    std::cout << "Merged: ";
    resultList.print();
    
    // Test 6: Lists with duplicate values
    std::cout << "\n--- Test 6: Lists with Duplicates ---" << std::endl;
    int arr9[] = {1, 1, 2, 3, 3};
    int arr10[] = {1, 2, 2, 4};
    
    Node<int>* list9 = createList(arr9, 5);
    Node<int>* list10 = createList(arr10, 4);
    
    printList(list9, "List 1");
    printList(list10, "List 2");
    
    Node<int>* merged5 = mergeSortedListsRecursive(list9, list10);
    printList(merged5, "Merged");
    deleteList(merged5);
    
    // Test 7: String lists
    std::cout << "\n--- Test 7: String Lists ---" << std::endl;
    LinkedList<std::string> strList1 = {"apple", "cherry", "mango"};
    LinkedList<std::string> strList2 = {"banana", "grape", "orange"};
    
    std::cout << "List 1: ";
    strList1.print();
    std::cout << "List 2: ";
    strList2.print();
    
    Node<std::string>* strHead1 = strList1.release();
    Node<std::string>* strHead2 = strList2.release();
    
    Node<std::string>* mergedStr = mergeSortedListsInPlace(strHead1, strHead2);
    
    LinkedList<std::string> resultStr;
    resultStr.setHead(mergedStr);
    std::cout << "Merged: ";
    resultStr.print();
    
    return 0;
}