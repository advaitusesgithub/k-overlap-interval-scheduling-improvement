#include <algorithm>
#include <functional>
#include <numeric>
#include "algorithms.h"

namespace {

// Would adding candidate c keep concurrency <= k? Concurrency inside c's span is
// maximised at c.s or at the start of some selected interval lying inside [c.s, c.f).
bool canAdd(const std::vector<Interval>& v, const std::vector<int>& sel, int c, int k) {
    std::vector<long long> pts{v[c].s};
    for (int j : sel)
        if (v[j].s > v[c].s && v[j].s < v[c].f) pts.push_back(v[j].s);
    for (long long t : pts) {
        int cnt = 1;  // the candidate itself
        for (int j : sel)
            if (v[j].s <= t && t < v[j].f) ++cnt;
        if (cnt > k) return false;
    }
    return true;
}

Result run(const std::vector<Interval>& v, int k, std::function<bool(int, int)> before) {
    std::vector<int> order(v.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), before);
    Result r;
    for (int c : order)
        if (canAdd(v, r.selected, c, k)) r.selected.push_back(c);
    std::sort(r.selected.begin(), r.selected.end());
    r.profit = totalProfit(v, r.selected);
    return r;
}

}  // namespace

Result greedyEarliestFinish(const std::vector<Interval>& v, int k) {
    return run(v, k, [&](int a, int b) {
        if (v[a].f != v[b].f) return v[a].f < v[b].f;
        return v[a].s < v[b].s;
    });
}

Result greedyHighestProfit(const std::vector<Interval>& v, int k) {
    return run(v, k, [&](int a, int b) { return v[a].w > v[b].w; });
}

Result greedyProfitPerDuration(const std::vector<Interval>& v, int k) {
    // w_a/d_a > w_b/d_b  <=>  w_a*d_b > w_b*d_a  (cross-multiply in 128-bit, no division)
    return run(v, k, [&](int a, int b) {
        __int128 lhs = (__int128)v[a].w * (v[b].f - v[b].s);
        __int128 rhs = (__int128)v[b].w * (v[a].f - v[a].s);
        return lhs > rhs;
    });
}
