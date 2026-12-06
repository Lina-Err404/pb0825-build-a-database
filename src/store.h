// In-memory HashTable backed by an append-only log

#pragma once
#include <string>
#include <vector>

#include "hashTable.h"
#include "appendLog.h"

class Store {
public:
    // Path is the log file 
    explicit Store(const std::string& path = "data.db") : log_(path) {
        log_.openAndReplay([this](const std::vector<std::string>& rec) {
            replay(rec);
        });
    }

    void set(const std::string& key, const std::string& value) {
        log_.append({"SET", key, value});
        table_.set(key, value);
    }

    // Return nullptr if key does not exist
    const std::string* get(const std::string& key) const {
        return table_.get(key);
    }

    bool exists(const std::string& key) const {
        return table_.contains(key);
    }

    bool del(const std::string& key) {
        if (!table_.contains(key))
            return false;
        log_.append({"DEL", key});
        table_.erase(key);
        return true;
    }

    // Remove every key
    void flush() {
        log_.append({"FLUSHDB"});
        table_.clear();
    }

private:
    // Apply record read from log to memory only
    void replay(const std::vector<std::string>& rec) {
        if (rec[0] == "SET" && rec.size() == 3) {
            table_.set(rec[1], rec[2]);
        } else if (rec[0] == "DEL" && rec.size() == 2) {
            table_.erase(rec[1]);
        } else if (rec[0] == "FLUSHDB") {
            table_.clear();
        }
    }

    HashTable<std::string> table_;
    AppendLog log_;
};