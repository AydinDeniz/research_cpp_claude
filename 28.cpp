// ============================================
// BINARY TREE SERIALIZATION & DESERIALIZATION
// ============================================

#include <iostream>
#include <fstream>
#include <string>
#include <sstream>
#include <queue>
#include <vector>
#include <memory>
#include <iomanip>

// ============================================
// TREE NODE STRUCTURE
// ============================================

template<typename T>
struct TreeNode {
    T data;
    std::shared_ptr<TreeNode<T>> left;
    std::shared_ptr<TreeNode<T>> right;
    
    TreeNode(const T& value) : data(value), left(nullptr), right(nullptr) {}
};

// ============================================
// BINARY TREE SERIALIZER
// ============================================

template<typename T>
class BinaryTreeSerializer {
private:
    const std::string NULL_MARKER = "#";
    const std::string DELIMITER = ",";
    
    // Serialize using preorder traversal
    void serializePreorder(std::shared_ptr<TreeNode<T>> node, std::ostringstream& oss) {
        if (!node) {
            oss << NULL_MARKER << DELIMITER;
            return;
        }
        
        oss << node->data << DELIMITER;
        serializePreorder(node->left, oss);
        serializePreorder(node->right, oss);
    }
    
    // Deserialize using preorder traversal
    std::shared_ptr<TreeNode<T>> deserializePreorder(std::istringstream& iss) {
        std::string value;
        if (!std::getline(iss, value, ',')) {
            return nullptr;
        }
        
        if (value == NULL_MARKER) {
            return nullptr;
        }
        
        T data;
        std::istringstream(value) >> data;
        
        auto node = std::make_shared<TreeNode<T>>(data);
        node->left = deserializePreorder(iss);
        node->right = deserializePreorder(iss);
        
        return node;
    }
    
    // Serialize using level-order traversal
    void serializeLevelOrder(std::shared_ptr<TreeNode<T>> root, std::ostringstream& oss) {
        if (!root) {
            return;
        }
        
        std::queue<std::shared_ptr<TreeNode<T>>> q;
        q.push(root);
        
        while (!q.empty()) {
            auto node = q.front();
            q.pop();
            
            if (node) {
                oss << node->data << DELIMITER;
                q.push(node->left);
                q.push(node->right);
            } else {
                oss << NULL_MARKER << DELIMITER;
            }
        }
    }
    
    // Deserialize using level-order traversal
    std::shared_ptr<TreeNode<T>> deserializeLevelOrder(std::istringstream& iss) {
        std::string value;
        if (!std::getline(iss, value, ',') || value == NULL_MARKER) {
            return nullptr;
        }
        
        T data;
        std::istringstream(value) >> data;
        
        auto root = std::make_shared<TreeNode<T>>(data);
        std::queue<std::shared_ptr<TreeNode<T>>> q;
        q.push(root);
        
        while (!q.empty()) {
            auto node = q.front();
            q.pop();
            
            // Left child
            if (std::getline(iss, value, ',')) {
                if (value != NULL_MARKER) {
                    T leftData;
                    std::istringstream(value) >> leftData;
                    node->left = std::make_shared<TreeNode<T>>(leftData);
                    q.push(node->left);
                }
            }
            
            // Right child
            if (std::getline(iss, value, ',')) {
                if (value != NULL_MARKER) {
                    T rightData;
                    std::istringstream(value) >> rightData;
                    node->right = std::make_shared<TreeNode<T>>(rightData);
                    q.push(node->right);
                }
            }
        }
        
        return root;
    }
    
public:
    // Serialize tree to string (preorder)
    std::string serializeToString(std::shared_ptr<TreeNode<T>> root) {
        std::ostringstream oss;
        serializePreorder(root, oss);
        return oss.str();
    }
    
    // Deserialize tree from string (preorder)
    std::shared_ptr<TreeNode<T>> deserializeFromString(const std::string& data) {
        std::istringstream iss(data);
        return deserializePreorder(iss);
    }
    
    // Serialize tree to string (level-order)
    std::string serializeToStringLevelOrder(std::shared_ptr<TreeNode<T>> root) {
        std::ostringstream oss;
        serializeLevelOrder(root, oss);
        return oss.str();
    }
    
