#include <algorithm>
#include <numeric>
#include <set>
#include <utility>
#include "problem_b.h"

// Sweep by start time. `active` holds earlier-starting intervals that have not finished,
// keyed by finish time. Every active interval j satisfies s_j <= s_i < f_j, so it overlaps
// i: each edge is produced exactly once and no non-overlapping pair is ever examined.
// Time O(n log n + m).
Graph buildConflictGraph(const std::vector<Interval>& v) {
    const int n = (int)v.size();
    Graph g(n);
    std::vector<int> ord(n);
    std::iota(ord.begin(), ord.end(), 0);
    std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return v[a].s < v[b].s; });
    std::set<std::pair<long long, int>> active;
    for (int i : ord) {
        while (!active.empty() && active.begin()->first <= v[i].s) active.erase(active.begin());
        for (auto& pr : active) {
            g[i].push_back(pr.second);
            g[pr.second].push_back(i);
        }
        active.insert({v[i].f, i});
    }
    for (auto& adj : g) std::sort(adj.begin(), adj.end());
    return g;
}

Graph buildConflictGraphNaive(const std::vector<Interval>& v) {
    const int n = (int)v.size();
    Graph g(n);
    for (int i = 0; i < n; ++i)
        for (int j = i + 1; j < n; ++j)
            if (overlaps(v[i], v[j])) { g[i].push_back(j); g[j].push_back(i); }
    for (auto& adj : g) std::sort(adj.begin(), adj.end());
    return g;
}

long long countEdges(const Graph& g) {
    long long d = 0;
    for (auto& adj : g) d += (long long)adj.size();
    return d / 2;
}

long long countConflicts(const std::vector<Interval>& v, const std::vector<int>& subset) {
    long long c = 0;
    for (size_t a = 0; a < subset.size(); ++a)
        for (size_t b = a + 1; b < subset.size(); ++b)
            if (overlaps(v[subset[a]], v[subset[b]])) ++c;
    return c;
}
