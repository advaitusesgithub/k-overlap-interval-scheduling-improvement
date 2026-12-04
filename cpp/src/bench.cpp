// bench.cpp : experiment runner. Writes CSV files used by experiments/plot_results.py
// bench [--exp all|h1|h2|ablation] [--out experiments/results] [--reps 5] [--quick]
//   h1       : DP vs brute force, DP scaling, greedy quality vs DP optimum   (hypothesis H1)
//   h2       : sweep line vs pairwise (concurrency + conflict graph)         (hypothesis H2)
//   ablation : Problem B: incumbent x bound x ordering                        (hypotheses H3, H4)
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
    if (exp != "all" && exp != "h1" && exp != "h2" && exp != "ablation") { cerr << "unknown --exp\n"; return 2; }
    fs::create_directories(dir);
    cerr << "bench: exp=" << exp << " out=" << dir << " reps=" << reps << (quick ? " (quick)" : "") << "\n";
    if (exp == "all" || exp == "h1") expH1(dir, reps, quick);
    if (exp == "all" || exp == "h2") expH2(dir, reps, quick);
    if (exp == "all" || exp == "ablation") expAblation(dir, quick);
    cerr << "done. CSV files in " << dir << "\n";
    return 0;
}
