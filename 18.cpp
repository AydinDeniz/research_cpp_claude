// ============================================
// TEMPLATED BINARY SEARCH TREE
// ============================================

#include <iostream>
#include <memory>
#include <queue>
#include <vector>
#include <functional>
#include <iomanip>
#include <sstream>

// ============================================
// BST NODE
// ============================================

template<typename T>
struct BSTNode {
    T data;
    std::shared_ptr<BSTNode<T>> left;
    std::shared_ptr<BSTNode<T>> right;
    
    BSTNode(const T& value) : data(value), left(nullptr), right(nullptr) {}
};

// ============================================
// BINARY SEARCH TREE
// ============================================

template<typename T>
class BinarySearchTree {
private:
    std::shared_ptr<BSTNode<T>> root;
    size_t nodeCount;
    
    // Helper: Insert recursively
    std::shared_ptr<BSTNode<T>> insertHelper(std::shared_ptr<BSTNode<T>> node, const T& value) {
        if (!node) {
            nodeCount++;
            return std::make_shared<BSTNode<T>>(value);
        }
        
        if (value < node->data) {
            node->left = insertHelper(node->left, value);
        } else if (value > node->data) {
            node->right = insertHelper(node->right, value);
        }
        // If equal, don't insert (no duplicates)
        
        return node;
    }
    
    // Helper: Search recursively
    bool searchHelper(std::shared_ptr<BSTNode<T>> node, const T& value) const {
        if (!node) {
            return false;
        }
        
        if (value == node->data) {
            return true;
        } else if (value < node->data) {
            return searchHelper(node->left, value);
        } else {
            return searchHelper(node->right, value);
        }
    }
    
    // Helper: Find minimum value node
    std::shared_ptr<BSTNode<T>> findMin(std::shared_ptr<BSTNode<T>> node) const {
        while (node && node->left) {
            node = node->left;
        }
        return node;
    }
    
    // Helper: Delete recursively
    std::shared_ptr<BSTNode<T>> deleteHelper(std::shared_ptr<BSTNode<T>> node, const T& value, bool& deleted) {
        if (!node) {
            return nullptr;
        }
        
        if (value < node->data) {
            node->left = deleteHelper(node->left, value, deleted);
        } else if (value > node->data) {
            node->right = deleteHelper(node->right, value, deleted);
        } else {
            // Node found - delete it
            deleted = true;
            nodeCount--;
            
            // Case 1: No children (leaf node)
            if (!node->left && !node->right) {
                return nullptr;
            }
            
            // Case 2: One child
            if (!node->left) {
                return node->right;
            }
            if (!node->right) {
                return node->left;
            }
            
            // Case 3: Two children
            // Find inorder successor (minimum in right subtree)
            auto successor = findMin(node->right);
            node->data = successor->data;
            node->right = deleteHelper(node->right, successor->data, deleted);
        }
        
        return node;
    }
    
    // Helper: Inorder traversal
    void inorderHelper(std::shared_ptr<BSTNode<T>> node, std::function<void(const T&)> visit) const {
        if (!node) return;
        
        inorderHelper(node->left, visit);
        visit(node->data);
        inorderHelper(node->right, visit);
    }
    
    // Helper: Preorder traversal
    void preorderHelper(std::shared_ptr<BSTNode<T>> node, std::function<void(const T&)> visit) const {
        if (!node) return;
        
        visit(node->data);
        preorderHelper(node->left, visit);
        preorderHelper(node->right, visit);
    }
    
    // Helper: Postorder traversal
    void postorderHelper(std::shared_ptr<BSTNode<T>> node, std::function<void(const T&)> visit) const {
        if (!node) return;
        
        postorderHelper(node->left, visit);
        postorderHelper(node->right, visit);
        visit(node->data);
    }
    
    // Helper: Calculate height
    int heightHelper(std::shared_ptr<BSTNode<T>> node) const {
        if (!node) return -1;
        
        int leftHeight = heightHelper(node->left);
        int rightHeight = heightHelper(node->right);
        
        return 1 + std::max(leftHeight, rightHeight);
    }
    
