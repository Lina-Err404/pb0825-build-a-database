// The database


#pragma once
#include <string>
#include "hashTable.h"

class Store {
public: 
    void set(const std::string& key, const std::string& value) {
        table_.set(key, value);
    }

    // Return nullptr if the key does not exist
    const std::string* get(const std::string& key) const {
        return table_.get(key);
    }
private:
    HashTable<std::string> table_;
};