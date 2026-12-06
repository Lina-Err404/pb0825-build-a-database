#include <cassert>
#include <iostream>

#include "commandParser.h"

static void testBasicSplit() {
    auto t = tokenize("SET a 1");
    assert(t.size() == 3 && t[0] == "SET" && t[1] == "a" && t[2] == "1");
}

static void testExtraWhitespaceAndCR() {
    auto t = tokenize("  GET  key  \r");
    assert(t.size() == 2 && t[0] == "GET" && t[1] == "key");
}

static void testQuotes() {
    auto t = tokenize("SET name \"John Doe\"");
    assert(t.size() == 3 && t[2] == "John Doe");
}

static void testEmptyQuotedValue() {
    auto t = tokenize("SET k \"\"");
    assert(t.size() == 3 && t[2].empty());
}

static void testBlankLine() {
    assert(tokenize("").empty());
    assert(tokenize("   ").empty());
}

int main() {
    testBasicSplit();
    testExtraWhitespaceAndCR();
    testQuotes();
    testEmptyQuotedValue();
    testBlankLine();
    std::cout << "All parser tests passed\n";
    return 0;
}
