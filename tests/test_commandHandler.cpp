#include <cassert>
#include <iostream>

#include "commandHandler.h"
#include "commandParser.h"

// Helper: run one line and return the reply (empty quotes if there's none)

static std::string run(CommandHandler& h, const std::string& line, bool* exit = nullptr) {
    bool e = false;
    auto reply = h.execute(tokenize(line), e);
    if (exit) *exit = e;
    return reply ? *reply : "";
}

static void testSetGet() {
    Store s;
    CommandHandler h(s);
    assert(run(h, "SET a 1") == "OK");
    assert(run(h, "GET a") == "1");
}

static void testOverwrite() {
    Store s;
    CommandHandler h(s);
    run(h, "SET a 1");
    run(h, "SET a 2");
    assert(run(h, "GET a") == "2");
}

static void testMissingKey() {
    Store s;
    CommandHandler h(s);
    assert(run(h, "GET nope") == "(nil)");
}

static void testCaseInsensitiveCommand() {
    Store s;
    CommandHandler h(s);
    run(h, "set a 1");
    assert(run(h, "get a") == "1");
}

static void testValueWithSpaces() {
    Store s;
    CommandHandler h(s);
    run(h, "SET a hello world");
    assert(run(h, "GET a") == "hello world");
}

static void testExitAndErrors() {
    Store s;
    CommandHandler h(s);
    bool exited = false;
    run(h, "EXIT", &exited);
    assert(exited);
    assert(run(h, "BOGUS").rfind("ERROR", 0) == 0); // start with ERROR
    assert(run(h, "GET").rfind("ERROR", 0) == 0); // missing argument
    assert(run(h, "") == "");
}

int main() {
    testSetGet();
    testOverwrite();
    testMissingKey();
    testCaseInsensitiveCommand();
    testValueWithSpaces();
    testExitAndErrors();
    std::cout << "All handler tests passed\n";
    return 0;
}