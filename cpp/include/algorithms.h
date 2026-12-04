// algorithms.h : declarations for Problem A (bounded overlap) algorithms
#pragma once
#include <vector>
#include "interval.h"

struct Result {
    std::vector<int> selected;  // indices into the input vector, ascending
    long long profit = 0;
    long long nodes = 0;   // search nodes visited (Problem B solvers)
    long long pruned = 0;  // branches cut by the upper bound (Problem B solvers)
    bool completed = true; // false if a node limit stopped the search early (profit is then only a lower bound)
};

// ---- sweep_line.cpp ----
long long totalProfit(const std::vector<Interval>& v, const std::vector<int>& subset);
// Max number of simultaneously active intervals among `subset`. O(m log m).
int maxConcurrency(const std::vector<Interval>& v, const std::vector<int>& subset);
int maxConcurrencyAll(const std::vector<Interval>& v);
// Independent feasibility check for Problem A: concurrency <= k.
bool isFeasibleK(const std::vector<Interval>& v, const std::vector<int>& subset, int k);

// ---- greedy.cpp ----  (heuristics: feasible for any k >= 1, NOT optimal in general)
Result greedyEarliestFinish(const std::vector<Interval>& v, int k);
Result greedyHighestProfit(const std::vector<Interval>& v, int k);
Result greedyProfitPerDuration(const std::vector<Interval>& v, int k);

// ---- brute_force.cpp ----  exact for any k, but O(n * 2^n); requires n <= 25
Result bruteForce(const std::vector<Interval>& v, int k);

// ---- dp.cpp ----  exact for k = 1 only, O(n log n)
Result dpWeightedInterval(const std::vector<Interval>& v);
