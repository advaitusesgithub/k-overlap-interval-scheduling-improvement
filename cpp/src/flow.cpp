#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include "algorithms.h"

namespace {
struct Arc {
    int to;
    int cap;
    long long cost;
};
}  // namespace

Result flowSchedule(const std::vector<Interval>& v, int k) {
    Result res;
    const int n = (int)v.size();
    if (n == 0 || k < 1) return res;

    // coordinate compression of all start and finish times
    std::vector<long long> times;
    times.reserve(2 * n);
    for (auto& iv : v) { times.push_back(iv.s); times.push_back(iv.f); }
    std::sort(times.begin(), times.end());
    times.erase(std::unique(times.begin(), times.end()), times.end());
    const int N = (int)times.size();
    auto node = [&](long long t) { return (int)(std::lower_bound(times.begin(), times.end(), t) - times.begin()); };

    std::vector<Arc> arcs;
    std::vector<std::vector<int>> adj(N);
    auto addArc = [&](int u, int w, int cap, long long cost) {
        adj[u].push_back((int)arcs.size());
        arcs.push_back({w, cap, cost});
        adj[w].push_back((int)arcs.size());
        arcs.push_back({u, 0, -cost});
    };
    for (int i = 0; i + 1 < N; ++i) addArc(i, i + 1, k, 0);  // idle arcs
    std::vector<int> intervalArc(n);
    for (int i = 0; i < n; ++i) {
        intervalArc[i] = (int)arcs.size();
        addArc(node(v[i].s), node(v[i].f), 1, -v[i].w);
    }

    const long long INF = std::numeric_limits<long long>::max() / 4;
    long long ops = 0;

    // Initial potentials: shortest distances from t_0 in the DAG (all arcs point forward in time).
    std::vector<long long> h(N, INF);
    h[0] = 0;
    for (int u = 0; u < N; ++u) {
        if (h[u] >= INF) continue;
        for (int ai : adj[u]) {
            ++ops;
            const Arc& a = arcs[ai];
            if (a.cap > 0 && h[u] + a.cost < h[a.to]) h[a.to] = h[u] + a.cost;
        }
    }

    const int source = 0, sink = N - 1;
    int flow = 0;
    long long augmentations = 0;
    std::vector<long long> dist(N);
    std::vector<int> prevArc(N);
    using QItem = std::pair<long long, int>;
    while (flow < k) {
        std::fill(dist.begin(), dist.end(), INF);
        std::fill(prevArc.begin(), prevArc.end(), -1);
        std::priority_queue<QItem, std::vector<QItem>, std::greater<QItem>> pq;
        dist[source] = 0;
        pq.push({0, source});
        ++ops;
        while (!pq.empty()) {
            auto [d, u] = pq.top();
            pq.pop();
            ++ops;
            if (d > dist[u]) continue;
            for (int ai : adj[u]) {
                ++ops;
                const Arc& a = arcs[ai];
                if (a.cap <= 0) continue;
                long long nd = d + a.cost + h[u] - h[a.to];  // reduced cost is >= 0
                if (nd < dist[a.to]) {
                    dist[a.to] = nd;
                    prevArc[a.to] = ai;
                    pq.push({nd, a.to});
                    ++ops;
                }
            }
        }
        if (dist[sink] >= INF) break;
        for (int x = 0; x < N; ++x) h[x] += std::min(dist[x], dist[sink]);  // keeps reduced costs non-negative
        if (h[sink] >= 0) break;  // cheapest remaining path has no profit: more flow cannot help

        int delta = k - flow;
        for (int x = sink; x != source; x = arcs[prevArc[x] ^ 1].to) delta = std::min(delta, arcs[prevArc[x]].cap);
        for (int x = sink; x != source; x = arcs[prevArc[x] ^ 1].to) {
            arcs[prevArc[x]].cap -= delta;
            arcs[prevArc[x] ^ 1].cap += delta;
        }
        flow += delta;
        ++augmentations;
    }

    for (int i = 0; i < n; ++i)
        if (arcs[intervalArc[i]].cap == 0) { res.selected.push_back(i); res.profit += v[i].w; }
    res.nodes = augmentations;
    res.ops = ops;
    return res;
}
