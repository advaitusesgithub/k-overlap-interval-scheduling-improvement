// tests/run_tests_flow.cpp : min-cost flow scheduler for general k
#include <cmath>
#include <iostream>
#include "generator.h"
#include "problem_b.h"
using namespace std;

static int passed = 0, failed = 0;
static void check(const string& name, bool ok) {
    cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    ok ? ++passed : ++failed;
}
static unsigned long long seed = 31337;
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
    // ---------- exactness against brute force ----------
    {
        bool opt = true, feas = true, cons = true;
        for (int t = 0; t < 400; ++t) {
            auto v = randomInstance(1 + rnd(14), 14 + rnd(20), 9, 100);
            for (int k = 1; k <= 5; ++k) {
                Result f = flowSchedule(v, k), b = bruteForce(v, k);
                if (f.profit != b.profit) opt = false;
                if (!isFeasibleK(v, f.selected, k)) feas = false;
                if (totalProfit(v, f.selected) != f.profit) cons = false;
            }
        }
        check("flow profit == brute force (400 instances, k = 1..5)", opt);
        check("flow selections have concurrency <= k (independent sweep check)", feas);
        check("flow reported profit matches its selection", cons);
    }
    // ---------- link to the k = 1 DP ----------
    {
        bool ok = true;
        for (int t = 0; t < 300; ++t) {
            auto v = randomInstance(1 + rnd(200), 150, 12, 1000);
            ok = ok && flowSchedule(v, 1).profit == dpWeightedInterval(v).profit;
        }
        check("k = 1: flow == weighted-interval DP (300 instances, n up to 200)", ok);
    }
    // ---------- structure ----------
    {
        bool all = true, mono = true, beatsGreedy = true;
        for (int t = 0; t < 100; ++t) {
            auto v = randomInstance(20 + rnd(150), 80, 10, 100);
            int omega = maxConcurrencyAll(v);
            long long total = 0;
            for (auto& iv : v) total += iv.w;
            all = all && flowSchedule(v, omega).profit == total && flowSchedule(v, omega + 3).profit == total;
            long long prev = 0;
            for (int k = 1; k <= 6; ++k) {
                long long p = flowSchedule(v, k).profit;
                mono = mono && p >= prev;
                prev = p;
                beatsGreedy = beatsGreedy && p >= greedyEarliestFinish(v, k).profit && p >= greedyHighestProfit(v, k).profit &&
                              p >= greedyProfitPerDuration(v, k).profit;
            }
        }
        check("k >= max concurrency: everything is selected", all);
        check("optimum is non-decreasing in k", mono);
        check("flow >= every greedy heuristic (k = 1..6)", beatsGreedy);
    }
    // ---------- edge cases ----------
    {
        check("empty input", flowSchedule({}, 3).profit == 0);
        check("single interval", flowSchedule({{"x", 1, 2, 7}}, 1).profit == 7);
        check("identical intervals, k = 2: best two", flowSchedule({{"a", 1, 5, 3}, {"b", 1, 5, 9}, {"c", 1, 5, 4}}, 2).profit == 13);
        check("touching intervals, k = 1: all taken", flowSchedule({{"a", 1, 5, 3}, {"b", 5, 9, 4}, {"c", 9, 12, 5}}, 1).profit == 12);
        check("k far larger than n", flowSchedule({{"a", 1, 5, 3}, {"b", 2, 6, 4}}, 1000).profit == 7);
        check("64-bit profits", flowSchedule({{"a", 0, 5, 4000000000LL}, {"b", 5, 9, 4000000000LL}}, 1).profit == 8000000000LL);
        // greedy trap: earliest-finish takes the short interval and blocks the valuable one at k = 1
        check("weighted trap solved exactly", flowSchedule({{"short", 1, 3, 1}, {"long", 2, 10, 100}}, 1).profit == 100);
    }
    // ---------- claimed complexity ----------
    {
        GenParams p; p.maxLen = 10; p.maxW = 100; p.seed = 9;
        bool augOk = true;
        double prevOps = 0, worst = 0, best = 1e18;
        for (int n : {2000, 4000, 8000, 16000, 32000}) {
            p.n = n; p.horizon = horizonForDensity(n, 4.0, p.maxLen);
            auto v = generate(p);
            Result r = flowSchedule(v, 4);
            augOk = augOk && r.nodes <= 4;
            if (prevOps > 0) { double g = (double)r.ops / prevOps; worst = max(worst, g); best = min(best, g); }
            prevOps = (double)r.ops;
        }
        check("at most k augmentations", augOk);
        check("fixed k: doubling n multiplies ops by 1.7 to 2.4 (about linear, Dijkstra heap work not counted)", best > 1.7 && worst < 2.4);
        // ops grow with min(k, omega) and then flatten
        p.n = 8000; p.horizon = horizonForDensity(p.n, 6.0, p.maxLen);
        auto v = generate(p);
        int omega = maxConcurrencyAll(v);
        long long o1 = flowSchedule(v, 1).ops, o4 = flowSchedule(v, 4).ops, oBig = flowSchedule(v, omega + 20).ops,
                  oBigger = flowSchedule(v, omega + 200).ops;
        check("ops grow with k while k < omega", o4 > 2 * o1);
        check("ops stop growing once k exceeds omega (early exit)", oBigger == oBig);
    }
    // ---------- larger instances: flow beats greedy ----------
    {
        GenParams p; p.n = 3000; p.maxLen = 10; p.maxW = 100; p.seed = 21;
        p.horizon = horizonForDensity(p.n, 8.0, p.maxLen);
        auto v = generate(p);
        bool ok = true;
        for (int k : {2, 4, 8}) {
            Result f = flowSchedule(v, k);
            ok = ok && isFeasibleK(v, f.selected, k) && f.profit >= greedyProfitPerDuration(v, k).profit;
        }
        check("n = 3000, k = 2, 4, 8: feasible and at least as good as greedy", ok);
    }
    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
