#include <algorithm>
#include <utility>
#include "algorithms.h"

long long totalProfit(const std::vector<Interval>& v, const std::vector<int>& subset) {
    long long p = 0;
    for (int i : subset) p += v[i].w;
    return p;
}

int maxConcurrency(const std::vector<Interval>& v, const std::vector<int>& subset, long long* ops) {
    // events: (time, delta). At equal times, -1 (end) sorts before +1 (start):
    // correct for half-open intervals [s, f).
    std::vector<std::pair<long long, int>> ev;
    ev.reserve(subset.size() * 2);
    for (int i : subset) {
        ev.emplace_back(v[i].s, +1);
        ev.emplace_back(v[i].f, -1);
    }
    long long cmp = 0;
    std::sort(ev.begin(), ev.end(), [&cmp](const std::pair<long long, int>& a, const std::pair<long long, int>& b) {
        ++cmp;
        return a < b;
    });
    int cur = 0, best = 0;
    for (auto& e : ev) {
        cur += e.second;
        best = std::max(best, cur);
    }
    if (ops) *ops = cmp + (long long)ev.size();
    return best;
}

int maxConcurrencyAll(const std::vector<Interval>& v, long long* ops) {
    std::vector<int> all(v.size());
    for (size_t i = 0; i < v.size(); ++i) all[i] = (int)i;
    return maxConcurrency(v, all, ops);
}

int maxConcurrencyPairwise(const std::vector<Interval>& v, long long* ops) {
    long long cnt = 0;
    int best = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        int c = 0;
        for (size_t j = 0; j < v.size(); ++j) {
            ++cnt;
            if (v[j].s <= v[i].s && v[i].s < v[j].f) ++c;
        }
        best = std::max(best, c);
    }
    if (ops) *ops = cnt;
    return best;
}

bool isFeasibleK(const std::vector<Interval>& v, const std::vector<int>& subset, int k) {
    return maxConcurrency(v, subset) <= k;
}
