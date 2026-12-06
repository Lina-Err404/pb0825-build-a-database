// commandHandler.cpp

#include "commandHandler.h"

#include <cctype>

namespace {
const char* const kOk = "OK";
const char* const kNil = "(nil)"; // reply to GET for a missing key

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}

std::string wrongArgs(const std::string& cmd) {
    return "ERROR wrong number of argments for " + cmd;
}
}

std::optional<std::string> CommandHandler::execute(
    const std::vector<std::string>& args, bool& exitRequested) {
    if (args.empty()) return std::nullopt; // blank line

    const std::string cmd = upper(args[0]);

    if (cmd == "SET") {
        if (args.size() < 3) return wrongArgs(cmd);
        std::string value = args[2];
        for (std::size_t i = 3; i < args.size(); i++)
            value += " " + args[i];
        store_.set(args[1], value);
        return std::string(kOk);
    }

    if (cmd == "GET") {
        if (args.size() != 2)
            return wrongArgs(cmd);
        const std::string* value = store_.get(args[1]);
        return value ? *value : std::string(kNil);
    }

    if (cmd == "EXIT") {
        exitRequested = true;
        return std::nullopt;
    }

    return "ERROR unknown command " + args[0];
    }