// value.h
// A stored value: a string, a hash, or a list

#pragma once

#include <string>
#include <vector>

#include "hashTable.h"

enum class ValueType { String, Hash, List };

struct Value {
    ValueType type = ValueType::String;
    std::string str;                // use when type == String
    HashTable<std::string> hash;    // use when type == Hash
    std::vector<std::string> list;  // use when type == List
};