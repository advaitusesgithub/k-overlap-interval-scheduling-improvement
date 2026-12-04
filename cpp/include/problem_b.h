// problem_b.h : Problem B (conflict-bounded selection): conflict graph + exact solvers
#pragma once
#include <string>
#include <vector>
#include "algorithms.h"

using Graph = std::vector<std::vector<int>>;  // adjacency lists, each sorted ascending

// ---- conflict_graph.cpp ----
Graph buildConflictGraph(const std::vector<Interval>& v);       // sweep line, O(n log n + m)
Graph buildConflictGraphNaive(const std::vector<Interval>& v);  // O(n^2) reference
long long countEdges(const Graph& g);                           // m
// Independent checker: number of overlapping pairs inside `subset` (pairwise on intervals).
long long countConflicts(const std::vector<Interval>& v, const std::vector<int>& subset);

// ---- search_b.cpp ----
enum class Order { Input, DegreeDesc, ProfitDesc, Ratio };  // Ratio = profit / (1 + degree)
bool parseOrder(const std::string& name, Order& out);       // input|degree|profit|ratio
const char* orderName(Order o);

struct BOptions {
    Order order = Order::Input;
    bool greedyIncumbent = false;  // seed bestProfit with a greedy feasible solution
    bool useBound = false;         // prune with admissible bound: profit + remaining <= best
    long long nodeLimit = 0;       // 0 = unlimited; otherwise stop after this many nodes (completed=false)
};

// Greedy feasible selection for budget B (profit/(1+degree) order). Heuristic, not exact.
Result greedyIncumbentB(const std::vector<Interval>& v, const Graph& g, long long B);
// Exact solvers. All return an optimal selection; they differ only in search effort.
Result backtrackStandard(const std::vector<Interval>& v, const Graph& g, long long B,
                         Order order = Order::Input);  // plain include/exclude search
Result branchAndBound(const std::vector<Interval>& v, const Graph& g, long long B, const BOptions& opt);
Result bruteForceB(const std::vector<Interval>& v, const Graph& g, long long B);  // n <= 25
