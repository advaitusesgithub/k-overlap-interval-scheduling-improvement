#include <algorithm>
#include <cmath>
#include <numeric>
#include <queue>
#include <unordered_map>
#include "problem_b.h"

int aStar(long long B) {
    int a = 1;
    while ((long long)(a + 1) * a / 2 <= B) ++a;  // (a+1)a/2 <= B  <=>  size a+1 still fits
    return a;
}

double activeSetBound(int omega, long long B) {
    int top = std::min(omega, aStar(B));
    double sum = 0, term = 1;  // term = C(omega, a)
    for (int a = 0; a <= top; ++a) {
        sum += term;
        term = term * (omega - a) / (a + 1);
    }
    return sum;
}

namespace {

using FSet = std::vector<long long>;  // sorted finish times of the selected, still-active intervals

struct State {
    FSet F;
    int c;
    long long profit;
    int parent;
    bool took;
};

struct VecHash {
    size_t operator()(const FSet& f) const {
        size_t h = 1469598103934665603ULL;
        for (long long x : f) h ^= (size_t)x + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
        return h;
    }
};
struct KeyHash {
    size_t operator()(const std::pair<FSet, int>& k) const { return VecHash()(k.first) * 31 + (size_t)k.second; }
};

struct Counters { long long ops = 0, states = 0, peak = 0; };

struct CompDP {
    std::vector<int> ord;                        // interval indices in start order
    std::vector<std::vector<State>> layers;      // layers[0] = empty state; layers[i] after the i-th interval
    std::vector<int> bestIdx;                    // bestIdx[b]: best final state with <= b conflicts
    std::vector<long long> best;                 // best[b]: its profit
    int cap = 0;                                 // conflict budget used inside the DP
};

void runComponent(const std::vector<Interval>& v, CompDP& d, bool pareto, Counters& ct) {
    d.layers.clear();
    d.layers.push_back({State{FSet(), 0, 0, -1, false}});
    for (size_t pos = 0; pos < d.ord.size(); ++pos) {
        const Interval& cur = v[d.ord[pos]];
        const std::vector<State>& prev = d.layers.back();
        std::vector<State> raw;
        std::unordered_map<std::pair<FSet, int>, int, KeyHash> idx;
        auto add = [&](FSet&& F, int c, long long profit, int parent, bool took) {
            auto key = std::make_pair(F, c);
            auto it = idx.find(key);
            if (it == idx.end()) {
                idx.emplace(std::move(key), (int)raw.size());
                raw.push_back(State{std::move(F), c, profit, parent, took});
            } else if (profit > raw[it->second].profit) {
                raw[it->second] = State{std::move(F), c, profit, parent, took};
            }
        };
        for (int pi = 0; pi < (int)prev.size(); ++pi) {
            const State& st = prev[pi];
            // expire selected intervals that finished at or before cur.s: they no longer overlap anything later
            size_t first = std::upper_bound(st.F.begin(), st.F.end(), cur.s) - st.F.begin();
            FSet alive(st.F.begin() + first, st.F.end());
            ct.ops += 2;
            long long added = (long long)alive.size();  // conflicts created by including cur
            if (st.c + added <= d.cap) {
                FSet withCur = alive;
                withCur.insert(std::upper_bound(withCur.begin(), withCur.end(), cur.f), cur.f);
                add(std::move(withCur), (int)(st.c + added), st.profit + cur.w, pi, true);
            }
            add(std::move(alive), st.c, st.profit, pi, false);
        }
        if (pareto) {
            // Dominance: same active set, fewer-or-equal conflicts and at-least-equal profit.
            std::unordered_map<FSet, std::vector<int>, VecHash> groups;
            for (int i = 0; i < (int)raw.size(); ++i) groups[raw[i].F].push_back(i);
            std::vector<char> keep(raw.size(), 0);
            for (auto& g : groups) {
                auto& ids = g.second;
                std::sort(ids.begin(), ids.end(), [&](int a, int b) { return raw[a].c < raw[b].c; });
                long long bestProfit = -1;
                for (int i : ids)
                    if (raw[i].profit > bestProfit) { keep[i] = 1; bestProfit = raw[i].profit; }
            }
            std::vector<State> pruned;
            for (int i = 0; i < (int)raw.size(); ++i)
                if (keep[i]) pruned.push_back(std::move(raw[i]));
            raw.swap(pruned);
        }
        ct.states += (long long)raw.size();
        ct.peak = std::max(ct.peak, (long long)raw.size());
        d.layers.push_back(std::move(raw));
    }
    // best profit using at most b conflicts
    const auto& fin = d.layers.back();
    d.best.assign(d.cap + 1, 0);
    d.bestIdx.assign(d.cap + 1, -1);
    for (int i = 0; i < (int)fin.size(); ++i)
        for (int b = fin[i].c; b <= d.cap; ++b)
            if (d.bestIdx[b] < 0 || fin[i].profit > d.best[b]) { d.best[b] = fin[i].profit; d.bestIdx[b] = i; }
}

std::vector<int> reconstruct(const CompDP& d, int b) {
    std::vector<int> sel;
    int idx = d.bestIdx[b];
    for (int L = (int)d.ord.size(); L >= 1; --L) {
        const State& st = d.layers[L][idx];
        if (st.took) sel.push_back(d.ord[L - 1]);
        idx = st.parent;
    }
    return sel;
}

// number of overlapping pairs inside one component (ord sorted by start): sum of active-set sizes
long long componentEdges(const std::vector<Interval>& v, const std::vector<int>& ord) {
    std::priority_queue<long long, std::vector<long long>, std::greater<long long>> fin;
    long long e = 0;
    for (int i : ord) {
        while (!fin.empty() && fin.top() <= v[i].s) fin.pop();
        e += (long long)fin.size();
        fin.push(v[i].f);
    }
    return e;
}

}  // namespace

