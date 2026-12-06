// Unit tests for hashTable. Run with: make test

#include <cassert>
#include <iostream>
#include <string>

#include "hashTable.h"

static void testSetGet() {
    HashTable<std::string> t;
    const bool inserted = t.set("a", "1");
    assert(inserted);
    assert(t.get("a") != nullptr && *t.get("a") == "1");
    assert(t.get("missing") == nullptr);
    assert(t.size() == 1);
}

static void testOverwrite() {
    HashTable<std::string> t;
    t.set("a", "1");
    const bool inserted = t.set("a", "2");
    assert(!inserted);
    assert(*t.get("a") == "2");
    assert(t.size() == 1);
}

static void testErase() {
    HashTable<std::string> t;
    t.set("a", "1");
    assert(t.erase("a"));
    assert(!t.erase("a"));
    assert(!t.contains("a"));
    assert(t.size() == 0);
}

static void testManyKeysForcesResize() {
    HashTable<int> t;
    for (int i = 0; i < 5000; i++) {
        t.set("key" + std::to_string(i), i);
    }
    assert(t.size() == 5000);
    for (int i = 0; i < 5000; i++) {
        const int* v = t.get("key" + std::to_string(i));
        assert(v != nullptr && *v == i);
    }
    for (int i = 0; i < 5000; i += 2) {
        t.erase("key" + std::to_string(i));
    }
    assert(t.size() == 2500);
    assert(!t.contains("key0") && t.contains("key1"));
}

static void testClearAndForEach() {
    HashTable<int> t;
    t.set("x", 1);
    t.set("y", 2);
    int sum = 0;
    t.forEach([&](const std::string&, int v) { sum += v; });
    assert(sum == 3);
    t.clear();
    assert(t.size() == 0 && !t.contains("x"));
}

int main() {
    testSetGet();
    testOverwrite();
    testErase();
    testManyKeysForcesResize();
    testClearAndForEach();
    std::cout << "All hash table tests passed\n";
    return 0;
}