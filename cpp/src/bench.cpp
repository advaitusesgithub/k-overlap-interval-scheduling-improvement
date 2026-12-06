// bench.cpp : experiment runner. Writes CSV files used by experiments/plot_results.py
// bench [--exp all|h1|h2|ablation|asym|flow] [--out experiments/results] [--reps 5] [--quick]
//   h1       : DP vs brute force, DP scaling, greedy quality vs DP optimum   (hypothesis H1)
//   h2       : sweep line vs pairwise (concurrency + conflict graph)         (hypothesis H2)
//   ablation : Problem B: incumbent x bound x ordering                        (hypotheses H3, H4)
//   flow     : exact min-cost-flow scheduling for general k vs greedy and brute force
//   asym     : operation counts for every rung of the improvement ladder      (asymptotic claims)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>
#include "algorithms.h"
#include "generator.h"
#include "problem_b.h"

using namespace std;
namespace fs = std::filesystem;

static volatile long long sink = 0;  // keeps the optimiser from deleting timed work

template <class F>
static double medianMs(int reps, F&& f) {
    vector<double> t;
    for (int r = 0; r < max(1, reps); ++r) {
        auto t0 = chrono::steady_clock::now();
        f();
        t.push_back(chrono::duration<double, milli>(chrono::steady_clock::now() - t0).count());
    }
    sort(t.begin(), t.end());
    return t[t.size() / 2];
}

static vector<Interval> makeInstance(int n, double density, uint64_t seed) {
    GenParams p;
    p.n = n;
    p.maxLen = 10;
    p.maxW = 100;
    p.seed = seed;
    p.horizon = horizonForDensity(n, density, p.maxLen);
    return generate(p);
}

// O(n^2) reference: max concurrency occurs at some interval's start point.
static int maxConcNaive(const vector<Interval>& v) {
    int best = 0;
    for (size_t i = 0; i < v.size(); ++i) {
        int c = 0;
        for (size_t j = 0; j < v.size(); ++j)
            if (v[j].s <= v[i].s && v[i].s < v[j].f) ++c;
        best = max(best, c);
    }
    return best;
}

static void progress(const string& s) { cerr << "  " << s << "\n"; }

// ------------------------------------------------------------------ H1
static void expH1(const string& dir, int reps, bool quick) {
    progress("H1a: DP vs brute force (k=1)");
    {
        ofstream out(dir + "/h1_dp_vs_brute.csv");
        out << "n,seed,brute_ms,dp_ms,profit_match\n";
        int maxN = quick ? 18 : 22;
        for (int n = 6; n <= maxN; n += 2)
            for (int seed = 1; seed <= 3; ++seed) {
                auto v = makeInstance(n, 3.0, seed);
                long long bp = 0, dpP = 0;
                double bms = medianMs(n >= 18 ? 1 : min(reps, 3), [&] { bp = bruteForce(v, 1).profit; });
                double dms = medianMs(reps * 20, [&] { dpP = dpWeightedInterval(v).profit; });
                out << n << "," << seed << "," << bms << "," << dms << "," << (bp == dpP ? 1 : 0) << "\n";
                if (bp != dpP) { cerr << "MISMATCH DP vs brute at n=" << n << "\n"; exit(1); }
            }
    }
    progress("H1b: DP scaling");
    {
        ofstream out(dir + "/h1_dp_scaling.csv");
        out << "n,dp_ms\n";
        vector<int> ns = quick ? vector<int>{1000, 10000, 100000} : vector<int>{1000, 3000, 10000, 30000, 100000, 300000, 1000000};
        for (int n : ns) {
            auto v = makeInstance(n, 4.0, 1);
            double ms = medianMs(max(3, reps / 2), [&] { sink = sink + dpWeightedInterval(v).profit; });
            out << n << "," << ms << "\n";
        }
    }
    progress("H1c: greedy quality vs DP optimum (k=1)");
    {
        ofstream out(dir + "/h1_greedy_quality.csv");
        out << "density,seed,rule,ratio\n";
        int n = quick ? 300 : 1000, trials = quick ? 8 : 30;
        for (double d : {1.0, 2.0, 4.0, 8.0, 16.0})
            for (int seed = 1; seed <= trials; ++seed) {
                auto v = makeInstance(n, d, 1000 + seed);
                double opt = (double)dpWeightedInterval(v).profit;
                out << d << "," << seed << ",earliest_finish," << greedyEarliestFinish(v, 1).profit / opt << "\n";
                out << d << "," << seed << ",highest_profit," << greedyHighestProfit(v, 1).profit / opt << "\n";
                out << d << "," << seed << ",profit_per_duration," << greedyProfitPerDuration(v, 1).profit / opt << "\n";
            }
    }
}

