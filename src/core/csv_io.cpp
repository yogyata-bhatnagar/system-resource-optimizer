#include "core/csv_io.h"

#include <cctype>
#include <fstream>
#include <sstream>

namespace sro {

bool parseIntList(const std::string& text, std::vector<int>& out) {
    std::vector<int> tmp;
    size_t i = 0;
    while (i < text.size()) {
        char c = text[i];
        if (std::isspace(static_cast<unsigned char>(c)) || c == ',' || c == ';') { ++i; continue; }
        if (std::isdigit(static_cast<unsigned char>(c)) ||
            (c == '-' && i + 1 < text.size() && std::isdigit(static_cast<unsigned char>(text[i + 1])))) {
            size_t j = i + 1;
            while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) ++j;
            try { tmp.push_back(std::stoi(text.substr(i, j - i))); }
            catch (...) { return false; }
            i = j;
            continue;
        }
        return false;
    }
    out = std::move(tmp);
    return true;
}

std::string joinInts(const std::vector<int>& v, const std::string& sep) {
    std::string s;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) s += sep;
        s += std::to_string(v[i]);
    }
    return s;
}

bool saveProcessesCsv(const std::string& path, const std::vector<Process>& ps) {
    std::ofstream f(path);
    if (!f) return false;
    f << "pid,arrival,burst,priority\n";
    for (const auto& p : ps) f << p.pid << ',' << p.arrival << ',' << p.burst << ',' << p.priority << '\n';
    return static_cast<bool>(f);
}

bool loadProcessesCsv(const std::string& path, std::vector<Process>& out, std::string& error) {
    std::ifstream f(path);
    if (!f) { error = "Cannot open file: " + path; return false; }
    std::vector<Process> tmp;
    std::string line;
    int lineNo = 0;
    while (std::getline(f, line)) {
        ++lineNo;
        std::string trimmed;
        for (char c : line) if (c != '\r') trimmed += c;
        bool blank = true;
        for (char c : trimmed) if (!std::isspace(static_cast<unsigned char>(c))) blank = false;
        if (blank) continue;
        std::vector<std::string> cells;
        std::stringstream ss(trimmed);
        std::string cell;
        while (std::getline(ss, cell, ',')) cells.push_back(cell);
        // Header row: first cell is not a number.
        if (cells.empty()) continue;
        std::vector<int> nums;
        bool allNums = true;
        for (const auto& cl : cells) {
            std::vector<int> one;
            if (!parseIntList(cl, one) || one.size() != 1) { allNums = false; break; }
            nums.push_back(one[0]);
        }
        if (!allNums) {
            if (lineNo == 1) continue;  // header
            error = "Line " + std::to_string(lineNo) + ": expected numbers";
            return false;
        }
        if (nums.size() < 3) {
            error = "Line " + std::to_string(lineNo) + ": need pid,arrival,burst[,priority]";
            return false;
        }
        Process p;
        p.pid = nums[0];
        p.arrival = nums[1];
        p.burst = nums[2];
        p.priority = nums.size() > 3 ? nums[3] : 1;
        if (p.burst < 1 || p.arrival < 0) {
            error = "Line " + std::to_string(lineNo) + ": burst must be >= 1 and arrival >= 0";
            return false;
        }
        tmp.push_back(p);
    }
    if (tmp.empty()) { error = "No processes found in file"; return false; }
    out = std::move(tmp);
    return true;
}

bool loadIntListFile(const std::string& path, std::vector<int>& out, std::string& error) {
    std::ifstream f(path);
    if (!f) { error = "Cannot open file: " + path; return false; }
    std::stringstream ss;
    ss << f.rdbuf();
    std::vector<int> tmp;
    if (!parseIntList(ss.str(), tmp) || tmp.empty()) {
        error = "File must contain integers separated by spaces, commas or newlines";
        return false;
    }
    out = std::move(tmp);
    return true;
}

bool appendHistory(const std::string& path, const std::vector<std::string>& fields) {
    bool needHeader = true;
    {
        std::ifstream probe(path);
        if (probe && probe.peek() != std::ifstream::traits_type::eof()) needHeader = false;
    }
    std::ofstream f(path, std::ios::app);
    if (!f) return false;
    auto writeRow = [&](const std::vector<std::string>& row) {
        for (size_t i = 0; i < row.size(); ++i) {
            if (i) f << ',';
            std::string esc;
            for (char c : row[i]) { if (c == '"') esc += "\"\""; else esc += c; }
            f << '"' << esc << '"';
        }
        f << '\n';
    };
    if (needHeader) writeRow({"timestamp", "workload", "module", "algorithm", "results"});
    writeRow(fields);
    return static_cast<bool>(f);
}

}  // namespace sro