Result dpSweepB(const std::vector<Interval>& v, long long B, const DpBOptions& opt) {
    Result res;
    const int n = (int)v.size();
    if (n == 0) return res;
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        if (v[a].s != v[b].s) return v[a].s < v[b].s;
        return v[a].f < v[b].f;
    });

    // Components = maximal groups of intervals chained by overlaps (a time gap, or touching endpoints, separates them).
    std::vector<std::vector<int>> groups;
    if (opt.splitComponents) {
        long long maxF = 0;
        for (int i : order) {
            if (groups.empty() || v[i].s >= maxF) { groups.emplace_back(); maxF = v[i].f; }
            maxF = std::max(maxF, v[i].f);
            groups.back().push_back(i);
        }
    } else {
        groups.push_back(order);
    }

    Counters ct;
    std::vector<int> forced;  // conflict-free components: always selected (all profits are positive)
    struct Comp { CompDP dp; long long e = 0; long long total = 0; int tc = 0; std::vector<long long> f; std::vector<int> choice; };
    std::vector<Comp> comps;
    long long E = 0;
    for (auto& g : groups) {
        long long e = componentEdges(v, g);
        E += e;
        if (e == 0) { for (int i : g) forced.push_back(i); ct.ops += (long long)g.size(); continue; }
        Comp c;
        c.dp.ord = g;
        c.e = e;
        for (int i : g) c.total += v[i].w;
        comps.push_back(std::move(c));
    }

    if (B >= E) {  // budget never binds: everything fits
        for (int i = 0; i < n; ++i) res.selected.push_back(i);
        for (auto& x : v) res.profit += x.w;
        res.ops = ct.ops;
        return res;
    }

    // Per-component tables f_c(b), b = 0..tc.
    for (auto& c : comps) {
        c.dp.cap = (int)std::min<long long>(B, c.e - 1);
        runComponent(v, c.dp, opt.pareto, ct);
        c.tc = (int)std::min<long long>(B, c.e);
        c.f.assign(c.tc + 1, 0);
        for (int b = 0; b <= c.tc; ++b) c.f[b] = (b <= c.dp.cap) ? c.dp.best[b] : c.total;  // b == e: take everything
    }

    // (max,+) convolution over the shared budget.
    std::vector<long long> g(B + 1, 0);
    for (auto& c : comps) {
        std::vector<long long> ng(B + 1, 0);
        c.choice.assign(B + 1, 0);
        for (long long b = 0; b <= B; ++b) {
            long long bestVal = -1;
            int bestB = 0;
            for (int bp = 0; bp <= std::min<long long>(b, c.tc); ++bp) {
                ++ct.ops;
                long long val = c.f[bp] + g[b - bp];
                if (val > bestVal) { bestVal = val; bestB = bp; }
            }
            ng[b] = bestVal;
            c.choice[b] = bestB;
        }
        g.swap(ng);
    }

    long long rem = B;
    std::vector<int> sel = forced;
    for (int ci = (int)comps.size() - 1; ci >= 0; --ci) {
        Comp& c = comps[ci];
        int bp = c.choice[rem];
        rem -= bp;
        if (bp >= c.e) { for (int i : c.dp.ord) sel.push_back(i); }
        else {
            std::vector<int> part = reconstruct(c.dp, bp);
            sel.insert(sel.end(), part.begin(), part.end());
        }
    }
    std::sort(sel.begin(), sel.end());
    res.selected = sel;
    for (int i : sel) res.profit += v[i].w;
    res.ops = ct.ops;
    res.nodes = ct.states;
    res.peak = ct.peak;
    return res;
}