    // Helper: Print tree structure
    void printTreeHelper(std::shared_ptr<BSTNode<T>> node, const std::string& prefix, bool isLeft) const {
        if (!node) return;
        
        std::cout << prefix;
        std::cout << (isLeft ? "├── " : "└── ");
        std::cout << node->data << std::endl;
        
        if (node->left || node->right) {
            if (node->left) {
                printTreeHelper(node->left, prefix + (isLeft ? "│   " : "    "), true);
            } else {
                std::cout << prefix + (isLeft ? "│   " : "    ") << "├── (null)" << std::endl;
            }
            
            if (node->right) {
                printTreeHelper(node->right, prefix + (isLeft ? "│   " : "    "), false);
            } else {
                std::cout << prefix + (isLeft ? "│   " : "    ") << "└── (null)" << std::endl;
            }
        }
    }
    
public:
    BinarySearchTree() : root(nullptr), nodeCount(0) {}
    
    // Insert a value
    void insert(const T& value) {
        root = insertHelper(root, value);
    }
    
    // Search for a value
    bool search(const T& value) const {
        return searchHelper(root, value);
    }
    
    // Delete a value
    bool remove(const T& value) {
        bool deleted = false;
        root = deleteHelper(root, value, deleted);
        return deleted;
    }
    
    // Get size
    size_t size() const {
        return nodeCount;
    }
    
    // Check if empty
    bool empty() const {
        return nodeCount == 0;
    }
    
    // Get height
    int height() const {
        return heightHelper(root);
    }
    
    // Clear the tree
    void clear() {
        root = nullptr;
        nodeCount = 0;
    }
    
    // Traversals
    void inorder(std::function<void(const T&)> visit) const {
        inorderHelper(root, visit);
    }
    
    void preorder(std::function<void(const T&)> visit) const {
        preorderHelper(root, visit);
    }
    
    void postorder(std::function<void(const T&)> visit) const {
        postorderHelper(root, visit);
    }
    
    // Level-order traversal (BFS)
    void levelOrder(std::function<void(const T&)> visit) const {
        if (!root) return;
        
        std::queue<std::shared_ptr<BSTNode<T>>> q;
        q.push(root);
        
        while (!q.empty()) {
            auto node = q.front();
            q.pop();
            
            visit(node->data);
            
            if (node->left) q.push(node->left);
            if (node->right) q.push(node->right);
        }
    }
    
    // Find minimum value
    T findMin() const {
        if (!root) throw std::runtime_error("Tree is empty");
        
        auto node = findMin(root);
        return node->data;
    }
    
    // Find maximum value
    T findMax() const {
        if (!root) throw std::runtime_error("Tree is empty");
        
        auto node = root;
        while (node->right) {
            node = node->right;
        }
        return node->data;
    }
    
    // Print tree structure
    void printTree() const {
        if (!root) {
            std::cout << "(empty tree)" << std::endl;
            return;
        }
        
        std::cout << "Tree Structure:" << std::endl;
        std::cout << "Root: " << root->data << std::endl;
        
        if (root->left) {
            printTreeHelper(root->left, "", true);
        } else {
            std::cout << "├── (null)" << std::endl;
        }
        
        if (root->right) {
            printTreeHelper(root->right, "", false);
        } else {
            std::cout << "└── (null)" << std::endl;
        }
    }
    
    // Get all values as vector (inorder)
    std::vector<T> toVector() const {
        std::vector<T> result;
        inorder([&result](const T& value) {
            result.push_back(value);
        });
        return result;
    }
};

// ============================================
// DEMO FUNCTIONS
// ============================================

