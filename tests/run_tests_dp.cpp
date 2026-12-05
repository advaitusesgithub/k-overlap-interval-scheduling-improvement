// tests/run_tests_dp.cpp : Problem B sweep-order DP, naive recursion, operation counters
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
static unsigned long long seed = 4242;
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
// intervals with p(i) = i-2: the worst case for un-memoised recursion (Fibonacci growth)
static vector<Interval> chainFamily(int n) {
    vector<Interval> r;
    for (int i = 1; i <= n; ++i) r.push_back({"C" + to_string(i), 2LL * i, 2LL * i + 3, 1 + (i * 37) % 50});
    return r;
}

int main() {
    // ---------- DP-B vs brute force, every option combination ----------
    {
        bool optOk = true, feasOk = true, consistent = true;
        for (int t = 0; t < 300; ++t) {
            auto v = randomInstance(1 + rnd(15), 16 + rnd(20), 8, 100);
            Graph g = buildConflictGraph(v);
            long long m = countEdges(g);
            for (long long B : {0LL, 1LL, 2LL, 3LL, 5LL, m / 2, m - 1, m, m + 2}) {
                if (B < 0) continue;
                long long opt = bruteForceB(v, g, B).profit;
                for (int split = 0; split < 2; ++split)
                    for (int par = 0; par < 2; ++par) {
                        Result r = dpSweepB(v, B, {split != 0, par != 0});
                        if (r.profit != opt) optOk = false;
                        if (countConflicts(v, r.selected) > B) feasOk = false;
                        if (totalProfit(v, r.selected) != r.profit) consistent = false;
                    }
            }
        }
        check("DP-B == brute force (split x pareto, 300 instances, 9 budgets each)", optOk);
        check("DP-B selections satisfy the budget (independent pairwise check)", feasOk);
        check("DP-B reported profit matches its selection", consistent);
    }

    // ---------- structural properties ----------
    {
        bool ok0 = true, okAll = true;
        for (int t = 0; t < 300; ++t) {
            auto v = randomInstance(1 + rnd(40), 60, 10, 100);
            Graph g = buildConflictGraph(v);
            ok0 = ok0 && dpSweepB(v, 0).profit == dpWeightedInterval(v).profit;
            long long all = 0;
            for (auto& iv : v) all += iv.w;
            okAll = okAll && dpSweepB(v, countEdges(g)).profit == all;
        }
        check("B = 0: DP-B == the k = 1 interval DP (300 instances, n up to 40)", ok0);
        check("B >= m: DP-B selects everything", okAll);
        check("empty input", dpSweepB({}, 3).profit == 0);
        vector<Interval> iso = {{"a", 0, 2, 5}, {"b", 3, 5, 6}, {"c", 6, 8, 7}};
        check("conflict-free input: everything selected", dpSweepB(iso, 0).profit == 18);
    }

    // ---------- agreement with branch-and-bound at larger n ----------
    {
        bool ok = true;
        int compared = 0;
        for (int t = 0; t < 40; ++t) {
            auto v = randomInstance(30 + rnd(8), 40, 8, 100);
            Graph g = buildConflictGraph(v);
            for (long long B : {2LL, 5LL, 9LL}) {
                BOptions o;
                o.order = Order::DegreeDesc; o.greedyIncumbent = true; o.useBound = true; o.nodeLimit = 3000000;
                Result bb = branchAndBound(v, g, B, o);
                if (!bb.completed) continue;
                ++compared;
                if (dpSweepB(v, B).profit != bb.profit) ok = false;
            }
        }
        check("DP-B == branch-and-bound on n = 30..37 (" + to_string(compared) + " completed comparisons)", ok && compared > 50);
    }

    // ---------- hybrid reductions ----------
    {
        // three clusters separated by gaps: the components are independent
        vector<Interval> v;
        for (int c = 0; c < 3; ++c)
            for (int i = 0; i < 6; ++i) v.push_back({"c" + to_string(c) + "_" + to_string(i), c * 100 + rnd(8), c * 100 + 8 + rnd(6), 1 + rnd(60)});
        Graph g = buildConflictGraph(v);
        bool same = true;
        for (long long B : {0LL, 2LL, 4LL, 7LL}) {
            Result a = dpSweepB(v, B, {true, true}), b = dpSweepB(v, B, {false, true});
            same = same && a.profit == b.profit && a.profit == bruteForceB(v, g, B).profit;
        }
        check("split and unsplit agree with brute force on a 3-component instance", same);
        GenParams p; p.n = 600; p.horizon = 3000; p.maxLen = 10; p.maxW = 100; p.seed = 5;
        auto big = generate(p);
        Result a = dpSweepB(big, 6, {true, true}), b = dpSweepB(big, 6, {false, true});
        check("sparse n=600: split and unsplit give the same optimum", a.profit == b.profit);
        Result q1 = dpSweepB(big, 6, {true, true}), q2 = dpSweepB(big, 6, {true, false});
        check("Pareto pruning keeps the optimum and never stores more states", q1.profit == q2.profit && q1.nodes <= q2.nodes);
    }

    // ---------- the claimed asymptotics of DP-B ----------
    {
        // fixed density and budget: work should grow about linearly in n (not exponentially)
        GenParams p; p.maxLen = 10; p.maxW = 100; p.seed = 11;
        double r1 = 0, r2 = 0;
        for (int n : {2000, 4000, 8000, 16000}) {
            p.n = n; p.horizon = horizonForDensity(n, 2.0, p.maxLen);
            Result r = dpSweepB(generate(p), 4);
            double ratio = (double)r.ops / n;
            if (n == 2000) r1 = ratio;
            if (n == 16000) r2 = ratio;
        }
        check("ops/n stays within 3x while n grows 8x (linear in n for fixed density and B)", r2 < 3.0 * r1 && r2 > 0.3 * r1);
        // states respect the combinatorial bound
        GenParams q; q.n = 1500; q.maxLen = 10; q.maxW = 100; q.seed = 3;
        bool bound = true;
        for (double d : {2.0, 4.0, 8.0})
            for (long long B : {0LL, 2LL, 5LL}) {
                q.horizon = horizonForDensity(q.n, d, q.maxLen);
                auto v = generate(q);
                Result r = dpSweepB(v, B);
                double lim = (double)(B + 1) * activeSetBound(maxConcurrencyAll(v), B);
                if ((double)r.peak > lim) bound = false;
            }
        check("peak layer size <= (B+1) * sum_{a<=a*} C(omega, a) in every tested case", bound);
        check("aStar: B=0->1, 1->2, 2->2, 3->3, 5->3, 6->4", aStar(0) == 1 && aStar(1) == 2 && aStar(2) == 2 && aStar(3) == 3 && aStar(5) == 3 && aStar(6) == 4);
    }

    // ---------- naive recursion and counters ----------
    {
        bool agree = true;
        for (int t = 0; t < 200; ++t) {
            auto v = randomInstance(1 + rnd(14), 30, 9, 100);
            Result a = dpNaiveRecursive(v, 0), b = dpWeightedInterval(v);
            if (!a.completed || a.profit != b.profit) agree = false;
        }
        check("naive recursion == memoised DP on 200 random instances", agree);
        // chain family: p(1) = p(2) = 0 and p(i) = i-2 for i >= 3, so C(i) = 1 + C(i-1) + C(p(i)) gives
        // C(0) = 1, C(1) = 3, C(2) = 5, and C(i) = 1 + C(i-1) + C(i-2) for i >= 3
        bool counts = true;
        vector<long long> C = {1, 3, 5};
        for (int i = 3; i <= 30; ++i) C.push_back(1 + C[i - 1] + C[i - 2]);
        for (int n : {5, 10, 20, 28}) counts = counts && dpNaiveRecursive(chainFamily(n), 0).ops == C[n];
        check("naive recursion call counts match C(i) = 1 + C(i-1) + C(p(i)) exactly", counts);
        Result big = dpNaiveRecursive(chainFamily(40), 1000000);
        check("call limit stops the recursion (completed = false)", !big.completed && big.ops == 1000001);
        double g = (double)C[30] / (double)C[29];
        check("growth ratio C(n+1)/C(n) approaches the golden ratio (1.618)", fabs(g - 1.6180339887) < 0.001);

        // memoised DP: sort comparisons + binary-search probes + n evaluations ~ n log n
        bool nlogn = true;
        for (int n : {1024, 8192, 65536}) {
            auto v = chainFamily(n);
            double ratio = (double)dpWeightedInterval(v).ops / ((double)n * log2((double)n));
            if (ratio < 0.8 || ratio > 3.0) nlogn = false;
        }
        check("memoised DP: ops / (n log2 n) stays in [0.8, 3] for n = 2^10, 2^13, 2^16", nlogn);

        // sweep line vs pairwise
        auto v = randomInstance(500, 800, 10, 10);
        long long os = 0, op = 0;
        int a = maxConcurrencyAll(v, &os), b = maxConcurrencyPairwise(v, &op);
        check("sweep and pairwise give the same concurrency", a == b);
        check("pairwise ops == n^2 exactly; sweep ops << n^2", op == 500LL * 500 && os < op / 10);
        check("sweep ops / (2n log2 2n) within [0.5, 2] at n = 2^15", [&] {
            GenParams p; p.n = 1 << 15; p.horizon = 100000; p.maxLen = 10; p.maxW = 10; p.seed = 1;
            auto w = generate(p);
            long long o = 0;
            maxConcurrencyAll(w, &o);
            double r = (double)o / (2.0 * p.n * log2(2.0 * p.n));
            return r > 0.5 && r < 2.0;
        }());
    }

    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