// ------------------------------------------------------------------ H2
static void expH2(const string& dir, int reps, bool quick) {
    progress("H2: sweep line vs pairwise");
    ofstream out(dir + "/h2_sweep.csv");
    out << "family,n,density,m,sweep_conc_ms,naive_conc_ms,sweep_graph_ms,naive_graph_ms\n";
    int naiveCap = quick ? 5000 : 20000;
    auto row = [&](const string& family, int n, double density) {
        auto v = makeInstance(n, density, 1);
        Graph g = buildConflictGraph(v);
        long long m = countEdges(g);
        double sc = medianMs(reps, [&] { sink = sink + maxConcurrencyAll(v); });
        double sg = medianMs(reps, [&] { Graph h = buildConflictGraph(v); sink = sink + (long long)h.size(); });
        string nc = "", ng = "";
        if (n <= naiveCap) {
            int a = 0;
            nc = to_string(medianMs(max(1, reps / 2), [&] { a = maxConcNaive(v); }));
            if (a != maxConcurrencyAll(v)) { cerr << "MISMATCH concurrency at n=" << n << "\n"; exit(1); }
            ng = to_string(medianMs(max(1, reps / 2), [&] { Graph h = buildConflictGraphNaive(v); sink = sink + (long long)h.size(); }));
            if (buildConflictGraphNaive(v) != g) { cerr << "MISMATCH graph at n=" << n << "\n"; exit(1); }
        }
        out << family << "," << n << "," << density << "," << m << "," << sc << "," << nc << "," << sg << "," << ng << "\n";
    };
    vector<int> sparse = quick ? vector<int>{200, 1000, 5000, 20000} : vector<int>{200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000};
    for (int n : sparse) row("sparse", n, 4.0);
    vector<int> dense = quick ? vector<int>{200, 500, 1000} : vector<int>{200, 500, 1000, 2000, 4000};
    for (int n : dense) row("dense", n, n / 4.0);  // m grows ~ n^2 / 8: output itself is quadratic
}

// ------------------------------------------------------------------ Ablation (Problem B)
struct Cfg { Order o; bool inc, bound; };

static void runAblation(ofstream& out, const string& exp, const vector<int>& ns, const vector<double>& dens,
                        const vector<long long>& Bs, int seeds, const vector<Cfg>& cfgs, long long limit) {
    for (int n : ns)
        for (double d : dens) {
            cerr << "    " << exp << " n=" << n << " density=" << d << "\n";
            for (int seed = 1; seed <= seeds; ++seed) {
                auto v = makeInstance(n, d, 5000 + seed);
                Graph g = buildConflictGraph(v);
                long long m = countEdges(g);
                for (long long B : Bs) {
                    long long incProfit = greedyIncumbentB(v, g, B).profit;
                    struct Row { Cfg c; Result r; double ms; };
                    vector<Row> rows;
                    long long ref = -1;
                    for (auto& c : cfgs) {
                        BOptions o;
                        o.order = c.o; o.greedyIncumbent = c.inc; o.useBound = c.bound; o.nodeLimit = limit;
                        Result r;
                        double ms = medianMs(1, [&] { r = branchAndBound(v, g, B, o); });
                        if (r.completed) {
                            if (ref < 0) ref = r.profit;
                            else if (ref != r.profit) { cerr << "MISMATCH in ablation (n=" << n << ", seed=" << seed << ", B=" << B << ")\n"; exit(1); }
                        }
                        rows.push_back({c, r, ms});
                    }
                    for (auto& x : rows)
                        out << exp << "," << n << "," << d << "," << B << "," << seed << "," << m << ","
                            << orderName(x.c.o) << "," << x.c.inc << "," << x.c.bound << "," << x.r.completed << ","
                            << x.r.profit << "," << ref << "," << incProfit << "," << x.r.nodes << ","
                            << x.r.pruned << "," << x.ms << "\n";
                }
            }
        }
}

