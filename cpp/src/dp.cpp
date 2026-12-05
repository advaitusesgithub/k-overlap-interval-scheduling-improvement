#include <algorithm>
#include <functional>
#include <numeric>
#include <stdexcept>
#include "algorithms.h"

// Weighted interval scheduling, k = 1.
// Sort by finish time; p(i) = number of intervals (in sorted order) with finish <= start_i.
// OPT(i) = max(OPT(i-1), w_i + OPT(p(i))).  Time O(n log n), space O(n).
Result dpWeightedInterval(const std::vector<Interval>& v) {
    const int n = (int)v.size();
    long long ops = 0;
    std::vector<int> ord(n);
    std::iota(ord.begin(), ord.end(), 0);
    std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { ++ops; return v[a].f < v[b].f; });

    std::vector<long long> fin(n);
    for (int i = 0; i < n; ++i) fin[i] = v[ord[i]].f;

    // Any j with f_j <= s_i < f_i lies strictly before i in sorted order, so a binary search over
    // the whole array gives p(i). Each probe is one counted operation.
    std::vector<int> p(n + 1, 0);
    for (int i = 1; i <= n; ++i) {
        const long long s = v[ord[i - 1]].s;
        int lo = 0, hi = n;
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            ++ops;
            if (fin[mid] <= s) lo = mid + 1; else hi = mid;
        }
        p[i] = lo;
    }

    std::vector<long long> opt(n + 1, 0);
    for (int i = 1; i <= n; ++i) {
        ++ops;  // one evaluation of the recurrence
        opt[i] = std::max(opt[i - 1], v[ord[i - 1]].w + opt[p[i]]);
    }

    Result r;
    r.profit = opt[n];
    r.ops = ops;
    for (int i = n; i > 0;) {
        if (opt[i] == opt[i - 1]) --i;           // interval i not needed
        else { r.selected.push_back(ord[i - 1]); i = p[i]; }
    }
    std::sort(r.selected.begin(), r.selected.end());
    return r;
}

// The same recurrence by plain recursion, no memo table: T(i) = max(T(i-1), w_i + T(p(i))).
// The call count satisfies C(i) = 1 + C(i-1) + C(p(i)), which is exponential when p(i) = i-2.
Result dpNaiveRecursive(const std::vector<Interval>& v, long long callLimit) {
    const int n = (int)v.size();
    if (n > 5000) throw std::invalid_argument("naive recursion limited to n <= 5000 (recursion depth)");
    std::vector<int> ord(n);
    std::iota(ord.begin(), ord.end(), 0);
    std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return v[a].f < v[b].f; });
    std::vector<long long> fin(n);
    for (int i = 0; i < n; ++i) fin[i] = v[ord[i]].f;
    std::vector<int> p(n + 1, 0);
    for (int i = 1; i <= n; ++i)
        p[i] = (int)(std::upper_bound(fin.begin(), fin.end(), v[ord[i - 1]].s) - fin.begin());

    long long calls = 0;
    bool aborted = false;
    std::function<long long(int)> T = [&](int i) -> long long {
        if (aborted) return 0;
        ++calls;
        if (callLimit > 0 && calls > callLimit) { aborted = true; return 0; }
        if (i == 0) return 0;
        long long skip = T(i - 1);
        long long take = v[ord[i - 1]].w + T(p[i]);
        return std::max(skip, take);
    };
    Result r;
    r.profit = T(n);
    r.ops = r.nodes = calls;
    r.completed = !aborted;
    return r;
}
