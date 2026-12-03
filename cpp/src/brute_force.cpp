#include <stdexcept>
#include "algorithms.h"

Result bruteForce(const std::vector<Interval>& v, int k) {
    const int n = (int)v.size();
    if (n > 25) throw std::invalid_argument("brute force limited to n <= 25");
    Result best;
    std::vector<int> subset;
    for (unsigned long long mask = 0; mask < (1ULL << n); ++mask) {
        subset.clear();
        long long p = 0;
        for (int i = 0; i < n; ++i)
            if (mask >> i & 1) { subset.push_back(i); p += v[i].w; }
        ++best.nodes;
        if (p <= best.profit) continue;  // cannot improve; skip the feasibility check
        if (isFeasibleK(v, subset, k)) { best.profit = p; best.selected = subset; }
    }
    return best;
}
