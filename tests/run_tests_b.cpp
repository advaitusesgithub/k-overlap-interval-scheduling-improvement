// tests/run_tests_b.cpp : correctness tests for Problem B (conflict-bounded selection)
#include <iostream>
#include "problem_b.h"
using namespace std;

static int passed = 0, failed = 0;
static void check(const string& name, bool ok) {
    cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    ok ? ++passed : ++failed;
}
static unsigned long long seed = 777;
static int rnd(int m) {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (int)((seed >> 33) % m);
}
static vector<Interval> randomInstance(int n, int horizon, int maxLen, int maxW) {
    vector<Interval> r;
    for (int i = 0; i < n; ++i) {
        long long s = rnd(horizon), len = 1 + rnd(maxLen);
        r.push_back({"I" + to_string(i), s, s + len, 1 + rnd(maxW)});
    }
    return r;
}

int main() {
    // ---------- Conflict graph ----------
    {
        vector<Interval> touch = {{"a", 1, 5, 1}, {"b", 5, 9, 1}};
        check("graph: touching intervals -> no edge", countEdges(buildConflictGraph(touch)) == 0);
        vector<Interval> ident = {{"a", 2, 6, 1}, {"b", 2, 6, 1}, {"c", 2, 6, 1}, {"d", 2, 6, 1}};
        check("graph: 4 identical intervals -> K4 (6 edges)", countEdges(buildConflictGraph(ident)) == 6);
        vector<Interval> chain = {{"A", 1, 4, 1}, {"B", 3, 6, 1}, {"C", 5, 8, 1}};
        check("graph: chain A-B-C -> 2 edges", countEdges(buildConflictGraph(chain)) == 2);
        check("countConflicts: chain selecting all -> 2", countConflicts(chain, {0, 1, 2}) == 2);
        check("countConflicts: A and C only -> 0", countConflicts(chain, {0, 2}) == 0);
        bool ok = true;
        for (int t = 0; t < 400 && ok; ++t) {
            auto v = randomInstance(rnd(25), 30, 10, 10);
            Graph a = buildConflictGraph(v), b = buildConflictGraphNaive(v);
            ok = (a == b);
        }
        check("graph: sweep == naive O(n^2) on 400 random instances", ok);
    }

    // ---------- Greedy incumbent ----------
    {
        bool ok = true;
        for (int t = 0; t < 300 && ok; ++t) {
            auto v = randomInstance(1 + rnd(14), 20, 8, 50);
            Graph g = buildConflictGraph(v);
            long long m = countEdges(g);
            long long B = rnd((int)m + 2);
            Result r = greedyIncumbentB(v, g, B);
            ok = countConflicts(v, r.selected) <= B && totalProfit(v, r.selected) == r.profit &&
                 r.profit <= bruteForceB(v, g, B).profit;
        }
        check("greedy incumbent: feasible, consistent, never above optimum", ok);
    }

    // ---------- Proposal-style example ----------
    {
        vector<Interval> chain = {{"A", 1, 4, 10}, {"B", 3, 6, 10}, {"C", 5, 8, 10}};
        Graph g = buildConflictGraph(chain);
        check("example: B=0 -> A and C (profit 20)", backtrackStandard(chain, g, 0).profit == 20);
        check("example: B=1 -> all three needs 2 conflicts, so 20", backtrackStandard(chain, g, 1).profit == 20);
        check("example: B=2 -> all three (30)", backtrackStandard(chain, g, 2).profit == 30);
    }

    // ---------- Link to Problem A: B = 0 equals k = 1 DP ----------
    {
        bool ok = true;
        for (int t = 0; t < 300 && ok; ++t) {
            auto v = randomInstance(1 + rnd(16), 30, 10, 100);
            Graph g = buildConflictGraph(v);
            ok = branchAndBound(v, g, 0, {Order::DegreeDesc, true, true}).profit == dpWeightedInterval(v).profit;
        }
        check("B = 0: Problem B optimum == k=1 DP optimum (300 instances)", ok);
    }

    // ---------- B >= m selects everything ----------
    {
        bool ok = true;
        for (int t = 0; t < 200 && ok; ++t) {
            auto v = randomInstance(1 + rnd(14), 20, 8, 50);
            Graph g = buildConflictGraph(v);
            long long all = 0;
            for (auto& iv : v) all += iv.w;
            ok = branchAndBound(v, g, countEdges(g), {Order::Ratio, true, true}).profit == all;
        }
        check("B >= m: everything is selected", ok);
    }

    // ---------- All solver variants == brute force ----------
    {
        const Order orders[] = {Order::Input, Order::DegreeDesc, Order::ProfitDesc, Order::Ratio};
        bool optOk = true, feasOk = true, consistent = true, nodesOk = true;
        for (int t = 0; t < 250; ++t) {
            auto v = randomInstance(1 + rnd(14), 18, 9, 100);
            Graph g = buildConflictGraph(v);
            long long m = countEdges(g);
            for (long long B : {0LL, 1LL, 2LL, m / 2, m, m + 1}) {
                long long opt = bruteForceB(v, g, B).profit;
                for (Order o : orders) {
                    for (int inc = 0; inc < 2; ++inc)
                        for (int bound = 0; bound < 2; ++bound) {
                            Result r = branchAndBound(v, g, B, {o, inc != 0, bound != 0});
                            if (r.profit != opt) optOk = false;
                            if (countConflicts(v, r.selected) > B) feasOk = false;
                            if (totalProfit(v, r.selected) != r.profit) consistent = false;
                        }
                    // same order: pruning can only remove nodes, never add them
                    Result plain = backtrackStandard(v, g, B, o);
                    Result fast = branchAndBound(v, g, B, {o, true, true});
                    if (plain.profit != opt) optOk = false;
                    if (fast.nodes > plain.nodes) nodesOk = false;
                }
            }
        }
        check("all 4 orders x incumbent x bound variants == brute force optimum", optOk);
        check("all returned selections satisfy the conflict budget (independent check)", feasOk);
        check("reported profit matches the selected set", consistent);
        check("same order: bound+incumbent never visits more nodes than plain backtracking", nodesOk);
    }

    // ---------- Informational: search effort (not pass/fail) ----------
    {
        seed = 99;
        auto v = randomInstance(22, 40, 10, 100);
        Graph g = buildConflictGraph(v);
        long long m = countEdges(g);
        cout << "\n--- Info: n=22, m=" << m << " conflict edges ---\n";
        for (long long B : {2LL, 6LL, 12LL}) {
            Result plain = backtrackStandard(v, g, B, Order::Input);
            cout << "B=" << B << "  plain(input): nodes=" << plain.nodes << " profit=" << plain.profit << "\n";
            for (Order o : {Order::Input, Order::DegreeDesc, Order::ProfitDesc, Order::Ratio}) {
                Result r = branchAndBound(v, g, B, {o, true, true});
                cout << "      bnb(" << orderName(o) << "): nodes=" << r.nodes << " pruned=" << r.pruned
                     << " profit=" << r.profit << "\n";
            }
        }
    }

    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
