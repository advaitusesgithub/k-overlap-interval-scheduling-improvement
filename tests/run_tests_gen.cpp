// tests/run_tests_gen.cpp : generator tests
#include <iostream>
#include <sstream>
#include "algorithms.h"
#include "generator.h"
using namespace std;

static int passed = 0, failed = 0;
static void check(const string& name, bool ok) {
    cout << (ok ? "[PASS] " : "[FAIL] ") << name << "\n";
    ok ? ++passed : ++failed;
}
static bool same(const vector<Interval>& a, const vector<Interval>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (a[i].id != b[i].id || a[i].s != b[i].s || a[i].f != b[i].f || a[i].w != b[i].w) return false;
    return true;
}

int main() {
    GenParams p;
    p.n = 200; p.horizon = 100; p.maxLen = 10; p.maxW = 50; p.seed = 7;
    auto a = generate(p), b = generate(p);
    check("same seed -> identical instance", same(a, b));
    p.seed = 8;
    check("different seed -> different instance", !same(a, generate(p)));
    p.seed = 7;
    {
        bool ok = (int)a.size() == p.n;
        for (auto& iv : a) ok = ok && iv.s >= 0 && iv.s < p.horizon && iv.f > iv.s && iv.f - iv.s <= p.maxLen && iv.w >= 1 && iv.w <= p.maxW;
        check("all intervals valid and within the requested ranges", ok);
    }
    {
        ostringstream o;
        writeCSV(o, a);
        istringstream in(o.str());
        check("CSV round trip through parseCSV", same(a, parseCSV(in)));
    }
    {
        // measured average concurrency should be close to the requested density
        int n = 4000;
        for (double d : {2.0, 8.0}) {
            GenParams q;
            q.n = n; q.maxLen = 10; q.seed = 3;
            q.horizon = horizonForDensity(n, d, q.maxLen);
            auto v = generate(q);
            double total = 0;
            for (auto& iv : v) total += (double)(iv.f - iv.s);
            double avgConc = total / (double)q.horizon;
            check("density " + to_string((int)d) + ": average concurrency within 15% of target",
                  avgConc > 0.85 * d && avgConc < 1.15 * d);
        }
    }
    check("horizon never below maxLen + 1", horizonForDensity(5, 1000.0, 10) == 11);
    cout << "\n=== Summary: " << passed << " passed, " << failed << " failed ===\n";
    return failed == 0 ? 0 : 1;
}
