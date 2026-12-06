// commandHandler.cpp

#include "commandHandler.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace {
const char* const kOk = "OK";
const char* const kNil = "";  // reply to GET for a missing key

std::string upper(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return s;
}

std::string makeWrongArgCountError(const std::string& cmd) {
    return "ERROR wrong number of arguments for " + cmd;
}

// Parse whole string as a signed 64-bit integer
// Return false for empty strings, trailing junk, or overflow
bool parseInteger(const std::string& text, long long& out) {
    if (text.empty()) return false;
    try {
        std::size_t used = 0;
        out = std::stoll(text, &used);
        return used == text.size();
    } catch (...) {
        return false;  // if not numb or out of range >>> caller report it
    }
}

}  // namespace

std::optional<std::string> CommandHandler::execute(const std::vector<std::string>& args,
                                                   bool& exitRequested) {
    if (args.empty()) return std::nullopt;  // blank line

    const std::string cmd = upper(args[0]);
    if (cmd == "BEGIN") {
        if (inTransaction_) return "ERROR already in transaction";
        inTransaction_ = true;
        store_.beginTransaction();
        return std::string(kOk);
    }

    if (cmd == "ABORT") {
        if (!inTransaction_) return "ERROR no transaction";
        inTransaction_ = false;
        store_.abortTransaction();
        return std::string(kOk);
    }

    if (cmd == "COMMIT") {
        if (!inTransaction_) return "ERROR no transaction";
        inTransaction_ = false;
        store_.commitTransaction();
        return std::string(kOk);
    }

    if (cmd == "SET") {
        if (args.size() < 3) return makeWrongArgCountError(cmd);
        std::string value = args[2];
        for (std::size_t i = 3; i < args.size(); i++) value += " " + args[i];
        store_.set(args[1], value);
        return std::string(kOk);
    }

    if (cmd == "GET") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        const std::string* value = store_.get(args[1]);
        return value ? *value : std::string(kNil);
    }

    if (cmd == "EXIT") {
        exitRequested = true;
        return std::nullopt;
    }

    if (cmd == "DEL") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        return std::string(store_.del(args[1]) ? "1" : "0");
    }

    if (cmd == "EXISTS") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        return std::string(store_.exists(args[1]) ? "1" : "0");
    }

    if (cmd == "MSET") {
        // need at least one pair, and args must come in pairs
        if (args.size() < 3 || args.size() % 2 == 0) return makeWrongArgCountError(cmd);
        for (std::size_t i = 1; i + 1 < args.size(); i += 2) {
            store_.set(args[i], args[i + 1]);
        }
        return std::string(kOk);
    }

    if (cmd == "MGET") {
        if (args.size() < 2) return makeWrongArgCountError(cmd);
        // one line per key, in order. a missing key gives an empty line
        std::string reply;
        for (std::size_t i = 1; i < args.size(); i++) {
            if (i > 1) reply += '\n';
            const std::string* value = store_.get(args[i]);
            if (value) reply += *value;
        }
        return reply;
    }

    if (cmd == "INCR" || cmd == "DECR") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        long long current = 0;  // missing key == 0
        if (const std::string* existing = store_.get(args[1])) {
            if (!parseInteger(*existing, current)) {
                return "ERROR value is not an integer";
            }
        }
        current += (cmd == "INCR") ? 1 : -1;
        const std::string result = std::to_string(current);
        store_.set(args[1], result);
        return result;
    }

    if (cmd == "FLUSHDB") {
        if (args.size() != 1) return makeWrongArgCountError(cmd);
        store_.flush();
        return std::string(kOk);
    }

    if (cmd == "EXPIRE") {
        if (args.size() != 3) return makeWrongArgCountError(cmd);
        long long seconds = 0;
        if (!parseInteger(args[2], seconds)) return "ERROR value is not an integer";
        return std::string(store_.expireAt(args[1], Store::nowMs() + seconds * 1000) ? "1" : "0");
    }

    if (cmd == "TTL") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        return std::to_string(store_.ttlSeconds(args[1]));
    }

    if (cmd == "RANGE") {
        if (args.size() != 3) return makeWrongArgCountError(cmd);
        std::string reply;
        for (const auto& k : store_.range(args[1], args[2])) reply += k + "\n";
        return reply + "END";
    }

    if (cmd == "HSET") {
        if (args.size() != 4) return makeWrongArgCountError(cmd);
        bool ok = true;
        const bool isNew = store_.hset(args[1], args[2], args[3], ok);
        if (!ok) return "ERROR wrong type";
        return std::string(isNew ? "1" : "0");
    }

    if (cmd == "HGET") {
        if (args.size() != 3) return makeWrongArgCountError(cmd);
        const std::string* v = store_.hget(args[1], args[2]);
        return v ? *v : std::string(kNil);
    }

    if (cmd == "HGETALL") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        std::string reply;
        for (const auto& item : store_.hgetall(args[1])) reply += item + "\n";
        return reply + "END";
    }

    if (cmd == "LPUSH" || cmd == "RPUSH") {
        if (args.size() != 3) return makeWrongArgCountError(cmd);
        bool ok = true;
        const std::size_t len = store_.push(args[1], args[2], cmd == "LPUSH", ok);
        if (!ok) return "ERROR wrong type";
        return std::to_string(len);
    }

    if (cmd == "LRANGE") {
        if (args.size() != 4) return makeWrongArgCountError(cmd);
        long long start = 0, stop = 0;
        if (!parseInteger(args[2], start) || !parseInteger(args[3], stop))
            return "ERROR value is not an integer";
        std::string reply;
        for (const auto& item : store_.lrange(args[1], start, stop)) reply += item + "\n";
        return reply + "END";
    }

    if (cmd == "LPOP" || cmd == "RPOP") {
        if (args.size() != 2) return makeWrongArgCountError(cmd);
        std::string item;
        if (!store_.pop(args[1], cmd == "LPOP", item)) return std::string(kNil);
        return item;
    }

    return "ERROR unknown command " + args[0];
}