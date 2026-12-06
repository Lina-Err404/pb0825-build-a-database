// In-memory HashTable backed by an append-only log
// Suports: strings, deletion, expiration (TTL), range queries

#pragma once
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "appendLog.h"
#include "hashTable.h"
#include "value.h"

class Store {
   public:
    // Path is the log file
    explicit Store(const std::string& path = "data.db") : log_(path) {
        log_.openAndReplay([this](const std::vector<std::string>& rec) { replay(rec); });
    }

    // Current wall-clock time (Unix milliseconds)
    static long long nowMs() {
        using namespace std::chrono;
        return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
    }

    /*
    **************   BASIC OPERATIONS  **************
    */

    // Store a value (last write wins)
    void set(const std::string& key, const std::string& value) {
        record({"SET", key, value});
        expiry_.erase(key);
        Value v;
        v.str = value;
        table_.set(key, std::move(v));
    }

    // Return nullptr if key does not exist
    const std::string* get(const std::string& key) {
        purgeIfExpired(key);
        const Value* v = table_.get(key);
        return (v && v->type == ValueType::String ? &v->str : nullptr);
    }

    bool exists(const std::string& key) {
        purgeIfExpired(key);
        return table_.contains(key);
    }

    // Remove a key, return true if existed. Only log real deletion
    bool del(const std::string& key) {
        purgeIfExpired(key);
        if (!table_.contains(key)) return false;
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
        if (!table_.contains(key)) return false;
        record({"EXPIREAT", key, std::to_string(atMs)});
        expiry_.set(key, atMs);
        return true;
    }

    // Seconds left, with -1 = no expiry, and -2 = key missing / expired
    long long ttlSeconds(const std::string& key) {
        purgeIfExpired(key);
        if (!table_.contains(key)) return -2;
        const long long* at = expiry_.get(key);
        if (!at) return -1;
        const long long msLeft = *at - nowMs();
        return (msLeft + 999) / 1000;  // round up (1ms reads as 1s)
    }

    /*
    **************   RANGE QUERIES  **************
    */

    // Return keys in [start, end] (inclusive), sorted
    // An empty start or empty end means "unbounded", so RANGE d ""
    // returns every key from "d" onward
    std::vector<std::string> range(const std::string& start, const std::string& end) {
        std::vector<std::string> keys;
        table_.forEach([&](const std::string& k, const Value&) {
            const bool aboveStart = start.empty() || k >= start;
            const bool belowEnd = end.empty() || k <= end;  // "" = unbounded
            if (aboveStart && belowEnd) keys.push_back(k);
        });
        // Drop expired keys, then sort.
        std::vector<std::string> live;
        for (const auto& k : keys)
            // cppcheck-suppress useStlAlgorithm
            if (exists(k)) live.push_back(k);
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
        for (const auto& rec : pendingLog_) log_.append(rec);
        pendingLog_.clear();
        inTxn_ = false;
    }

    void abortTransaction() {
        table_ = savedTable_;
        expiry_ = savedExpiry_;
        pendingLog_.clear();
        inTxn_ = false;
    }

    /*
    **************   HASHES  **************
    */

    // Return true if the field is new. Set ok=false on a type clash
    bool hset(const std::string& h, const std::string& field, const std::string& value, bool& ok) {
        purgeIfExpired(h);
        const Value* v = table_.get(h);
        if (v && v->type != ValueType::Hash) {
            ok = false;
            return false;
        }
        ok = true;
        record({"HSET", h, field, value});
        return applyHset(h, field, value);
    }

    // nullptr if the hash or field is missing or the key isn't a hash
    const std::string* hget(const std::string& h, const std::string& field) {
        purgeIfExpired(h);
        const Value* v = table_.get(h);
        if (!v || v->type != ValueType::Hash) return nullptr;
        return v->hash.get(field);
    }

    // Alternating field, value entries. Empty if missing
    std::vector<std::string> hgetall(const std::string& h) {
        purgeIfExpired(h);
        std::vector<std::string> out;
        const Value* v = table_.get(h);
        if (!v || v->type != ValueType::Hash) return out;
        v->hash.forEach([&](const std::string& f, const std::string& val) {
            out.push_back(f);
            out.push_back(val);
        });
        return out;
    }

    /*
    **************   LISTS  **************
    */

