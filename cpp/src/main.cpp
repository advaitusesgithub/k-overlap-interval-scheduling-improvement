// main.cpp : CLI for the k-Overlap Interval Scheduling engine
// Mode A: engine --mode A --algo greedy_finish|greedy_profit|greedy_ratio|brute|dp --k <int> --input f.csv
// Mode B: engine --mode B --algo backtrack|bnb|brute --B <int> --input f.csv
//           [--order input|degree|profit|ratio] [--incumbent 0|1] [--bound 0|1] [--limit <max nodes>]
//   bnb defaults: --order degree --incumbent 1 --bound 1;  backtrack defaults: --order input
#include <chrono>
#include <iostream>
#include <map>
#include <string>
#include "algorithms.h"
#include "problem_b.h"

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
static double msSince(std::chrono::steady_clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}
static void printSelected(const std::vector<Interval>& v, const Result& r) {
    std::cout << "  \"selected\": [";
    for (size_t i = 0; i < r.selected.size(); ++i)
        std::cout << (i ? ", " : "") << "\"" << jsonEscape(v[r.selected[i]].id) << "\"";
    std::cout << "],\n";
}

int main(int argc, char** argv) {
    std::map<std::string, std::string> a;
    for (int i = 1; i + 1 < argc; i += 2) a[argv[i]] = argv[i + 1];
    if (!a.count("--mode") || !a.count("--algo") || !a.count("--input"))
        return fail("usage: engine --mode A|B --algo <name> --k <int> | --B <int> --input <file.csv>", 2);
    const std::string mode = a["--mode"], algo = a["--algo"];
    if (mode != "A" && mode != "B") return fail("mode must be A or B", 2);

    std::vector<Interval> v;
    try { v = parseCSVFile(a["--input"]); } catch (const std::exception& e) { return fail(e.what(), 1); }

    if (mode == "A") {
        int k = 1;
        try { if (a.count("--k")) k = std::stoi(a["--k"]); } catch (...) { return fail("invalid --k", 2); }
        if (k < 1) return fail("k must be >= 1", 2);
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
            } else return fail("unknown algo '" + algo + "' for mode A", 2);
        } catch (const std::exception& e) { return fail(e.what(), 1); }
        double ms = msSince(t0);
        std::cout << "{\n  \"mode\": \"A\",\n  \"algo\": \"" << algo << "\",\n  \"k\": " << k
                  << ",\n  \"n\": " << v.size() << ",\n  \"total_profit\": " << r.profit << ",\n";
        printSelected(v, r);
        std::cout << "  \"max_concurrency\": " << maxConcurrency(v, r.selected)
                  << ",\n  \"feasible\": " << (isFeasibleK(v, r.selected, k) ? "true" : "false")
                  << ",\n  \"nodes\": " << r.nodes << ",\n  \"runtime_ms\": " << ms << "\n}\n";
        return 0;
    }

    // ---- Mode B ----
    long long B = 0;
    if (!a.count("--B")) return fail("mode B requires --B <int>", 2);
    try { B = std::stoll(a["--B"]); } catch (...) { return fail("invalid --B", 2); }
    if (B < 0) return fail("B must be >= 0", 2);

    auto g0 = std::chrono::steady_clock::now();
    Graph g = buildConflictGraph(v);
    double graphMs = msSince(g0);

    Order order = (algo == "bnb") ? Order::DegreeDesc : Order::Input;
    if (a.count("--order") && !parseOrder(a["--order"], order))
        return fail("--order must be input|degree|profit|ratio", 2);
    BOptions opt;
    opt.order = order;
    if (algo == "bnb") { opt.greedyIncumbent = true; opt.useBound = true; }
    if (algo == "bnb" && a.count("--incumbent")) opt.greedyIncumbent = (a["--incumbent"] != "0");
    if (algo == "bnb" && a.count("--bound")) opt.useBound = (a["--bound"] != "0");
    if (a.count("--limit")) {
        try { opt.nodeLimit = std::stoll(a["--limit"]); } catch (...) { return fail("invalid --limit", 2); }
    }

    Result r;
    auto t0 = std::chrono::steady_clock::now();
    try {
        if (algo == "backtrack" || algo == "bnb") r = branchAndBound(v, g, B, opt);
        else if (algo == "brute") r = bruteForceB(v, g, B);
        else return fail("unknown algo '" + algo + "' for mode B", 2);
    } catch (const std::exception& e) { return fail(e.what(), 1); }
    double ms = msSince(t0);

    long long conflicts = countConflicts(v, r.selected);
    std::cout << "{\n  \"mode\": \"B\",\n  \"algo\": \"" << algo << "\",\n  \"B\": " << B
              << ",\n  \"n\": " << v.size() << ",\n  \"conflict_edges\": " << countEdges(g)
              << ",\n  \"order\": \"" << (algo == "brute" ? "-" : orderName(order))
              << "\",\n  \"total_profit\": " << r.profit << ",\n";
    printSelected(v, r);
    std::cout << "  \"conflicts_used\": " << conflicts
              << ",\n  \"feasible\": " << (conflicts <= B ? "true" : "false")
              << ",\n  \"completed\": " << (r.completed ? "true" : "false")
              << ",\n  \"nodes\": " << r.nodes << ",\n  \"pruned\": " << r.pruned
              << ",\n  \"graph_ms\": " << graphMs << ",\n  \"runtime_ms\": " << ms << "\n}\n";
    return 0;
}
