#include <iostream>
#include <string>

#include "commandHandler.h"
#include "commandParser.h"
#include "store.h"

int main() {
    Store store;
    CommandHandler handler(store);

    std::string line;
    bool exitRequested = false;

    // No banner and no prompt
    while (!exitRequested && std::getline(std::cin, line)) {
        auto reply = handler.execute(tokenize(line), exitRequested);
        if (reply) {
            // std::endl flushes
            std::cout << *reply << std::endl;
        }
    }
    return 0;
}