// interval.h : interval model, half-open overlap test, CSV parsing with validation
#pragma once
#include <algorithm>
#include <fstream>
#include <istream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Interval {
    std::string id;
    long long s, f, w;  // half-open [s, f), profit w
};

// Touching endpoints do NOT overlap.
inline bool overlaps(const Interval& a, const Interval& b) {
    return a.s < b.f && b.s < a.f;
}

struct CsvError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

namespace detail {
inline std::string trim(const std::string& x) {
    size_t a = x.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = x.find_last_not_of(" \t\r\n");
    return x.substr(a, b - a + 1);
}
inline long long parseInt(const std::string& tok, int row, const char* field) {
    std::string t = trim(tok);
    size_t pos = 0;
    long long v = 0;
    try {
        v = std::stoll(t, &pos);
    } catch (...) {
        throw CsvError("row " + std::to_string(row) + ": invalid " + field + " '" + t + "'");
    }
    if (pos != t.size())
        throw CsvError("row " + std::to_string(row) + ": invalid " + field + " '" + t + "'");
    return v;
}
}  // namespace detail

// Expected header: id,start,end,profit   (row numbers are 1-based file lines)
inline std::vector<Interval> parseCSV(std::istream& in) {
    std::vector<Interval> out;
    std::set<std::string> seen;
    std::string line;
    int row = 0;
    bool headerSeen = false;
    while (std::getline(in, line)) {
        ++row;
        if (detail::trim(line).empty()) continue;
        std::vector<std::string> tok;
        std::stringstream ss(line);
        std::string t;
        while (std::getline(ss, t, ',')) tok.push_back(t);
        if (!line.empty() && line.back() == ',') tok.push_back("");
        if (!headerSeen) {
            if (tok.size() != 4 || detail::trim(tok[0]) != "id" || detail::trim(tok[1]) != "start" ||
                detail::trim(tok[2]) != "end" || detail::trim(tok[3]) != "profit")
                throw CsvError("row " + std::to_string(row) + ": header must be id,start,end,profit");
            headerSeen = true;
            continue;
        }
        if (tok.size() != 4)
            throw CsvError("row " + std::to_string(row) + ": expected 4 columns, got " +
                           std::to_string(tok.size()));
        Interval iv;
        iv.id = detail::trim(tok[0]);
        if (iv.id.empty()) throw CsvError("row " + std::to_string(row) + ": empty id");
        if (!seen.insert(iv.id).second)
            throw CsvError("row " + std::to_string(row) + ": duplicate id '" + iv.id + "'");
        iv.s = detail::parseInt(tok[1], row, "start");
        iv.f = detail::parseInt(tok[2], row, "end");
        iv.w = detail::parseInt(tok[3], row, "profit");
        if (iv.s >= iv.f) throw CsvError("row " + std::to_string(row) + ": start must be < end");
        if (iv.w <= 0) throw CsvError("row " + std::to_string(row) + ": profit must be positive");
        out.push_back(iv);
    }
    if (!headerSeen) throw CsvError("empty file: missing header");
    return out;
}

inline std::vector<Interval> parseCSVFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) throw CsvError("cannot open file '" + path + "'");
    return parseCSV(f);
}
