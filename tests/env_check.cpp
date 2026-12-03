// tests/env_check.cpp
// Environment + sanity check for the k-Overlap Interval Scheduling project.
#include <algorithm>
#include <chrono>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using namespace std;

static int passed = 0, failed = 0;

void check(const string& name, bool ok) {
    cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    ok ? ++passed : ++failed;
}

struct Interval {
    string id;
    long long s, f, w;  // half-open [s, f)
};

bool overlaps(const Interval& a, const Interval& b) {
    return a.s < b.f && b.s < a.f;  // touching endpoints do NOT overlap
}

// ---- tiny DP for k = 1 ----
long long dpOpt(vector<Interval> v) {
    sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.f < b.f; });
    int n = v.size();
    vector<long long> opt(n + 1, 0);
    for (int i = 1; i <= n; ++i) {
        // p(i): number of intervals (in sorted order) with finish <= start of i
        int lo = 0, hi = i - 1;  // search in [0, i-1)
        while (lo < hi) {
            int mid = (lo + hi) / 2;
            if (v[mid].f <= v[i - 1].s) lo = mid + 1; else hi = mid;
        }
        int p = lo;
        opt[i] = max(opt[i - 1], v[i - 1].w + opt[p]);
    }
    return opt[n];
}

// ---- brute force for k = 1 ----
long long bruteOpt(const vector<Interval>& v) {
    int n = v.size();
    long long best = 0;
    for (int mask = 0; mask < (1 << n); ++mask) {
        bool ok = true;
        long long profit = 0;
        for (int i = 0; i < n && ok; ++i) {
            if (!(mask >> i & 1)) continue;
            profit += v[i].w;
            for (int j = i + 1; j < n; ++j)
                if ((mask >> j & 1) && overlaps(v[i], v[j])) { ok = false; break; }
        }
        if (ok) best = max(best, profit);
    }
    return best;
}

int depthRecurse(int d) { return d == 0 ? 0 : 1 + depthRecurse(d - 1); }

int main() {
    cout << "=== Compiler info ===\n";
    cout << "__cplusplus = " << __cplusplus << "\n";
#ifdef __VERSION__
    cout << "Compiler: " << __VERSION__ << "\n";
#endif
    cout << "sizeof(long long) = " << sizeof(long long) << "\n\n";

    cout << "=== Checks ===\n";
    check("C++17 or newer", __cplusplus >= 201703L);
    check("long long is 64-bit", sizeof(long long) == 8);

    // C++17 features
    optional<int> o = 5;
    auto [a, b] = make_pair(1, 2);
    check("std::optional and structured bindings", o.value() == 5 && a + b == 3);

    // half-open overlap convention
    Interval x{"x", 1, 10, 1}, y{"y", 10, 15, 1}, z{"z", 9, 12, 1};
    check("touching intervals do not overlap", !overlaps(x, y));
    check("genuinely overlapping intervals overlap", overlaps(x, z) && overlaps(z, y));

    // sort + binary search
    vector<int> v = {5, 1, 4, 2, 3};
    sort(v.begin(), v.end());
    check("sort + lower_bound", *lower_bound(v.begin(), v.end(), 3) == 3);

    // 64-bit accumulation (would overflow 32-bit)
    long long big = 0;
    for (int i = 0; i < 10; ++i) big += 1000000000LL;
    check("64-bit profit accumulation", big == 10000000000LL);

    // sample dataset from the proposal
    vector<Interval> sample = {
        {"A", 1, 4, 40}, {"B", 3, 5, 35}, {"C", 5, 7, 30},
        {"D", 6, 9, 55}, {"E", 9, 11, 20}};
    long long d = dpOpt(sample), br = bruteOpt(sample);
    cout << "sample DP optimum = " << d << ", brute force = " << br << "\n";
    check("DP == brute force on proposal sample", d == br);
    check("sample optimum is 115 (A + D + E)", d == 115);

    // pseudo-random cross-check: DP vs brute force
    unsigned long long seed = 12345;
    auto rnd = [&](int m) {
        seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
        return (int)((seed >> 33) % m);
    };
    bool allMatch = true;
    for (int t = 0; t < 300 && allMatch; ++t) {
        int n = 1 + rnd(12);
        vector<Interval> r;
        for (int i = 0; i < n; ++i) {
            long long s = rnd(30), len = 1 + rnd(10);
            r.push_back({to_string(i), s, s + len, 1 + rnd(100)});
        }
        if (dpOpt(r) != bruteOpt(r)) allMatch = false;
    }
    check("DP == brute force on 300 random instances", allMatch);

    // recursion depth (backtracking will recurse n levels)
    check("recursion depth 10000 works", depthRecurse(10000) == 10000);

    // timing: enumerate 2^22 subsets
    auto t0 = chrono::steady_clock::now();
    unsigned long long acc = 0;
    for (unsigned m = 0; m < (1u << 22); ++m) acc += __builtin_popcount(m);
    auto ms = chrono::duration_cast<chrono::milliseconds>(
                  chrono::steady_clock::now() - t0).count();
    cout << "2^22 subset loop took " << ms << " ms (acc=" << acc << ")\n";
    check("timer + subset loop works", acc == 22ULL * (1ULL << 21));

    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}