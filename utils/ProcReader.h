#pragma once
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>

inline bool read_file(const char* path, std::string& out) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) return false;

    std::ostringstream ss;
    ss << ifs.rdbuf();
    out = ss.str();
    return true;
}
