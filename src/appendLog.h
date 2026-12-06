// appendLog.h
// Append-only log file

#pragma once

#include <cstdio>
#include <functional>
#include <string>
#include <vector>

class AppendLog {
public: 
    explicit AppendLog(const std::string& path) : path_(path) {}
    ~AppendLog();

    AppendLog(const AppendLog&) = delete;
    AppendLog& operator=(const AppendLog&) = delete;

    /* Read the existing log (if any), and call onRecord(fields)  
    *  for each record, where fields[0] is the recrd type ("SET")
    *  followed by its arguments. Then open the file for appending.
    *  Call once at the start up.    
    */

    void openAndReplay(
        const std::function<void(const std::vector<std::string>&)>& onRecord);
    
    // Append one record and flushes it to disk before returning
    void append(const std::vector<std::string>& fields);

private:
    std::string path_;
    std::FILE* file_ = nullptr;
};
