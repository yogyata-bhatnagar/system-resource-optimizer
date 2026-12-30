#pragma once
#include <string>
#include <vector>

#include "core/types.h"

namespace sro {

// Parses integers separated by commas / spaces / semicolons / newlines.
// Returns false (and leaves 'out' untouched) if any other character appears.
bool parseIntList(const std::string& text, std::vector<int>& out);
std::string joinInts(const std::vector<int>& v, const std::string& sep = ", ");

// CSV with header "pid,arrival,burst,priority".
bool saveProcessesCsv(const std::string& path, const std::vector<Process>& ps);
bool loadProcessesCsv(const std::string& path, std::vector<Process>& out, std::string& error);

// Plain text file containing a list of integers (page references, disk requests, ...).
bool loadIntListFile(const std::string& path, std::vector<int>& out, std::string& error);

// Appends one row to the simulation-history CSV (writes the header if the file is new).
bool appendHistory(const std::string& path, const std::vector<std::string>& fields);

}  // namespace sro
