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

// ---- dp_b.cpp ----  exact DP for Problem B, parameterised by the overlap omega and the budget B
// Process intervals by start time. A pair (j, i) with j before i overlaps iff f_j > s_i, so including i adds
// |{selected j still active at s_i}| conflicts. Those active selected intervals form a clique, hence a(a-1)/2 <= B
// bounds their number a by aStar(B). State = (finish times of selected active intervals, conflicts used so far).
//   states per layer <= (B+1) * sum_{a <= min(omega, aStar(B))} C(omega, a)
//   time O(n * B * omega * sum_{a <= min(omega, aStar(B))} C(omega, a))   -- linear in n for fixed omega and B
// Optional hybrid reductions (both exact): split the input at time gaps into independent components and combine the
// per-component tables "best profit with <= b conflicts" by a (max,+) convolution over the budget; Pareto-prune states
// (same active set, more conflicts, no more profit). Result: ops = transitions + merge steps, nodes = states stored,
// peak = largest layer.
struct DpBOptions {
    bool splitComponents = true;
    bool pareto = true;
};
Result dpSweepB(const std::vector<Interval>& v, long long B, const DpBOptions& opt = DpBOptions());
int aStar(long long B);                          // largest a with a(a-1)/2 <= B
double activeSetBound(int omega, long long B);   // sum_{a <= min(omega, aStar(B))} C(omega, a)
