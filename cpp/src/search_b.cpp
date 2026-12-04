#include <algorithm>
#include <numeric>
#include <stdexcept>
#include "problem_b.h"

bool parseOrder(const std::string& name, Order& out) {
    if (name == "input") out = Order::Input;
    else if (name == "degree") out = Order::DegreeDesc;
    else if (name == "profit") out = Order::ProfitDesc;
    else if (name == "ratio") out = Order::Ratio;
    else return false;
    return true;
}

const char* orderName(Order o) {
    switch (o) {
        case Order::Input: return "input";
        case Order::DegreeDesc: return "degree";
        case Order::ProfitDesc: return "profit";
        case Order::Ratio: return "ratio";
    }
    return "?";
}

namespace {

std::vector<int> makeOrder(const std::vector<Interval>& v, const Graph& g, Order o) {
    std::vector<int> ord(v.size());
    std::iota(ord.begin(), ord.end(), 0);
    auto deg = [&](int i) { return (long long)g[i].size(); };
    switch (o) {
        case Order::Input: break;
        case Order::DegreeDesc:
            std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) {
                if (deg(a) != deg(b)) return deg(a) > deg(b);
                return v[a].w > v[b].w;
            });
            break;
        case Order::ProfitDesc:
            std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) { return v[a].w > v[b].w; });
            break;
        case Order::Ratio:  // w_a/(1+deg_a) > w_b/(1+deg_b), cross-multiplied in 128-bit
            std::stable_sort(ord.begin(), ord.end(), [&](int a, int b) {
                return (__int128)v[a].w * (1 + deg(b)) > (__int128)v[b].w * (1 + deg(a));
            });
            break;
    }
    return ord;
}

struct Searcher {
    const std::vector<Interval>& v;
    const Graph& g;
    long long B;
    BOptions opt;
    int n;
    std::vector<int> order;
    std::vector<long long> suffix;  // suffix[pos] = total profit of order[pos..n-1]
    std::vector<char> inSel;
    std::vector<int> cur;
    Result best;
    bool aborted = false;

    Searcher(const std::vector<Interval>& v_, const Graph& g_, long long B_, const BOptions& o_)
        : v(v_), g(g_), B(B_), opt(o_), n((int)v_.size()), inSel(v_.size(), 0) {
        order = makeOrder(v, g, opt.order);
        suffix.assign(n + 1, 0);
        for (int p = n - 1; p >= 0; --p) suffix[p] = suffix[p + 1] + v[order[p]].w;
    }

    void search(int pos, long long profit, long long conflicts) {
        if (aborted) return;
        ++best.nodes;
        if (opt.nodeLimit > 0 && best.nodes > opt.nodeLimit) { aborted = true; return; }
        // Admissible bound: ignoring conflicts, the branch can gain at most suffix[pos].
        if (opt.useBound && profit + suffix[pos] <= best.profit) { ++best.pruned; return; }
        if (pos == n) {
            if (profit > best.profit) { best.profit = profit; best.selected = cur; }
            return;
        }
        int i = order[pos];
        long long added = 0;  // new conflicting pairs created by including i
        for (int j : g[i]) added += inSel[j];
        if (conflicts + added <= B) {
            inSel[i] = 1; cur.push_back(i);
            search(pos + 1, profit + v[i].w, conflicts + added);
            cur.pop_back(); inSel[i] = 0;
        }
        search(pos + 1, profit, conflicts);
    }
};

}  // namespace

Result greedyIncumbentB(const std::vector<Interval>& v, const Graph& g, long long B) {
    std::vector<int> ord = makeOrder(v, g, Order::Ratio);
    std::vector<char> inSel(v.size(), 0);
    Result r;
    long long conflicts = 0;
    for (int i : ord) {
        long long added = 0;
        for (int j : g[i]) added += inSel[j];
        if (conflicts + added <= B) {
            inSel[i] = 1; conflicts += added;
            r.selected.push_back(i); r.profit += v[i].w;
        }
    }
    std::sort(r.selected.begin(), r.selected.end());
    return r;
}

Result branchAndBound(const std::vector<Interval>& v, const Graph& g, long long B, const BOptions& opt) {
    Searcher s(v, g, B, opt);
    if (opt.greedyIncumbent) s.best = greedyIncumbentB(v, g, B);
    s.best.nodes = 0;
    s.best.pruned = 0;
    s.search(0, 0, 0);
    s.best.completed = !s.aborted;
    std::sort(s.best.selected.begin(), s.best.selected.end());
    return s.best;
}

Result backtrackStandard(const std::vector<Interval>& v, const Graph& g, long long B, Order order) {
    BOptions o;
    o.order = order;  // no incumbent, no bound: the plain exhaustive include/exclude search
    return branchAndBound(v, g, B, o);
}

Result bruteForceB(const std::vector<Interval>& v, const Graph& g, long long B) {
    const int n = (int)v.size();
    if (n > 25) throw std::invalid_argument("brute force limited to n <= 25");
    std::vector<unsigned long long> adj(n, 0);
    for (int i = 0; i < n; ++i)
        for (int j : g[i]) adj[i] |= 1ULL << j;
    Result best;
    for (unsigned long long mask = 0; mask < (1ULL << n); ++mask) {
        long long p = 0, twice = 0;
        for (int i = 0; i < n; ++i)
            if (mask >> i & 1) { p += v[i].w; twice += __builtin_popcountll(adj[i] & mask); }
        ++best.nodes;
        if (p > best.profit && twice / 2 <= B) {
            best.profit = p;
            best.selected.clear();
            for (int i = 0; i < n; ++i) if (mask >> i & 1) best.selected.push_back(i);
        }
    }
    return best;
}