    // Deserialize tree from string (level-order)
    std::shared_ptr<TreeNode<T>> deserializeFromStringLevelOrder(const std::string& data) {
        std::istringstream iss(data);
        return deserializeLevelOrder(iss);
    }
    
    // Serialize tree to file
    bool serializeToFile(std::shared_ptr<TreeNode<T>> root, const std::string& filename) {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for writing: " << filename << std::endl;
            return false;
        }
        
        std::string serialized = serializeToString(root);
        file << serialized;
        file.close();
        
        std::cout << "✅ Tree serialized to file: " << filename << std::endl;
        std::cout << "   Data: " << serialized.substr(0, 50) 
                  << (serialized.length() > 50 ? "..." : "") << std::endl;
        
        return true;
    }
    
    // Deserialize tree from file
    std::shared_ptr<TreeNode<T>> deserializeFromFile(const std::string& filename) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for reading: " << filename << std::endl;
            return nullptr;
        }
        
        std::string data;
        std::getline(file, data);
        file.close();
        
        std::cout << "✅ Tree deserialized from file: " << filename << std::endl;
        
        return deserializeFromString(data);
    }
    
    // Serialize tree to binary file
    bool serializeToBinaryFile(std::shared_ptr<TreeNode<T>> root, const std::string& filename) {
        std::ofstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for writing: " << filename << std::endl;
            return false;
        }
        
        serializeBinary(root, file);
        file.close();
        
        std::cout << "✅ Tree serialized to binary file: " << filename << std::endl;
        return true;
    }
    
    // Deserialize tree from binary file
    std::shared_ptr<TreeNode<T>> deserializeFromBinaryFile(const std::string& filename) {
        std::ifstream file(filename, std::ios::binary);
        if (!file.is_open()) {
            std::cerr << "Failed to open file for reading: " << filename << std::endl;
            return nullptr;
        }
        
        auto root = deserializeBinary(file);
        file.close();
        
        std::cout << "✅ Tree deserialized from binary file: " << filename << std::endl;
        return root;
    }
    
private:
    void serializeBinary(std::shared_ptr<TreeNode<T>> node, std::ofstream& file) {
        if (!node) {
            bool isNull = true;
            file.write(reinterpret_cast<const char*>(&isNull), sizeof(bool));
            return;
        }
        
        bool isNull = false;
        file.write(reinterpret_cast<const char*>(&isNull), sizeof(bool));
        file.write(reinterpret_cast<const char*>(&node->data), sizeof(T));
        
        serializeBinary(node->left, file);
        serializeBinary(node->right, file);
    }
    
    std::shared_ptr<TreeNode<T>> deserializeBinary(std::ifstream& file) {
        bool isNull;
        file.read(reinterpret_cast<char*>(&isNull), sizeof(bool));
        
        if (isNull) {
            return nullptr;
        }
        
        T data;
        file.read(reinterpret_cast<char*>(&data), sizeof(T));
        
        auto node = std::make_shared<TreeNode<T>>(data);
        node->left = deserializeBinary(file);
        node->right = deserializeBinary(file);
        
        return node;
    }
};

// ============================================
// TREE UTILITIES
// ============================================

template<typename T>
class TreeUtilities {
public:
    // Print tree structure
    static void printTree(std::shared_ptr<TreeNode<T>> root, const std::string& prefix = "", bool isLeft = true) {
        if (!root) return;
        
        std::cout << prefix;
        std::cout << (isLeft ? "├── " : "└── ");
        std::cout << root->data << std::endl;
        
        if (root->left || root->right) {
            if (root->left) {
                printTree(root->left, prefix + (isLeft ? "│   " : "    "), true);
            } else {
                std::cout << prefix + (isLeft ? "│   " : "    ") << "├── (null)" << std::endl;
            }
            
            if (root->right) {
                printTree(root->right, prefix + (isLeft ? "│   " : "    "), false);
            } else {
                std::cout << prefix + (isLeft ? "│   " : "    ") << "└── (null)" << std::endl;
            }
        }
    }
    
    // Inorder traversal
    static void inorder(std::shared_ptr<TreeNode<T>> root) {
        if (!root) return;
        
        inorder(root->left);
        std::cout << root->data << " ";
        inorder(root->right);
    }
    
    // Preorder traversal
    static void preorder(std::shared_ptr<TreeNode<T>> root) {
        if (!root) return;
        
        std::cout << root->data << " ";
        preorder(root->left);
        preorder(root->right);
    }
    
