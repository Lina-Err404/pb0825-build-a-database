// commandParser.cpp

#include "commandParser.h"

#include <cctype>

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;
    bool haveToken = false;  // true when there are char or quotes for this token

    for (char c : line) {
        if (c == '"') {
            inQuotes = !inQuotes;
            haveToken = true;
        } else if (!inQuotes && std::isspace(static_cast<unsigned char>(c))) {
            if (haveToken) {
                tokens.push_back(current);
                current.clear();
                haveToken = false;
            }
        } else {
            current += c;
            haveToken = true;
        }
    }
    if (haveToken) {
        tokens.push_back(current);
    }
    return tokens;
}
