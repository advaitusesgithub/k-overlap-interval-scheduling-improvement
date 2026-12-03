#include <algorithm>
#include <utility>
#include "algorithms.h"

long long totalProfit(const std::vector<Interval>& v, const std::vector<int>& subset) {
    long long p = 0;
    for (int i : subset) p += v[i].w;
    return p;
}

int maxConcurrency(const std::vector<Interval>& v, const std::vector<int>& subset) {
    // events: (time, delta). At equal times, -1 (end) sorts before +1 (start):
    // correct for half-open intervals [s, f).
    std::vector<std::pair<long long, int>> ev;
    ev.reserve(subset.size() * 2);
    for (int i : subset) {
        ev.emplace_back(v[i].s, +1);
        ev.emplace_back(v[i].f, -1);
    }
    std::sort(ev.begin(), ev.end());
    int cur = 0, best = 0;
    for (auto& e : ev) {
        cur += e.second;
        best = std::max(best, cur);
    }
    return best;
}

int maxConcurrencyAll(const std::vector<Interval>& v) {
    std::vector<int> all(v.size());
    for (size_t i = 0; i < v.size(); ++i) all[i] = (int)i;
    return maxConcurrency(v, all);
}

bool isFeasibleK(const std::vector<Interval>& v, const std::vector<int>& subset, int k) {
    return maxConcurrency(v, subset) <= k;
}