static void expAblation(const string& dir, bool quick) {
    const string header = "exp,n,density,B,seed,m,order,incumbent,bound,completed,profit,optimum,inc_profit,nodes,pruned,ms\n";
    const Order orders[] = {Order::Input, Order::DegreeDesc, Order::ProfitDesc, Order::Ratio};
    progress("Ablation (small n): all 16 configurations, exhaustive baselines included");
    {
        ofstream out(dir + "/ablation_small.csv");
        out << header;
        vector<Cfg> cfgs;
        for (Order o : orders)
            for (int inc = 0; inc < 2; ++inc)
                for (int bound = 0; bound < 2; ++bound) cfgs.push_back({o, inc != 0, bound != 0});
        runAblation(out, "small", quick ? vector<int>{12, 16} : vector<int>{14, 18, 22}, {2.0, 4.0, 8.0},
                    {0, 2, 5, 10}, quick ? 3 : 5, cfgs, 50000000LL);
    }
    progress("Ablation (scale): branch-and-bound with incumbent+bound, 4 orderings, node cap");
    {
        ofstream out(dir + "/ablation_scale.csv");
        out << header;
        vector<Cfg> cfgs;
        for (Order o : orders) cfgs.push_back({o, true, true});
        runAblation(out, "scale", quick ? vector<int>{24, 30} : vector<int>{24, 28, 32, 36, 40}, {2.0, 4.0, 8.0},
                    {0, 5, 10, 20}, quick ? 3 : 5, cfgs, 5000000LL);
    }
}


// ------------------------------------------------------------------ Asymptotics (operation counts, not timings)
// p(i) = i-2 family: un-memoised recursion makes C(i) = 1 + C(i-1) + C(i-2) calls (Fibonacci growth)
static vector<Interval> chainFamily(int n) {
    vector<Interval> r;
    for (int i = 1; i <= n; ++i) r.push_back({"C" + to_string(i), 2LL * i, 2LL * i + 3, 1 + (i * 37) % 50});
    return r;
}

