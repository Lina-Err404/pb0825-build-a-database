// In-memory HashTable backed by an append-only log
// Suports: strings, deletion, expiration (TTL), range queries

#pragma once
#include <string>
#include <vector>
#include <chrono>

#include "appendLog.h"
#include "hashTable.h"

class Store {
public:
    // Path is the log file 
    explicit Store(const std::string& path = "data.db") : log_(path) {
        log_.openAndReplay([this](const std::vector<std::string>& rec) {
            replay(rec);
        });
    }

    // Current wall-clock time (Unix milliseconds)
    static long long nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(
                        system_clock::now().time_since_epoch()).count();
    }


    /*
    **************   BASIC OPERATIONS  **************
    */

    // Store a value (last write wins)
    void set(const std::string& key, const std::string& value) {
        record({"SET", key, value});
        expiry_.erase(key);
        table_.set(key, value);
    }

    // Return nullptr if key does not exist
    const std::string* get(const std::string& key) {
        purgeIfExpired(key);
        return table_.get(key);
    }

    bool exists(const std::string& key) {
        purgeIfExpired(key);
        return table_.contains(key);
    }

    // Remove a key, return true if existed. Only log real deletion
    bool del(const std::string& key) {
        purgeIfExpired(key);
        if (!table_.contains(key))
            return false;
        record({"DEL", key});
        table_.erase(key);
        expiry_.erase(key);
        return true;
    }

    // Remove every key
    void flush() {
        record({"FLUSHDB"});
        table_.clear();
        expiry_.clear();
    }

    /*
    **************   EXPIRATION  **************
    */

    // Set absolute expiry time. Return true if key exists 
    bool expireAt(const std::string& key, long long atMs) {
        purgeIfExpired(key);
        if (!table_.contains(key))
            return false;
        record({"EXPIREAT", key, std::to_string(atMs)});
        expiry_.set(key, atMs);
        return true;
    }

    // Seconds left, with -1 = no expiry, and -2 = key missing / expired
    long long ttlSeconds(const std::string& key){
        purgeIfExpired(key);
        if (!table_.contains(key))
            return -2;
        const long long* at = expiry_.get(key);
        if (!at)
            return -1;
        const long long msLeft = *at - nowMs();
        return (msLeft + 999) / 1000; // round up (1ms reads as 1s)
    }

    /*
    **************   RANGE QUERIES  **************
    */

    // Return keys in [start, end] (inclusive), sorted
    // An empty start or empty end means "unbounded", so RANGE d "" 
    // returns every key from "d" onward
    std::vector<std::string> range(const std::string& start,
                                    const std::string& end) {
        std::vector<std::string> keys;
        table_.forEach([&](const std::string& k, const std::string&) {
            const bool aboveStart = start.empty() || k >= start;
            const bool belowEnd = end.empty() || k <= end;  // "" = unbounded
            if (aboveStart && belowEnd) 
                keys.push_back(k);
        });
        // Drop expired keys, then sort.
        std::vector<std::string> live;
        for (const auto& k : keys) 
            if (exists(k)) 
                live.push_back(k);
        insertionSort(live);
        return live;
    }
    
    void beginTransaction() {
        inTxn_ = true;
        pendingLog_.clear();
        savedTable_ = table_;
        savedExpiry_ = expiry_;
    }

    void commitTransaction() {
        for (const auto& rec : pendingLog_)
            log_.append(rec);
        pendingLog_.clear();
        inTxn_ = false;
    }

    void abortTransaction() {
        table_ = savedTable_;
        expiry_ = savedExpiry_;
        pendingLog_.clear();
        inTxn_ = false;
    }

private:
    // Apply record read from log to memory only
    void replay(const std::vector<std::string>& rec) {
        if (rec[0] == "SET" && rec.size() == 3) {
            table_.set(rec[1], rec[2]);
            expiry_.erase(rec[1]);
        } else if (rec[0] == "DEL" && rec.size() == 2) {
            table_.erase(rec[1]);
            expiry_.erase(rec[1]);
        } else if (rec[0] == "FLUSHDB") {
            table_.clear();
            expiry_.clear();
        } else if (rec[0] == "EXPIREAT" && rec.size() == 3) {
            try {
                expiry_.set(rec[1], std::stoll(rec[2]));
            } catch (...) {

            }
        }
    }

    // Expiration: if the key's deadline passed, remove it immediately. Does not write to log
    void purgeIfExpired(const std::string& key) {
        const long long* at = expiry_.get(key);
        if (at && *at <= nowMs()) {
            table_.erase(key);
            expiry_.erase(key);
        }
    }

    // Insertion sort
    static void insertionSort(std::vector<std::string>& v) {
        for (std::size_t i = 1; i < v.size(); i++) {
            std::string x = v[i];
            std::size_t j = i;
            while (j > 0 && v[j-1] > x) {
                v[j] = v[j - 1];
                j--;
            }
            v[j] = x;
        }
    }

    void record(const std::vector<std::string>& rec) {
        if (inTxn_) 
            pendingLog_.push_back(rec);
        else log_.append(rec);
    }

    bool inTxn_ = false;
    std::vector<std::vector<std::string>> pendingLog_;
    HashTable<std::string> savedTable_;
    HashTable<long long> savedExpiry_;
    HashTable<std::string> table_;
    HashTable<long long> expiry_; // key -> absolute expiry (ms)
    AppendLog log_;
};