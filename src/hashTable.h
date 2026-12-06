// hashTable.h
// Written without std::map / std::unordered_map, as the assignment requires.

#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

template <typename V>
class HashTable {
public:
    HashTable() : buckets_(kInitialBuckets) {}

    HashTable(const HashTable& other) : buckets_(kInitialBuckets) {
        copyFrom(other);
    }
    HashTable& operator=(const HashTable& other) {
        if (this != &other) {
            clear();
            copyFrom(other);
        }
        return *this;
    }
    HashTable(HashTable&&) = default;
    HashTable& operator=(HashTable&&) = default;

    // Inserts or overwrites (last write wins)
    // Returns true if the key was new, false if it replaced an existing value
    bool set(const std::string& key, V value) {
        if (Node* existing = find(key)) {
            existing->value = std::move(value);
            return false;
        }
        if ((size_ + 1) * 4 > buckets_.size() * 3) {  // load factor > 0.75
            rehash(buckets_.size() * 2);
        }
        const std::size_t i = indexFor(key, buckets_.size());
        auto node = std::make_unique<Node>(key, std::move(value));
        node->next = std::move(buckets_[i]);  // push onto front of chain
        buckets_[i] = std::move(node);
        ++size_;
        return true;
    }

    // Returns a pointer to the value, or nullptr if the key is absent
    V* get(const std::string& key) {
        Node* n = find(key);
        return n ? &n->value : nullptr;
    }

    const V* get(const std::string& key) const {
        const Node* n = find(key);
        return n ? &n->value : nullptr;
    }

    bool contains(const std::string& key) const { return find(key) != nullptr; }

    // Removes a key. Returns true if it existed
    bool erase(const std::string& key) {
        std::unique_ptr<Node>* link = &buckets_[indexFor(key, buckets_.size())];
        while (*link) {
            if ((*link)->key == key) {
                *link = std::move((*link)->next);  // unlink the node
                --size_;
                return true;
            }
            link = &(*link)->next;
        }
        return false;
    }

    void clear() {
        buckets_.clear();
        buckets_.resize(kInitialBuckets);
        size_ = 0;
    }

    std::size_t size() const { return size_; }

    // Calls fn(key, value) for every entry, in no particular order
    // Used later for RANGE, HGETALL, and compacting the log
    template <typename Fn>
    void forEach(Fn fn) const {
        for (const auto& head : buckets_) {
            for (const Node* n = head.get(); n != nullptr; n = n->next.get()) {
                fn(n->key, n->value);
            }
        }
    }

private:
    struct Node {
        Node(std::string k, V v) : key(std::move(k)), value(std::move(v)) {}
        std::string key;
        V value;
        std::unique_ptr<Node> next;
    };

    void copyFrom(const HashTable& other) {
        other.forEach([this](const std::string& k, const V& v) { set(k, v); });
    }

    static constexpr std::size_t kInitialBuckets = 16;

    // FNV-1a, 64-bit
    static std::uint64_t hash(const std::string& s) {
        std::uint64_t h = 14695981039346656037ULL;
        for (unsigned char c : s) {
            h ^= c;
            h *= 1099511628211ULL;
        }
        return h;
    }

    static std::size_t indexFor(const std::string& key, std::size_t n) {
        return static_cast<std::size_t>(hash(key) % n);
    }

    Node* find(const std::string& key) const {
        Node* n = buckets_[indexFor(key, buckets_.size())].get();
        while (n != nullptr && n->key != key) n = n->next.get();
        return n;
    }

    // Moves every node into a new, larger bucket array
    void rehash(std::size_t newCount) {
        std::vector<std::unique_ptr<Node>> fresh(newCount);
        for (auto& head : buckets_) {
            while (head) {
                std::unique_ptr<Node> node = std::move(head);
                head = std::move(node->next);
                const std::size_t i = indexFor(node->key, newCount);
                node->next = std::move(fresh[i]);
                fresh[i] = std::move(node);
            }
        }
        buckets_ = std::move(fresh);
    }
    std::vector<std::unique_ptr<Node>> buckets_;
    std::size_t size_ = 0;
};