    // Return the new length. Set ok=false on a type clash
    std::size_t push(const std::string& key, const std::string& value, bool atFront, bool& ok) {
        purgeIfExpired(key);
        const Value* v = table_.get(key);
        if (v && v->type != ValueType::List) {
            ok = false;
            return 0;
        }
        ok = true;
        record({atFront ? "LPUSH" : "RPUSH", key, value});
        return applyPush(key, value, atFront);
    }

    // Elements in [start, stop], inclusive. Negative indexes count from the end
    std::vector<std::string> lrange(const std::string& key, long long start, long long stop) {
        purgeIfExpired(key);
        std::vector<std::string> out;
        const Value* v = table_.get(key);
        if (!v || v->type != ValueType::List) return out;
        const long long n = static_cast<long long>(v->list.size());
        if (start < 0) start += n;
        if (stop < 0) stop += n;
        if (start < 0) start = 0;
        if (stop >= n) stop = n - 1;
        for (long long i = start; i <= stop; ++i) out.push_back(v->list[i]);
        return out;
    }

    // Remove and return the first (atFront) or last element. Return false if key is missing, empty
    // or not a list
    bool pop(const std::string& key, bool atFront, std::string& out) {
        purgeIfExpired(key);
        const Value* v = table_.get(key);
        if (!v || v->type != ValueType::List || v->list.empty()) return false;
        record({atFront ? "LPOP" : "RPOP", key});
        out = applyPop(key, atFront);
        return true;
    }

   private:
    // Apply record read from log to memory only
    void replay(const std::vector<std::string>& rec) {
        if (rec[0] == "SET" && rec.size() == 3) {
            Value v;
            v.str = rec[2];
            table_.set(rec[1], std::move(v));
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
                // Corrupt timestamp: ignore this record, like other bad lines.
            }
        } else if (rec[0] == "HSET" && rec.size() == 4) {
            applyHset(rec[1], rec[2], rec[3]);
        } else if (rec[0] == "LPUSH" && rec.size() == 3) {
            applyPush(rec[1], rec[2], true);
        } else if (rec[0] == "RPUSH" && rec.size() == 3) {
            applyPush(rec[1], rec[2], false);
        } else if ((rec[0] == "LPOP" || rec[0] == "RPOP") && rec.size() == 2) {
            const Value* v = table_.get(rec[1]);
            if (v && v->type == ValueType::List && !v->list.empty())
                applyPop(rec[1], rec[0] == "LPOP");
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
            while (j > 0 && v[j - 1] > x) {
                v[j] = v[j - 1];
                j--;
            }
            v[j] = x;
        }
    }

    // Log the record now or hold it back if a transaction is open
    void record(const std::vector<std::string>& rec) {
        if (inTxn_)
            pendingLog_.push_back(rec);
        else
            log_.append(rec);
    }

    // Memory-only helpers shared by live writes and log replay
    bool applyHset(const std::string& h, const std::string& field, const std::string& value) {
        Value* v = table_.get(h);
        if (!v) {
            Value fresh;
            fresh.type = ValueType::Hash;
            table_.set(h, std::move(fresh));
            v = table_.get(h);
        }
        return v->hash.set(field, value);
    }

    std::size_t applyPush(const std::string& key, const std::string& value, bool atFront) {
        Value* v = table_.get(key);
        if (!v) {
            Value fresh;
            fresh.type = ValueType::List;
            table_.set(key, std::move(fresh));
            v = table_.get(key);
        }
        if (atFront) {
            v->list.insert(v->list.begin(), value);
        } else {
            v->list.push_back(value);
        }
        return v->list.size();
    }

    std::string applyPop(const std::string& key, bool atFront) {
        Value* v = table_.get(key);
        std::string item;
        if (atFront) {
            item = v->list.front();
            v->list.erase(v->list.begin());
        } else {
            item = v->list.back();
            v->list.pop_back();
        }
        if (v->list.empty()) {
            table_.erase(key);
            expiry_.erase(key);
        }
        return item;
    }

    bool inTxn_ = false;
    std::vector<std::vector<std::string>> pendingLog_;
    HashTable<Value> savedTable_;
    HashTable<long long> savedExpiry_;
    HashTable<Value> table_;
    HashTable<long long> expiry_;  // key -> absolute expiry (ms)
    AppendLog log_;
};