void demo1_integerBST() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Integer Binary Search Tree           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BinarySearchTree<int> bst;
    
    // Insert values
    std::cout << "Inserting: 50, 30, 70, 20, 40, 60, 80" << std::endl;
    bst.insert(50);
    bst.insert(30);
    bst.insert(70);
    bst.insert(20);
    bst.insert(40);
    bst.insert(60);
    bst.insert(80);
    
    std::cout << "\nTree size: " << bst.size() << std::endl;
    std::cout << "Tree height: " << bst.height() << std::endl;
    
    bst.printTree();
    
    // Traversals
    std::cout << "\nInorder: ";
    bst.inorder([](int val) { std::cout << val << " "; });
    std::cout << std::endl;
    
    std::cout << "Preorder: ";
    bst.preorder([](int val) { std::cout << val << " "; });
    std::cout << std::endl;
    
    std::cout << "Postorder: ";
    bst.postorder([](int val) { std::cout << val << " "; });
    std::cout << std::endl;
    
    std::cout << "Level-order: ";
    bst.levelOrder([](int val) { std::cout << val << " "; });
    std::cout << std::endl;
    
    // Search
    std::cout << "\nSearch 40: " << (bst.search(40) ? "Found ✅" : "Not found ❌") << std::endl;
    std::cout << "Search 25: " << (bst.search(25) ? "Found ✅" : "Not found ❌") << std::endl;
    
    // Min/Max
    std::cout << "\nMinimum: " << bst.findMin() << std::endl;
    std::cout << "Maximum: " << bst.findMax() << std::endl;
}

void demo2_deletionOperations() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: Deletion Operations                  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BinarySearchTree<int> bst;
    
    // Build tree
    std::vector<int> values = {50, 30, 70, 20, 40, 60, 80, 10, 25, 35, 45};
    for (int val : values) {
        bst.insert(val);
    }
    
    std::cout << "Initial tree:" << std::endl;
    bst.printTree();
    
    // Delete leaf node
    std::cout << "\n--- Deleting 10 (leaf node) ---" << std::endl;
    bst.remove(10);
    bst.printTree();
    
    // Delete node with one child
    std::cout << "\n--- Deleting 20 (one child) ---" << std::endl;
    bst.remove(20);
    bst.printTree();
    
    // Delete node with two children
    std::cout << "\n--- Deleting 30 (two children) ---" << std::endl;
    bst.remove(30);
    bst.printTree();
    
    std::cout << "\nFinal inorder: ";
    bst.inorder([](int val) { std::cout << val << " "; });
    std::cout << std::endl;
}

void demo3_stringBST() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: String Binary Search Tree            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BinarySearchTree<std::string> bst;
    
    // Insert words
    std::vector<std::string> words = {"dog", "cat", "elephant", "ant", "bear", "fox", "giraffe"};
    
    std::cout << "Inserting words: ";
    for (const auto& word : words) {
        std::cout << word << " ";
        bst.insert(word);
    }
    std::cout << "\n" << std::endl;
    
    bst.printTree();
    
    std::cout << "\nAlphabetical order (inorder): ";
    bst.inorder([](const std::string& word) { std::cout << word << " "; });
    std::cout << std::endl;
    
    std::cout << "\nSearch 'cat': " << (bst.search("cat") ? "Found ✅" : "Not found ❌") << std::endl;
    std::cout << "Search 'zebra': " << (bst.search("zebra") ? "Found ✅" : "Not found ❌") << std::endl;
}

struct Person {
    std::string name;
    int age;
    
    bool operator<(const Person& other) const {
        return age < other.age;
    }
    
    bool operator>(const Person& other) const {
        return age > other.age;
    }
    
    bool operator==(const Person& other) const {
        return age == other.age;
    }
    
    friend std::ostream& operator<<(std::ostream& os, const Person& p) {
        os << p.name << "(" << p.age << ")";
        return os;
    }
};

void demo4_customObjects() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Custom Objects (Person by Age)       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    BinarySearchTree<Person> bst;
    
    bst.insert({"Alice", 30});
    bst.insert({"Bob", 25});
    bst.insert({"Charlie", 35});
    bst.insert({"Diana", 20});
    bst.insert({"Eve", 40});
    
    std::cout << "People sorted by age (inorder):" << std::endl;
    bst.inorder([](const Person& p) {
        std::cout << "  " << p << std::endl;
    });
    
    Person searchPerson = {"Unknown", 25};
    std::cout << "\nSearch for age 25: " 
              << (bst.search(searchPerson) ? "Found ✅" : "Not found ❌") << std::endl;
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   TEMPLATED BINARY SEARCH TREE DEMOS           ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_integerBST();
    demo2_deletionOperations();
    demo3_stringBST();
    demo4_customObjects();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}