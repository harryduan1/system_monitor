#pragma once
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <fcntl.h>
#include <unistd.h>
#include <cstdlib>
#include <cstring>
#include <cerrno>

bool read_file_value(const char* path, long& out); // Reads a long value from a file