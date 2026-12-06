#include <cassert>
#include <cstdio>
#include <iostream>

#include "commandHandler.h"
#include "commandParser.h"

static const char* kTestDb = "build/test_handler.db";

// Helper: run one line and return the reply (empty quotes if there's none)

static std::string run(CommandHandler& h, const std::string& line, bool* exit = nullptr) {
    bool e = false;
    auto reply = h.execute(tokenize(line), e);
    if (exit) *exit = e;
    return reply ? *reply : "";
}

static void testSetGet() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    assert(run(h, "SET a 1") == "OK");
    assert(run(h, "GET a") == "1");
}

static void testOverwrite() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a 1");
    run(h, "SET a 2");
    assert(run(h, "GET a") == "2");
}

static void testMissingKey() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    assert(run(h, "GET nope") == "");
}

static void testCaseInsensitiveCommand() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "set a 1");
    assert(run(h, "get a") == "1");
}

static void testValueWithSpaces() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a hello world");
    assert(run(h, "GET a") == "hello world");
}

static void testExitAndErrors() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    bool exited = false;
    run(h, "EXIT", &exited);
    assert(exited);
    assert(run(h, "BOGUS").rfind("ERROR", 0) == 0);  // start with ERROR
    assert(run(h, "GET").rfind("ERROR", 0) == 0);    // missing argument
    assert(run(h, "") == "");
}

static void testDelAndExists() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a 1");
    assert(run(h, "EXISTS a") == "1");
    assert(run(h, "DEL a") == "1");
    assert(run(h, "DEL a") == "0");
    assert(run(h, "EXISTS a") == "0");
}

static void testMsetMget() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    assert(run(h, "MSET a 1 b 2") == "OK");
    assert(run(h, "MGET a b") == "1\n2");
    assert(run(h, "MGET a zzz b") == "1\n\n2");           // missing key -> empty line
    assert(run(h, "MSET a 1 b").rfind("ERROR", 0) == 0);  // odd argument count
}

static void testIncrDecr() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    assert(run(h, "INCR n") == "1");  // missing key starts at 0
    assert(run(h, "INCR n") == "2");
    assert(run(h, "DECR n") == "1");
    run(h, "SET word hello");
    assert(run(h, "INCR word").rfind("ERROR", 0) == 0);
}

static void testFlushDb() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a 1");
    assert(run(h, "FLUSHDB") == "OK");
    assert(run(h, "GET A") == "");
}

static void testRange() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "MSET d 4 a 1 c 3 b 2 e 5");
    assert(run(h, "RANGE b d") == "b\nc\nd\nEND");
    assert(run(h, "RANGE x z") == "END");
    assert(run(h, "RANGE d \"\"") == "d\ne\nEND");  // empty end = unbounded
}

static void testExpireAndTtl() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a 1");
    assert(run(h, "TTL a") == "-1");
    assert(run(h, "EXPIRE a 100") == "1");
    long long t = std::stoll(run(h, "TTL a"));
    assert(t > 95 && t <= 100);
    assert(run(h, "EXPIRE nope 10") == "0");
    assert(run(h, "TTL nope") == "-2");
    run(h, "EXPIRE a 0");  // already expired
    assert(run(h, "GET a") == "");
    assert(run(h, "TTL a") == "-2");
}

static void testTransactions() {
    std::remove(kTestDb);
    Store s(kTestDb);
    CommandHandler h(s);
    run(h, "SET a 1");
    run(h, "BEGIN");
    run(h, "SET a 2");
    run(h, "ABORT");
    assert(run(h, "GET a") == "1");

    run(h, "BEGIN");
    run(h, "SET a 3");
    run(h, "COMMIT");
    assert(run(h, "GET a") == "3");

    run(h, "BEGIN");
    run(h, "SET a 5");  // sees its own write
    assert(run(h, "GET a") == "5");
    run(h, "DEL a");
    assert(run(h, "EXISTS a") == "0");
    run(h, "ABORT");
    assert(run(h, "GET a") == "3");  // back to the committed value
}

int main() {
    testSetGet();
    testOverwrite();
    testMissingKey();
    testCaseInsensitiveCommand();
    testValueWithSpaces();
    testExitAndErrors();
    testDelAndExists();
    testMsetMget();
    testIncrDecr();
    testFlushDb();
    testRange();
    testExpireAndTtl();
    testTransactions();
    std::cout << "All handler tests passed\n";
    return 0;
}