    // Level-order traversal
    static void levelOrder(std::shared_ptr<TreeNode<T>> root) {
        if (!root) return;
        
        std::queue<std::shared_ptr<TreeNode<T>>> q;
        q.push(root);
        
        while (!q.empty()) {
            auto node = q.front();
            q.pop();
            
            std::cout << node->data << " ";
            
            if (node->left) q.push(node->left);
            if (node->right) q.push(node->right);
        }
    }
    
    // Count nodes
    static int countNodes(std::shared_ptr<TreeNode<T>> root) {
        if (!root) return 0;
        return 1 + countNodes(root->left) + countNodes(root->right);
    }
    
    // Calculate height
    static int height(std::shared_ptr<TreeNode<T>> root) {
        if (!root) return -1;
        return 1 + std::max(height(root->left), height(root->right));
    }
    
    // Compare two trees
    static bool areEqual(std::shared_ptr<TreeNode<T>> tree1, std::shared_ptr<TreeNode<T>> tree2) {
        if (!tree1 && !tree2) return true;
        if (!tree1 || !tree2) return false;
        
        return (tree1->data == tree2->data) &&
               areEqual(tree1->left, tree2->left) &&
               areEqual(tree1->right, tree2->right);
    }
};

// ============================================
// DEMO SCENARIOS
// ============================================

void demo1_basicSerialization() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 1: Basic Serialization (Preorder)       ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    // Create tree:     1
    //                 / \
    //                2   3
    //               / \
    //              4   5
    
    auto root = std::make_shared<TreeNode<int>>(1);
    root->left = std::make_shared<TreeNode<int>>(2);
    root->right = std::make_shared<TreeNode<int>>(3);
    root->left->left = std::make_shared<TreeNode<int>>(4);
    root->left->right = std::make_shared<TreeNode<int>>(5);
    
    std::cout << "Original Tree:" << std::endl;
    TreeUtilities<int>::printTree(root);
    
    BinaryTreeSerializer<int> serializer;
    
    // Serialize to string
    std::string serialized = serializer.serializeToString(root);
    std::cout << "\nSerialized: " << serialized << std::endl;
    
    // Deserialize from string
    auto reconstructed = serializer.deserializeFromString(serialized);
    
    std::cout << "\nReconstructed Tree:" << std::endl;
    TreeUtilities<int>::printTree(reconstructed);
    
    // Verify equality
    bool equal = TreeUtilities<int>::areEqual(root, reconstructed);
    std::cout << "\nTrees are equal: " << (equal ? "✅ Yes" : "❌ No") << std::endl;
}

void demo2_fileSerializationText() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 2: File Serialization (Text Format)     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    // Create tree:     10
    //                 /  \
    //               20    30
    //              /  \     \
    //            40   50    60
    
    auto root = std::make_shared<TreeNode<int>>(10);
    root->left = std::make_shared<TreeNode<int>>(20);
    root->right = std::make_shared<TreeNode<int>>(30);
    root->left->left = std::make_shared<TreeNode<int>>(40);
    root->left->right = std::make_shared<TreeNode<int>>(50);
    root->right->right = std::make_shared<TreeNode<int>>(60);
    
    std::cout << "Original Tree:" << std::endl;
    TreeUtilities<int>::printTree(root);
    
    std::cout << "\nTree Statistics:" << std::endl;
    std::cout << "  Nodes: " << TreeUtilities<int>::countNodes(root) << std::endl;
    std::cout << "  Height: " << TreeUtilities<int>::height(root) << std::endl;
    
    BinaryTreeSerializer<int> serializer;
    
    // Serialize to file
    std::string filename = "tree_data.txt";
    serializer.serializeToFile(root, filename);
    
    // Deserialize from file
    auto reconstructed = serializer.deserializeFromFile(filename);
    
    std::cout << "\nReconstructed Tree:" << std::endl;
    TreeUtilities<int>::printTree(reconstructed);
    
    // Verify
    bool equal = TreeUtilities<int>::areEqual(root, reconstructed);
    std::cout << "\nVerification: " << (equal ? "✅ Success" : "❌ Failed") << std::endl;
}

