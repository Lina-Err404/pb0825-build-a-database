// appendLog.cpp

#include "appendLog.h"

#include <fstream>
#include <unistd.h>

namespace {

/* Encodes fields as: TYPE <len>:<bytes> <len>:<bytes> ...
*  Arguments are length-prefixed so they can safely contain spaces
*  and quotes. 
*/
std::string encode(const std::vector<std::string>& fields) {
    std::string line = fields.at(0);
    for (std::size_t i = 1; i < fields.size(); i++) {
        line += ' ';
        line += std::to_string(fields[i].size());
        line += ':';
        line += fields[i];
    }
    return line;
}

// Reverse encode(). Return false if the line is malformed or truncated
bool decode(const std::string& line, std::vector<std::string>& fields) {
    fields.clear();
    std::size_t pos = line.find(' ');
    fields.push_back(line.substr(0, pos));
    while (pos != std::string::npos && pos < line.size()) {
        pos++; // skip space
        const std::size_t colon = line.find(':', pos);
        if (colon == std::string::npos)
            return false;
        std::size_t len = 0;
        try {
            len = std::stoul(line.substr(pos, colon - pos));
        } catch (...) {
            return false;
        }
        if (colon + 1 + len > line.size())
            return false;
        fields.push_back(line.substr(colon + 1, len));
        pos = colon + 1 + len;
    }
    return true;
}
}

AppendLog::~AppendLog() {
    if (file_) std::fclose(file_);
}

void AppendLog::openAndReplay(
    const std::function<void(const std::vector<std::string>&)>& onRecord) {
    {
        std::ifstream in(path_);
        std::string line;
        std::vector<std::string> fields;
        while (std::getline(in, line)) {
            // skip malformed lines
            if (!line.empty() && decode(line, fields)) onRecord(fields);
        }
    } 
    file_ = std::fopen(path_.c_str(), "a");
}

void AppendLog::append(const std::vector<std::string>& fields) {
    if (!file_)
        return;
    const std::string line = encode(fields) + "\n";
    std::fwrite(line.data(), 1, line.size(), file_);
    std::fflush(file_); //push to OS
    ::fsync(::fileno(file_)); // push to disk
}