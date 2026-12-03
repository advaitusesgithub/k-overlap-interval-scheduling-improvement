#include <algorithm>
#include <numeric>
#include "algorithms.h"

// Weighted interval scheduling, k = 1.
// Sort by finish time; p(i) = number of intervals (in sorted order) with finish <= start_i.
// OPT(i) = max(OPT(i-1), w_i + OPT(p(i))).  Time O(n log n), space O(n).
Result dpWeightedInterval(const std::vector<Interval>& v) {
    const int n = (int)v.size();
    std::vector<int> ord(n);
    std::iota(ord.begin(), ord.end(), 0);
    std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return v[a].f < v[b].f; });

    std::vector<long long> fin(n);
    for (int i = 0; i < n; ++i) fin[i] = v[ord[i]].f;

    // Any j with f_j <= s_i < f_i lies strictly before i in sorted order, so a
    // plain upper_bound over the whole array gives p(i).
    std::vector<int> p(n + 1, 0);
    for (int i = 1; i <= n; ++i)
        p[i] = (int)(std::upper_bound(fin.begin(), fin.end(), v[ord[i - 1]].s) - fin.begin());

    std::vector<long long> opt(n + 1, 0);
    for (int i = 1; i <= n; ++i)
        opt[i] = std::max(opt[i - 1], v[ord[i - 1]].w + opt[p[i]]);

    Result r;
    r.profit = opt[n];
    for (int i = n; i > 0;) {
        if (opt[i] == opt[i - 1]) --i;           // interval i not needed
        else { r.selected.push_back(ord[i - 1]); i = p[i]; }
    }
    std::sort(r.selected.begin(), r.selected.end());
    return r;
}
