// generator.h : reproducible random instance generator (no std::distribution: identical on every compiler)
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>
#include "interval.h"

struct SplitMix64 {
    uint64_t x;
    explicit SplitMix64(uint64_t seed) : x(seed) {}
    uint64_t next() {
        uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    long long range(long long lo, long long hi) {  // inclusive
        return lo + (long long)(next() % (uint64_t)(hi - lo + 1));
    }
};

struct GenParams {
    int n = 10;
    long long horizon = 30;  // starts are uniform in [0, horizon)
    long long maxLen = 10;   // lengths are uniform in [1, maxLen]
    long long maxW = 100;    // profits are uniform in [1, maxW]
    uint64_t seed = 1;
};

inline std::vector<Interval> generate(const GenParams& p) {
    SplitMix64 rng(p.seed);
    std::vector<Interval> v;
    v.reserve(p.n);
    for (int i = 0; i < p.n; ++i) {
        long long s = rng.range(0, p.horizon - 1);
        long long len = rng.range(1, p.maxLen);
        long long w = rng.range(1, p.maxW);
        v.push_back({"I" + std::to_string(i), s, s + len, w});
    }
    return v;
}

// Horizon giving a target average concurrency ("density") ~= n * meanLen / horizon.
inline long long horizonForDensity(int n, double density, long long maxLen) {
    double meanLen = (1.0 + (double)maxLen) / 2.0;
    long long h = std::llround((double)n * meanLen / density);
    return std::max(h, maxLen + 1);
}

inline void writeCSV(std::ostream& out, const std::vector<Interval>& v) {
    out << "id,start,end,profit\n";
    for (auto& iv : v) out << iv.id << "," << iv.s << "," << iv.f << "," << iv.w << "\n";
}