void demo3_binaryFileSerialization() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 3: Binary File Serialization            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    // Create tree:     100
    //                 /   \
    //               50    150
    //              /  \   /  \
    //            25  75 125 175
    
    auto root = std::make_shared<TreeNode<int>>(100);
    root->left = std::make_shared<TreeNode<int>>(50);
    root->right = std::make_shared<TreeNode<int>>(150);
    root->left->left = std::make_shared<TreeNode<int>>(25);
    root->left->right = std::make_shared<TreeNode<int>>(75);
    root->right->left = std::make_shared<TreeNode<int>>(125);
    root->right->right = std::make_shared<TreeNode<int>>(175);
    
    std::cout << "Original Tree (Inorder): ";
    TreeUtilities<int>::inorder(root);
    std::cout << std::endl;
    
    BinaryTreeSerializer<int> serializer;
    
    // Serialize to binary file
    std::string filename = "tree_data.bin";
    serializer.serializeToBinaryFile(root, filename);
    
    // Deserialize from binary file
    auto reconstructed = serializer.deserializeFromBinaryFile(filename);
    
    std::cout << "\nReconstructed Tree (Inorder): ";
    TreeUtilities<int>::inorder(reconstructed);
    std::cout << std::endl;
    
    // Verify
    bool equal = TreeUtilities<int>::areEqual(root, reconstructed);
    std::cout << "\nVerification: " << (equal ? "✅ Success" : "❌ Failed") << std::endl;
}

void demo4_levelOrderSerialization() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 4: Level-Order Serialization            ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    auto root = std::make_shared<TreeNode<int>>(1);
    root->left = std::make_shared<TreeNode<int>>(2);
    root->right = std::make_shared<TreeNode<int>>(3);
    root->left->left = std::make_shared<TreeNode<int>>(4);
    root->left->right = std::make_shared<TreeNode<int>>(5);
    root->right->left = std::make_shared<TreeNode<int>>(6);
    root->right->right = std::make_shared<TreeNode<int>>(7);
    
    std::cout << "Original Tree:" << std::endl;
    TreeUtilities<int>::printTree(root);
    
    BinaryTreeSerializer<int> serializer;
    
    // Serialize using level-order
    std::string serialized = serializer.serializeToStringLevelOrder(root);
    std::cout << "\nLevel-Order Serialized: " << serialized << std::endl;
    
    // Deserialize
    auto reconstructed = serializer.deserializeFromStringLevelOrder(serialized);
    
    std::cout << "\nReconstructed Tree:" << std::endl;
    TreeUtilities<int>::printTree(reconstructed);
    
    std::cout << "\nOriginal Level-Order: ";
    TreeUtilities<int>::levelOrder(root);
    std::cout << "\nReconstructed Level-Order: ";
    TreeUtilities<int>::levelOrder(reconstructed);
    std::cout << std::endl;
}

void demo5_stringTree() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   DEMO 5: String Data Tree                     ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    auto root = std::make_shared<TreeNode<std::string>>("root");
    root->left = std::make_shared<TreeNode<std::string>>("left");
    root->right = std::make_shared<TreeNode<std::string>>("right");
    root->left->left = std::make_shared<TreeNode<std::string>>("left-left");
    root->left->right = std::make_shared<TreeNode<std::string>>("left-right");
    
    std::cout << "Original Tree:" << std::endl;
    TreeUtilities<std::string>::printTree(root);
    
    BinaryTreeSerializer<std::string> serializer;
    
    std::string filename = "string_tree.txt";
    serializer.serializeToFile(root, filename);
    
    auto reconstructed = serializer.deserializeFromFile(filename);
    
    std::cout << "\nReconstructed Tree:" << std::endl;
    TreeUtilities<std::string>::printTree(reconstructed);
}

// ============================================
// MAIN FUNCTION
// ============================================

int main() {
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   BINARY TREE SERIALIZATION & DESERIALIZATION  ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    
    demo1_basicSerialization();
    demo2_fileSerializationText();
    demo3_binaryFileSerialization();
    demo4_levelOrderSerialization();
    demo5_stringTree();
    
    std::cout << "\n";
    std::cout << "╔════════════════════════════════════════════════╗" << std::endl;
    std::cout << "║   ALL DEMOS COMPLETED SUCCESSFULLY! ✅         ║" << std::endl;
    std::cout << "╚════════════════════════════════════════════════╝" << std::endl;
    std::cout << "\n";
    
    return 0;
}