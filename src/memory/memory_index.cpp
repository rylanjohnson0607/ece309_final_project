// src/memory/memory_index.cpp — YOU IMPLEMENT. Spec §4.3.

#include "memory/memory_index.h"


MemoryIndex::~MemoryIndex() {
    clear();
}

bool MemoryIndex::insert(MemoryRecord rec) {
    Node* current = root_;
    Node* parent = nullptr;

    while (current != nullptr)
    {
        if (rec.id == current->rec.id)
        {
            return false;
        }

        parent = current;

        if (rec.id < current->rec.id)
        {
            current = current->left;
        }
        else
        {
            current = current->right;
        }
    }

    Node* node = new Node{rec, nullptr, nullptr};

    if (parent == nullptr)
    {
        root_ = node;
    }
    else if (rec.id < parent->rec.id)
    {
        parent->left = node;
    }
    else
    {
        parent->right = node;
    }

    ++count_;
    return true;
}

const MemoryRecord* MemoryIndex::find(std::uint64_t id) const {
    const Node* current = root_;


    while (current != nullptr)
    {
        if (id == current->rec.id)
        {
            return &(current->rec);
        }
        if (id < current->rec.id)
        {
            current = current->left;
        }
        else
        {
            current = current->right;
        }
    }

    return nullptr;
}

bool MemoryIndex::remove(std::uint64_t id) {
    Node* current = root_;
    Node* parent = nullptr;

    while (current != nullptr && current->rec.id != id)
    {
        parent = current;

        if (id < current->rec.id)
        {
            current = current->left;
        }
        else
        {
            current = current->right;
        }
    }

    if (current == nullptr)
    {
        return false;
    }

    if (current->left != nullptr && current->right != nullptr) //two child case
    {
        Node* successorParent = current;
        Node* successor = current->right;

        while (successor->left != nullptr)
        {
            successorParent = successor;
            successor = successor->left;
        }

        current->rec.text = successor->rec.text;
        current->rec.id = successor->rec.id;

        parent = successorParent;
        current = successor; //sets current = succesor to delete at end of func
    }

    Node* replacement = current->left; //one child case

    if (replacement == nullptr)
    {
        replacement = current->right;
    }

    if (parent == nullptr)
    {
        root_ = replacement;
    }
    else if (parent->left == current) //handle's all cases
    {
        parent->left = replacement;
    }
    else
    {
        parent->right = replacement;
    }

    delete current;
    --count_;
    return true;
}

std::size_t MemoryIndex::size() const noexcept { return count_; }

//Recursive height function for a node
std::size_t MemoryIndex::height_of(const Node* node) const //helper
{
    if (node == nullptr)
    {
        return 0;
    }

    const std::size_t leftHeight = height_of(node->left);
    const std::size_t rightHeight = height_of(node->right);

    return 1 + std::max(leftHeight, rightHeight);
}

std::size_t MemoryIndex::height() const {
    return height_of(root_); //recursive helper function is able to handle all cases
}

void MemoryIndex::for_each_in_order(const std::function<void(const MemoryRecord&)>& fn) const {
std::vector<const Node*> stack;
    const Node* current = root_;

    while ( !(current == nullptr && stack.empty()) )
    {
        while (current != nullptr)
        {
            stack.push_back(current);
            current = current->left;
        }

        current = stack.back();
        stack.pop_back();

        fn(current->rec);
        current = current->right;
    }
}

//helper recursive function for clear
void MemoryIndex::destroy(Node* node)
{
    if (node == nullptr)
    {
        return;
    }

    destroy(node->left);
    destroy(node->right);
    delete node;
}

void MemoryIndex::clear() {
    destroy(root_);
    root_ = nullptr;
    count_ = 0;
}
