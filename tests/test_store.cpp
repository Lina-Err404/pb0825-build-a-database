#include <cassert>
#include <cstdio>
#include <iostream>

#include "store.h"

static const char* kPath = "build/test_store.db";

static void testPersistsAcrossRestart() {
    std::remove(kPath);
    {
        Store s(kPath);
        s.set("name", "John Doe");  // val with space
        s.set("name", "Jane Doe");  // overwrite
        s.set("empty", "");
    }  // Store destroyed >>> program exited
    {
        Store s(kPath);  // replays the log
        assert(s.get("name") && *s.get("name") == "Jane Doe");
        assert(s.get("empty") && s.get("empty")->empty());
        assert(s.get("missing") == nullptr);
    }
    std::remove(kPath);
}

static void testSurvivesTruncatedLastLine() {
    std::remove(kPath);
    {
        Store s(kPath);
        s.set("a", "1");
    }
    std::FILE* f = std::fopen(kPath, "a");
    assert(f != nullptr);
    std::fputs("SET 1:b 9:trunc", f);
    std::fclose(f);
    Store s(kPath);
    assert(s.get("a") && *s.get("a") == "1");
    assert(s.get("b") == nullptr);
    std::remove(kPath);
}

static void testDeleteAndFlushSurviveRestart() {
    std::remove(kPath);
    {
        Store s(kPath);
        s.set("a", "1");
        s.set("b", "2");
        s.del("a");
    }
    {
        Store s(kPath);
        assert(s.get("a") == nullptr);
        assert(s.get("b") && *s.get("b") == "2");
        s.flush();
    }
    {
        Store s(kPath);
        assert(s.get("b") == nullptr);
    }
    std::remove(kPath);
}

static void testExpiryPersists() {
    std::remove(kPath);
    {
        Store s(kPath);
        s.set("a", "1");
        s.expireAt("a", Store::nowMs() + 60000);
    }
    {
        Store s(kPath);
        long long t = s.ttlSeconds("a");
        assert(t > 50 && t <= 60);
    }
    std::remove(kPath);
}

static void testAbortedTransactionNotPersisted() {
    std::remove(kPath);
    {
        Store s(kPath);
        s.set("a", "1");
        s.beginTransaction();
        s.set("a", "2");
        s.abortTransaction();
        s.beginTransaction();
        s.set("b", "3");
        s.commitTransaction();
    }
    Store s(kPath);
    assert(*s.get("a") == "1");
    assert(*s.get("b") == "3");
    std::remove(kPath);
}

static void testHashesAndListsPersist() {
    std::remove(kPath);
    {
        Store s(kPath);
        bool ok = true;
        s.hset("h", "f", "v", ok);
        s.push("l", "x", false, ok);
        s.push("l", "w", true, ok);
    }
    Store s(kPath);
    assert(s.hget("h", "f") && *s.hget("h", "f") == "v");
    auto items = s.lrange("l", 0, -1);
    assert(items.size() == 2 && items[0] == "w" && items[1] == "x");
    std::remove(kPath);
}

int main() {
    testPersistsAcrossRestart();
    testSurvivesTruncatedLastLine();
    testDeleteAndFlushSurviveRestart();
    testExpiryPersists();
    testAbortedTransactionNotPersisted();
    testHashesAndListsPersist();
    std::cout << "All store tests passed\n";
    return 0;
}