static void expAsym(const string& dir, bool quick) {
    progress("Asymptotics: operation counts per algorithm");
    ofstream out(dir + "/asym_ladder.csv");
    out << "problem,family,algo,n,B,density,omega,ops,states,completed\n";
    auto row = [&](const string& prob, const string& fam, const string& algo, int n, long long B, double dens,
                   int omega, long long ops, long long states, bool done) {
        out << prob << "," << fam << "," << algo << "," << n << "," << B << "," << dens << "," << omega << ","
            << ops << "," << states << "," << (done ? 1 : 0) << "\n";
    };
    // ---- Problem A, k = 1, worst-case chain family
    for (int n = 6; n <= (quick ? 16 : 20); n += 2) {
        auto v = chainFamily(n);
        Result r = bruteForce(v, 1);
        row("A", "chain", "brute", n, 0, 0, 2, r.nodes, 0, true);
    }
    for (int n = 10; n <= (quick ? 30 : 36); n += 2) {
        auto v = chainFamily(n);
        Result r = dpNaiveRecursive(v, 100000000LL);
        row("A", "chain", "dp_naive", n, 0, 0, 2, r.ops, 0, r.completed);
    }
    for (int n = 6; n <= 36; n += 2) {  // same chain family as the plain recursion, for side-by-side plots
        Result r = dpWeightedInterval(chainFamily(n));
        row("A", "chain", "dp_memo_small", n, 0, 0, 2, r.ops, 0, true);
    }
    for (int n = 10; n <= (quick ? 20 : 24); n += 2) {  // pairwise disjoint: p(i) = i-1, C(n) = 2^(n+1) - 1
        vector<Interval> v;
        for (int i = 0; i < n; ++i) v.push_back({"D" + to_string(i), 10LL * i, 10LL * i + 5, 1 + (i * 37) % 50});
        Result r = dpNaiveRecursive(v, 100000000LL);
        row("A", "disjoint", "dp_naive_disjoint", n, 0, 0, 1, r.ops, 0, r.completed);
    }
    for (int e = 10; e <= (quick ? 16 : 20); ++e) {
        int n = 1 << e;
        auto v = chainFamily(n);
        Result r = dpWeightedInterval(v);
        row("A", "chain", "dp_memo", n, 0, 0, 2, r.ops, 0, true);
    }
    // ---- max concurrency: sweep line vs pairwise (random, density 4)
    for (int e = 8; e <= (quick ? 12 : 20); ++e) {
        int n = 1 << e;
        auto v = makeInstance(n, 4.0, 1);
        long long so = 0, po = 0;
        int a = maxConcurrencyAll(v, &so);
        row("conc", "random", "sweep", n, 0, 4.0, a, so, 0, true);
        if (e <= (quick ? 11 : 14)) {
            int b = maxConcurrencyPairwise(v, &po);
            if (a != b) { cerr << "MISMATCH concurrency in asym\n"; exit(1); }
            row("conc", "random", "pairwise", n, 0, 4.0, a, po, 0, true);
        }
    }
    // ---- Problem B, fixed budget, random density 2
    const long long Bfix = 3;
    for (int n = 12; n <= (quick ? 28 : 36); n += 4) {
        auto v = makeInstance(n, 2.0, 1);
        Graph g = buildConflictGraph(v);
        int omega = maxConcurrencyAll(v);
        BOptions plain; plain.nodeLimit = 20000000LL;
        BOptions full; full.order = Order::DegreeDesc; full.greedyIncumbent = true; full.useBound = true; full.nodeLimit = 20000000LL;
        Result a = branchAndBound(v, g, Bfix, plain), b = branchAndBound(v, g, Bfix, full), c = dpSweepB(v, Bfix);
        if ((a.completed && a.profit != c.profit) || (b.completed && b.profit != c.profit)) { cerr << "MISMATCH in asym (B)\n"; exit(1); }
        row("B", "random", "backtrack", n, Bfix, 2.0, omega, a.nodes, a.nodes, a.completed);
        row("B", "random", "bnb", n, Bfix, 2.0, omega, b.nodes, b.nodes, b.completed);
        row("B", "random", "dp_sweep", n, Bfix, 2.0, omega, c.ops, c.nodes, true);
    }
    for (int e = 6; e <= (quick ? 10 : 13); ++e) {
        int n = 1 << e;
        auto v = makeInstance(n, 2.0, 1);
        int omega = maxConcurrencyAll(v);
        Result c = dpSweepB(v, Bfix);
        row("B", "random", "dp_sweep", n, Bfix, 2.0, omega, c.ops, c.nodes, true);
        if (e <= (quick ? 9 : 11)) {
            Result d = dpSweepB(v, Bfix, DpBOptions{false, true});
            if (d.profit != c.profit) { cerr << "MISMATCH split/unsplit in asym\n"; exit(1); }
            row("B", "random", "dp_sweep_nosplit", n, Bfix, 2.0, omega, d.ops, d.nodes, true);
        }
    }
    // ---- Problem B: dependence on the budget B and on the overlap omega (n fixed)
    {
        const int n = quick ? 800 : 2000;
        auto v = makeInstance(n, 3.0, 1);
        int omega = maxConcurrencyAll(v);
        for (long long B : {0, 1, 2, 3, 4, 6, 8, 12, 16, 24}) {
            Result r = dpSweepB(v, B);
            row("Bscale", "random", "dp_sweep", n, B, 3.0, omega, r.ops, r.nodes, true);
        }
        for (double d : {1.0, 2.0, 4.0, 8.0, 16.0}) {
            auto w = makeInstance(n, d, 1);
            Result r = dpSweepB(w, 4);
            row("omegascale", "random", "dp_sweep", n, 4, d, maxConcurrencyAll(w), r.ops, r.nodes, true);
        }
    }
}

