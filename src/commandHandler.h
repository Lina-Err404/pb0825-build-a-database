// commandHandler.h
// Execute parsed commands against the store and produces reply text

#pragma once

#include <optional>
#include <string>
#include <vector>

#include "store.h"

class CommandHandler {
public: 
    explicit CommandHandler(Store& store) : store_(store) {}

    /* Runs one command. Returns he text to print, or std:nullopt if
     *  nothing should be printed (a blank line or EXIT). 
     * Sets exitRequested to true when the program should stop
    */ 
    std::optional<std::string> execute(const std::vector<std::string>& args,
                                       bool& exitRequested);

private:
    Store& store_;
    /* Transaction state. While inTransaction_ is true, write commands are
    *  buffered in pending_ instead of being applied. COMMIT runs, ABORT discards
    */
    bool inTransaction_ = false;
    std::vector<std::vector<std::string>> pending_;  // buffered write commands
};