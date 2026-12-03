// tests/run_tests.cpp : correctness tests for Problem A algorithms
#include <iostream>
#include <sstream>
#include "algorithms.h"
using namespace std;

static int passed = 0, failed = 0;
static void check(const string& name, bool ok) {
    cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    ok ? ++passed : ++failed;
}

static unsigned long long seed = 2024;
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
static bool csvFails(const string& text, const string& expectedFragment) {
    istringstream in(text);
    try { parseCSV(in); } catch (const CsvError& e) {
        return string(e.what()).find(expectedFragment) != string::npos;
    }
    return false;
}

int main() {
    // ---------- CSV ----------
    {
        istringstream in("id,start,end,profit\nA,1,4,40\r\nB,3,5,35\n\nC,5,7,30\n");
        auto v = parseCSV(in);
        check("CSV: valid file with CRLF and blank line parses", v.size() == 3 && v[1].id == "B" && v[2].w == 30);
    }
    check("CSV: bad header rejected", csvFails("a,b,c,d\n", "header"));
    check("CSV: start >= end rejected with row number", csvFails("id,start,end,profit\nA,5,5,10\n", "row 2"));
    check("CSV: non-positive profit rejected", csvFails("id,start,end,profit\nA,1,2,0\n", "profit must be positive"));
    check("CSV: duplicate id rejected", csvFails("id,start,end,profit\nA,1,2,5\nA,3,4,5\n", "duplicate id"));
    check("CSV: non-numeric field rejected", csvFails("id,start,end,profit\nA,x,2,5\n", "invalid start"));
    check("CSV: wrong column count rejected", csvFails("id,start,end,profit\nA,1,2\n", "expected 4 columns"));

    // ---------- Overlap + sweep line ----------
    vector<Interval> touch = {{"a", 1, 5, 1}, {"b", 5, 9, 1}};
    check("overlap: touching intervals do not overlap", !overlaps(touch[0], touch[1]));
    check("sweep: touching -> max concurrency 1", maxConcurrencyAll(touch) == 1);
    vector<Interval> ident = {{"a", 2, 6, 1}, {"b", 2, 6, 1}, {"c", 2, 6, 1}};
    check("sweep: identical intervals -> concurrency 3", maxConcurrencyAll(ident) == 3);
    vector<Interval> nested = {{"a", 1, 10, 1}, {"b", 2, 9, 1}, {"c", 3, 4, 1}};
    check("sweep: nested intervals -> concurrency 3", maxConcurrencyAll(nested) == 3);
    check("sweep: empty set -> 0", maxConcurrency(nested, {}) == 0);
    {
        bool ok = true;  // sweep vs O(n^2) pairwise-point definition
        for (int t = 0; t < 300 && ok; ++t) {
            auto v = randomInstance(1 + rnd(15), 20, 8, 10);
            int naive = 0;
            for (long long x = 0; x < 40; ++x) {
                int c = 0;
                for (auto& iv : v) if (iv.s <= x && x < iv.f) ++c;
                naive = max(naive, c);
            }
            ok = (naive == maxConcurrencyAll(v));
        }
        check("sweep == naive time-point scan on 300 random instances", ok);
    }

    // ---------- Proposal sample ----------
    vector<Interval> sample = {{"A", 1, 4, 40}, {"B", 3, 5, 35}, {"C", 5, 7, 30}, {"D", 6, 9, 55}, {"E", 9, 11, 20}};
    {
        auto r = dpWeightedInterval(sample);
        check("sample: DP profit == 115", r.profit == 115);
        check("sample: DP selects A, D, E", r.selected == vector<int>({0, 3, 4}));
        check("sample: brute force k=1 == 115", bruteForce(sample, 1).profit == 115);
    }

    // ---------- Edge cases ----------
    check("DP: empty input -> 0", dpWeightedInterval({}).profit == 0);
    check("DP: single interval", dpWeightedInterval({{"x", 1, 2, 7}}).profit == 7);
    check("DP: identical intervals pick the best one",
          dpWeightedInterval({{"a", 1, 5, 3}, {"b", 1, 5, 9}, {"c", 1, 5, 4}}).profit == 9);
    check("DP: touching intervals are all taken",
          dpWeightedInterval({{"a", 1, 5, 3}, {"b", 5, 9, 4}, {"c", 9, 12, 5}}).profit == 12);
    {
        vector<Interval> big = {{"a", 0, 1000000, 4000000000LL}, {"b", 0, 1000000, 4000000000LL}};
        check("64-bit profits: no overflow", dpWeightedInterval({{"a", 0, 5, 4000000000LL}, {"b", 5, 9, 4000000000LL}}).profit == 8000000000LL);
    }
    {   // Classic: greedy-by-finish is NOT optimal for weighted case; DP must beat it.
        vector<Interval> v = {{"short", 1, 3, 1}, {"long", 2, 10, 100}};
        check("greedy_finish suboptimal, DP optimal on weighted trap",
              greedyEarliestFinish(v, 1).profit == 1 && dpWeightedInterval(v).profit == 100);
    }

    // ---------- Randomised: DP vs brute force (k = 1) ----------
    {
        bool profitOk = true, selOk = true;
        for (int t = 0; t < 500; ++t) {
            auto v = randomInstance(1 + rnd(14), 25, 10, 100);
            Result d = dpWeightedInterval(v), b = bruteForce(v, 1);
            if (d.profit != b.profit) profitOk = false;
            if (totalProfit(v, d.selected) != d.profit || !isFeasibleK(v, d.selected, 1)) selOk = false;
        }
        check("DP profit == brute force on 500 random instances", profitOk);
        check("DP reconstruction: valid, feasible, sums to optimum (500 instances)", selOk);
    }

    // ---------- Randomised: greedy feasibility and quality bound, k = 1..4 ----------
    {
        bool feas = true, bound = true, selfConsistent = true;
        for (int t = 0; t < 300; ++t) {
            auto v = randomInstance(1 + rnd(13), 20, 8, 100);
            for (int k = 1; k <= 4; ++k) {
                long long opt = bruteForce(v, k).profit;
                for (Result r : {greedyEarliestFinish(v, k), greedyHighestProfit(v, k), greedyProfitPerDuration(v, k)}) {
                    if (!isFeasibleK(v, r.selected, k)) feas = false;
                    if (r.profit > opt) bound = false;
                    if (totalProfit(v, r.selected) != r.profit) selfConsistent = false;
                }
            }
        }
        check("greedy (3 rules, k=1..4): always feasible", feas);
        check("greedy never exceeds the exact optimum", bound);
        check("greedy reported profit matches selection", selfConsistent);
    }

    // ---------- Brute force structural properties ----------
    {
        bool mono = true, sat = true;
        for (int t = 0; t < 200; ++t) {
            auto v = randomInstance(1 + rnd(12), 15, 8, 50);
            long long prev = 0, all = 0;
            for (auto& iv : v) all += iv.w;
            int mc = maxConcurrencyAll(v);
            for (int k = 1; k <= mc + 1; ++k) {
                long long p = bruteForce(v, k).profit;
                if (p < prev) mono = false;
                prev = p;
                if (k >= mc && p != all) sat = false;
            }
        }
        check("brute force: optimum non-decreasing in k", mono);
        check("brute force: k >= max concurrency selects everything", sat);
    }

    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