// ------------------------------------------------------------------ Min-cost flow (Problem A, general k)
static void expFlow(const string& dir, bool quick) {
    progress("Flow: exact scheduling for general k");
    {
        ofstream out(dir + "/flow_vs_brute.csv");
        out << "n,k,brute_ops,flow_ops,profit_match\n";
        for (int n = 8; n <= (quick ? 16 : 20); n += 2) {
            auto v = makeInstance(n, 4.0, 1);
            Result b = bruteForce(v, 2), f = flowSchedule(v, 2);
            if (b.profit != f.profit) { cerr << "MISMATCH flow vs brute at n=" << n << "\n"; exit(1); }
            out << n << ",2," << b.nodes << "," << f.ops << ",1\n";
        }
    }
    {
        ofstream out(dir + "/flow_scaling.csv");
        out << "k,n,omega,ops,augmentations,ms\n";
        for (int k : {1, 2, 4, 8})
            for (int e = 10; e <= (quick ? 13 : 17); ++e) {
                int n = 1 << e;
                auto v = makeInstance(n, 4.0, 1);
                Result r;
                double ms = medianMs(3, [&] { r = flowSchedule(v, k); });
                if (k == 1 && r.profit != dpWeightedInterval(v).profit) { cerr << "MISMATCH flow vs DP at n=" << n << "\n"; exit(1); }
                out << k << "," << n << "," << maxConcurrencyAll(v) << "," << r.ops << "," << r.nodes << "," << ms << "\n";
            }
    }
    {
        ofstream out(dir + "/flow_k.csv");
        out << "n,omega,k,ops,augmentations,profit\n";
        int n = quick ? 4000 : 20000;
        auto v = makeInstance(n, 8.0, 1);
        int omega = maxConcurrencyAll(v);
        for (int k = 1; k <= omega + 4; ++k) {
            Result r = flowSchedule(v, k);
            out << n << "," << omega << "," << k << "," << r.ops << "," << r.nodes << "," << r.profit << "\n";
        }
    }
    {
        ofstream out(dir + "/flow_greedy.csv");
        out << "density,k,seed,rule,ratio\n";
        int n = quick ? 300 : 1000, seeds = quick ? 5 : 20;
        for (double d : {2.0, 4.0, 8.0, 16.0})
            for (int k : {1, 2, 4, 8})
                for (int seed = 1; seed <= seeds; ++seed) {
                    auto v = makeInstance(n, d, 9000 + seed);
                    double opt = (double)flowSchedule(v, k).profit;
                    out << d << "," << k << "," << seed << ",earliest_finish," << greedyEarliestFinish(v, k).profit / opt << "\n";
                    out << d << "," << k << "," << seed << ",highest_profit," << greedyHighestProfit(v, k).profit / opt << "\n";
                    out << d << "," << k << "," << seed << ",profit_per_duration," << greedyProfitPerDuration(v, k).profit / opt << "\n";
                }
    }
}

int main(int argc, char** argv) {
    map<string, string> a;
    bool quick = false;
    for (int i = 1; i < argc; ++i) {
        string k = argv[i];
        if (k == "--quick") { quick = true; continue; }
        if (i + 1 < argc) a[k] = argv[++i];
    }
    string exp = a.count("--exp") ? a["--exp"] : "all";
    string dir = a.count("--out") ? a["--out"] : "experiments/results";
    int reps = 5;
    try { if (a.count("--reps")) reps = stoi(a["--reps"]); } catch (...) { cerr << "invalid --reps\n"; return 2; }
    if (exp != "all" && exp != "h1" && exp != "h2" && exp != "ablation" && exp != "asym" && exp != "flow") { cerr << "unknown --exp\n"; return 2; }
    fs::create_directories(dir);
    cerr << "bench: exp=" << exp << " out=" << dir << " reps=" << reps << (quick ? " (quick)" : "") << "\n";
    if (exp == "all" || exp == "h1") expH1(dir, reps, quick);
    if (exp == "all" || exp == "h2") expH2(dir, reps, quick);
    if (exp == "all" || exp == "ablation") expAblation(dir, quick);
    if (exp == "all" || exp == "asym") expAsym(dir, quick);
    if (exp == "all" || exp == "flow") expFlow(dir, quick);
    cerr << "done. CSV files in " << dir << "\n";
    return 0;
}
