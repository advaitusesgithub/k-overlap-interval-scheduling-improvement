// main.cpp : CLI for the k-Overlap Interval Scheduling engine
// Usage: engine --mode A --algo <name> --k <int> --input <file.csv>
//   algos (mode A): greedy_finish | greedy_profit | greedy_ratio | brute | dp
#include <chrono>
#include <iostream>
#include <map>
#include <string>
#include "algorithms.h"

static std::string jsonEscape(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += c; }
        else if (c == '\n') o += "\\n";
        else o += c;
    }
    return o;
}

static int fail(const std::string& msg, int code) {
    std::cout << "{\"error\": \"" << jsonEscape(msg) << "\"}\n";
    return code;
}

int main(int argc, char** argv) {
    std::map<std::string, std::string> a;
    for (int i = 1; i + 1 < argc; i += 2) a[argv[i]] = argv[i + 1];
    if (!a.count("--mode") || !a.count("--algo") || !a.count("--input"))
        return fail("usage: engine --mode A --algo <name> --k <int> --input <file.csv>", 2);

    int k = 1;
    try { if (a.count("--k")) k = std::stoi(a["--k"]); } catch (...) { return fail("invalid --k", 2); }
    if (k < 1) return fail("k must be >= 1", 2);
    if (a["--mode"] != "A") return fail("mode B not implemented yet", 2);

    std::vector<Interval> v;
    try { v = parseCSVFile(a["--input"]); } catch (const std::exception& e) { return fail(e.what(), 1); }

    const std::string algo = a["--algo"];
    Result r;
    auto t0 = std::chrono::steady_clock::now();
    try {
        if (algo == "greedy_finish") r = greedyEarliestFinish(v, k);
        else if (algo == "greedy_profit") r = greedyHighestProfit(v, k);
        else if (algo == "greedy_ratio") r = greedyProfitPerDuration(v, k);
        else if (algo == "brute") r = bruteForce(v, k);
        else if (algo == "dp") {
            if (k != 1) return fail("dp is exact only for k = 1", 2);
            r = dpWeightedInterval(v);
        } else return fail("unknown algo '" + algo + "'", 2);
    } catch (const std::exception& e) { return fail(e.what(), 1); }
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    std::cout << "{\n  \"mode\": \"A\",\n  \"algo\": \"" << algo << "\",\n  \"k\": " << k
              << ",\n  \"n\": " << v.size() << ",\n  \"total_profit\": " << r.profit
              << ",\n  \"selected\": [";
    for (size_t i = 0; i < r.selected.size(); ++i)
        std::cout << (i ? ", " : "") << "\"" << jsonEscape(v[r.selected[i]].id) << "\"";
    std::cout << "],\n  \"max_concurrency\": " << maxConcurrency(v, r.selected)
              << ",\n  \"feasible\": " << (isFeasibleK(v, r.selected, k) ? "true" : "false")
              << ",\n  \"nodes\": " << r.nodes << ",\n  \"runtime_ms\": " << ms << "\n}\n";
    return 0;
}
