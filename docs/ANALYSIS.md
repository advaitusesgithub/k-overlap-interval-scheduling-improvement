# Asymptotic analysis: the improvement ladder

Notation: n intervals, sorted by finish time for Problem A. p(i) = number of intervals finishing at or before s_i.
omega = maximum number of intervals active at one time. m = number of overlapping pairs. B = conflict budget.

## Problem A, k = 1 (maximum-profit non-overlapping set)

| Rung | Recurrence | Solution | Bound |
|---|---|---|---|
| Brute force | T(n) = 2T(n-1) + c | unrolling: T(n) = c(2^n - 1) | Theta(2^n); O(n 2^n) with the O(n) validity check |
| Plain recursion on OPT | C(i) = 1 + C(i-1) + C(p(i)) | disjoint intervals (p(i) = i-1): C(i) = 2C(i-1) + 1, so 2^(n+1) - 1. Family p(i) = i-2: C(i) = C(i-1) + C(i-2) + 1, characteristic roots give phi^n | exponential; Theta(2^n) in the worst case |
| Memoised DP | OPT(i) = max(OPT(i-1), w_i + OPT(p(i))) | n distinct subproblems, O(1) each | Theta(n) after sorting |
| Sorting step | T(n) = 2T(n/2) + Theta(n) | Master theorem, case 2 (a = b = 2, f(n) = Theta(n^(log_b a))) | Theta(n log n) |
| Total | sort + n binary searches + n evaluations | Theta(n log n) + n O(log n) + Theta(n) | **Theta(n log n)** |

Why plain recursion is wasteful: it re-solves the same prefix OPT(j) once for every path that reaches it. Memoising
turns the 2^n call tree into n table entries. That is the exponential to polynomial step.

Correctness of the recurrence: either an optimal solution for the first i intervals skips interval i (value
OPT(i-1)), or it takes it; then every other chosen interval must finish by s_i, which are exactly the first p(i)
intervals, and the best such set has value OPT(p(i)).

## Maximum concurrency and the conflict graph

| Task | Naive | Improved |
|---|---|---|
| Max concurrency | n^2 pair checks (Theta(n^2)) | sort 2n events, T(n) = 2T(n/2) + Theta(n) = Theta(n log n), scan in O(n) |
| Conflict graph | n^2 pair checks | sweep with an active set: O(n log n + m). Output-sensitive: when m = Theta(n^2) nothing beats Omega(m) |

Ends sort before starts at equal times because intervals are half-open.

## Problem A, k > 1

Greedy gives a feasible schedule with no guarantee; brute force is exact for n <= 25. An exact polynomial algorithm
(min-cost flow, Unit V) is planned.

## Problem B (at most B overlapping pairs)

| Rung | Recurrence | Bound |
|---|---|---|
| Backtracking | T(n) = 2T(n-1) + c | O(2^n) worst case |
| Branch-and-bound | same recurrence; pruning removes subtrees | O(2^n) worst case, smaller in practice (measured only) |
| Sweep-order DP over active sets | n layers, each with a bounded number of states | **O(n * B * omega * S(omega, B))**, S(omega, B) = sum over a <= min(omega, a*) of C(omega, a), a* = largest a with a(a-1)/2 <= B |

### The sweep-order DP

Process intervals by start time. For j before i in this order, j overlaps i exactly when f_j > s_i. So including
interval i adds as many conflicts as there are selected intervals still active at s_i.

State after the i-th interval: (F, c), where F is the sorted multiset of finish times of selected intervals that are
still active and c is the number of conflicts used so far. Value: the maximum profit. Invariant: the layer holds, for
every reachable (F, c), the maximum profit over all selections of the first i intervals with exactly that state.
Future decisions depend on a prefix selection only through (F, c), so keeping the best profit per state is lossless.

Bound on the number of states. All intervals active at s_i contain the point s_i, so they pairwise overlap. If a
of them are selected they already contribute a(a-1)/2 conflicts, hence a(a-1)/2 <= c <= B and a <= a*. There are at
most S(omega, B) distinct F, c takes at most B + 1 values, and each transition costs O(omega). For fixed omega and
B the work is linear in n. a* grows like sqrt(2B), so the bound is polynomial in omega of degree O(sqrt(B)).

Hybrid reductions (both exact):
* Pareto pruning: (F, c1, p1) dominates (F, c2, p2) if c1 <= c2 and p1 >= p2, since every continuation of the second
  is also feasible for the first.
* Component splitting: overlaps never cross a time gap, so the conflict count is the sum over components. Each
  component yields a table f_c(b) = best profit with at most b conflicts, and the tables are merged by a (max,+)
  convolution over the shared budget, O(B * sum of per-component caps). Conflict-free components are always selected
  because all profits are positive. If B is at least the total number of overlapping pairs, everything is selected.

Honest limits: if omega is close to n (almost everything overlaps) and B is large, S(omega, B) is exponential and the
DP is no better than search. This is a parameterised result (exponential in omega and sqrt(B), linear in n), not a
polynomial-time algorithm for Problem B. We do not claim NP-hardness for Problem B on interval graphs; for B = 0 it is
maximum-weight independent set on an interval graph, which is polynomial.

## What the measurements show (operation counts, deterministic)

`bench --exp asym` counts primitive operations; `python experiments/asymptotics.py` fits growth models.

| Algorithm | Claimed | Measured fit | ops / f(n) |
|---|---|---|---|
| Brute force | Theta(2^n) | 2.000^n | 1 |
| Plain recursion, disjoint | Theta(2^n) | 2.000^n | 2 |
| Plain recursion, p(i) = i-2 | Theta(phi^n) | 1.618^n | 2.3 |
| Memoised DP | Theta(n log n) | n^1.09 | 1.6 to 1.7 |
| Pairwise concurrency | Theta(n^2) | n^2.00 | 1 |
| Sweep concurrency | Theta(n log n) | n^1.10 | 2.6 to 2.8 |
| Sweep-order DP (omega, B fixed) | O(n) | n^0.99 | 24 to 48 |

Doubling n multiplies the work by about 2.1 for the sort-based algorithms, 4.0 for pairwise, 2.0 for the DP.
