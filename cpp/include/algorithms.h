// algorithms.h : declarations for Problem A (bounded overlap) algorithms
#pragma once
#include <vector>
#include "interval.h"

struct Result {
    std::vector<int> selected;  // indices into the input vector, ascending
    long long profit = 0;
    long long nodes = 0;   // search nodes visited (Problem B solvers)
    long long pruned = 0;  // branches cut by the upper bound (Problem B solvers)
    long long ops = 0;     // elementary operations (comparisons / transitions), for asymptotic checks
    long long peak = 0;    // largest DP layer (number of states alive at once), Problem B DP
    bool completed = true; // false if a node limit stopped the search early (profit is then only a lower bound)
};

// ---- sweep_line.cpp ----
long long totalProfit(const std::vector<Interval>& v, const std::vector<int>& subset);
// Max number of simultaneously active intervals among `subset`. O(m log m).
// If `ops` is non-null it receives the number of elementary operations (sort comparisons + scan steps).
int maxConcurrency(const std::vector<Interval>& v, const std::vector<int>& subset, long long* ops = nullptr);
int maxConcurrencyAll(const std::vector<Interval>& v, long long* ops = nullptr);
// O(n^2) reference: for every interval count the intervals covering its start. `ops` counts the n^2 pair checks.
int maxConcurrencyPairwise(const std::vector<Interval>& v, long long* ops = nullptr);
// Independent feasibility check for Problem A: concurrency <= k.
bool isFeasibleK(const std::vector<Interval>& v, const std::vector<int>& subset, int k);

// ---- greedy.cpp ----  (heuristics: feasible for any k >= 1, NOT optimal in general)
Result greedyEarliestFinish(const std::vector<Interval>& v, int k);
Result greedyHighestProfit(const std::vector<Interval>& v, int k);
Result greedyProfitPerDuration(const std::vector<Interval>& v, int k);

// ---- brute_force.cpp ----  exact for any k, but O(n * 2^n); requires n <= 25
Result bruteForce(const std::vector<Interval>& v, int k);

// ---- dp.cpp ----  exact for k = 1 only, O(n log n); r.ops = sort comparisons + binary-search probes + n recurrence evaluations
Result dpWeightedInterval(const std::vector<Interval>& v);
// The same recurrence OPT(i) = max(OPT(i-1), w_i + OPT(p(i))) evaluated by plain recursion WITHOUT memoisation.
// Exponential: p(i) = i-1 (disjoint intervals) gives 2^n calls, p(i) = i-2 gives Fibonacci (phi^n) growth. r.ops = r.nodes = number of calls;
// stops after callLimit calls (completed = false). r.selected is not reconstructed. Requires n <= 5000.
Result dpNaiveRecursive(const std::vector<Interval>& v, long long callLimit);

// ---- flow.cpp ----  exact for ANY k >= 1: min-cost flow on the time line (Unit V)
// Nodes = distinct time points t_0 < ... < t_{T-1}. Idle arcs t_i -> t_{i+1} (capacity k, cost 0); one arc
// s_i -> f_i (capacity 1, cost -w_i) per interval. A k-unit flow t_0 -> t_{T-1} of minimum cost selects a maximum
// profit set with concurrency <= k (each flow unit is one machine). Successive shortest paths with potentials:
// initial potentials by one DAG pass, then at most k Dijkstra runs. Time O(n log n + k * n log n).
// r.nodes = number of augmentations, r.ops = arcs scanned + heap pushes + heap pops.
Result flowSchedule(const std::vector<Interval>& v, int k);
