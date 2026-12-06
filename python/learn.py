"""Content for the Learn tab (recurrences, solution methods, bounds) and the measured verdicts
computed from the benchmark CSVs. Pure data and small numeric fits; no scheduling logic."""
from __future__ import annotations

from pathlib import Path

import numpy as np
import pandas as pd

COMPLEXITY = {
    ("A", "greedy_finish"): "heuristic, polynomial",
    ("A", "greedy_profit"): "heuristic, polynomial",
    ("A", "greedy_ratio"): "heuristic, polynomial",
    ("A", "dp"): "Θ(n log n)",
    ("A", "flow"): "O(k·n log n)",
    ("A", "dp_naive"): "exponential",
    ("A", "brute"): "O(n·2ⁿ)",
    ("B", "backtrack"): "O(2ⁿ) worst case",
    ("B", "bnb"): "O(2ⁿ) worst case",
    ("B", "dp_sweep"): "O(n·B·ω·S(ω,B))",
    ("B", "brute"): "O(n·2ⁿ)",
}

# problem key -> (heading, [rung, ...]); a rung is one step of the improvement ladder
LADDERS = {
    "A1": ("Problem A, k = 1: maximum-profit set with no overlap", [
        dict(key="brute", title="1. Brute force", unit="Units I and IV (enumeration)",
             idea="Try every subset and keep the best feasible one.",
             latex=[r"T(n) = 2\,T(n-1) + c"],
             solve="Unroll the recurrence n times: T(n) = c(2ⁿ − 1). Each subset also needs an O(n) validity check, "
                   "which gives O(n·2ⁿ) overall.",
             bound=r"\Theta(2^n)", measured=["brute"]),
        dict(key="dp_naive", title="2. Plain recursion on the optimal-substructure recurrence", unit="Units II and III",
             idea="Use OPT(i) = max(OPT(i−1), wᵢ + OPT(p(i))) but recompute every subproblem.",
             latex=[r"C(i) = 1 + C(i-1) + C(p(i))",
                    r"p(i)=i-1:\;\; C(i)=2\,C(i-1)+1 \;\Rightarrow\; C(n)=2^{n+1}-1",
                    r"p(i)=i-2:\;\; C(i)=C(i-1)+C(i-2)+1 \;\Rightarrow\; \Theta(\varphi^{\,n}),\;\varphi\approx 1.618"],
             solve="The call tree reaches the same prefix once for every path that leads to it. Disjoint intervals "
                   "unroll exactly like subsets; the p(i) = i−2 family is a Fibonacci recurrence, solved by its "
                   "characteristic equation x² = x + 1.",
             bound=r"\text{exponential}\quad(\Theta(2^n)\text{ in the worst case})",
             measured=["dp_naive_disjoint", "dp_naive"]),
        dict(key="dp_memo", title="3. Memoised dynamic programming", unit="Unit III (dynamic programming), Unit II (Master theorem)",
             idea="Solve each prefix OPT(i) once and store it.",
             latex=[r"OPT(i) = \max\bigl(OPT(i-1),\; w_i + OPT(p(i))\bigr)",
                    r"T_{\mathrm{sort}}(n) = 2\,T_{\mathrm{sort}}(n/2) + \Theta(n)"],
             solve="There are n subproblems and each costs O(1) once p(i) is known. p(i) comes from a binary search, "
                   "O(log n) each. Sorting by finish time: Master theorem case 2 (a = b = 2, f(n) = Θ(n^(log_b a))) "
                   "gives Θ(n log n). The total is dominated by the sort.",
             bound=r"\Theta(n\log n)", measured=["dp_memo"]),
    ]),
    "Ak": ("Problem A, general k: at most k intervals active at once", [
        dict(key="greedy", title="1. Greedy rules", unit="Unit IV (greedy)",
             idea="Sort by a rule (earliest finish, highest profit, profit per duration) and accept an interval "
                  "whenever concurrency stays at most k.",
             latex=[],
             solve="One pass after sorting, but each acceptance test scans the selected set, so our implementation is "
                   "polynomial rather than O(n log n). No rule is optimal for weighted profit.",
             bound=r"\text{polynomial, heuristic (no guarantee)}", measured=["greedy"]),
        dict(key="brute_k", title="2. Brute force", unit="Unit IV (enumeration)",
             idea="Try every subset and check its maximum concurrency.",
             latex=[r"T(n) = 2\,T(n-1) + c"],
             solve="Same recurrence as before, plus an O(n log n) sweep per subset.",
             bound=r"O(n\,2^n)", measured=["brute"]),
        dict(key="flow", title="3. Min-cost flow", unit="Unit V (network flow, integrality theorem)",
             idea="One unit of flow is one machine. A minimum-cost flow of k units selects a maximum-profit schedule.",
             latex=[r"\text{idle arc } t_i\to t_{i+1}:\ \mathrm{cap}\ k,\ \mathrm{cost}\ 0",
                    r"\text{interval arc } s_i\to f_i:\ \mathrm{cap}\ 1,\ \mathrm{cost}\ -w_i"],
             solve="Flow conservation forces exactly k units across every time slot, so at most k intervals cover it; "
                   "conversely every feasible set gives such a flow. Successive shortest paths: one pass over the DAG "
                   "for potentials, then at most k Dijkstra runs of O(n log n) each.",
             bound=r"O(n\log n + k\,n\log n)", measured=["flow"]),
    ]),
    "B": ("Problem B: at most B overlapping pairs", [
        dict(key="backtrack", title="1. Backtracking", unit="Unit IV (backtracking)",
             idea="Decide each interval in turn: include it if the conflict budget allows, or exclude it.",
             latex=[r"T(n) = 2\,T(n-1) + c"],
             solve="Two branches per interval, n levels: T(n) = c(2ⁿ − 1).",
             bound=r"O(2^n)", measured=["backtrack"]),
        dict(key="bnb", title="2. Branch-and-bound", unit="Unit IV",
             idea="The same search with a greedy starting solution, conflict-aware ordering and an upper bound "
                  "(current profit plus all remaining profit).",
             latex=[r"T(n) = 2\,T(n-1) + c\quad\text{(unchanged)}"],
             solve="Pruning only removes subtrees, so the worst-case recurrence is unchanged. The gain is measured, "
                   "not proven: fewer nodes on typical inputs.",
             bound=r"O(2^n)\ \text{worst case; fewer nodes in practice}", measured=["bnb"],
             caveat="No worst-case improvement is claimed."),
        dict(key="dp_sweep", title="3. Sweep-order dynamic programming over active sets", unit="Unit III (dynamic programming)",
             idea="Process intervals by start time. What the future needs from the past is only which selected "
                  "intervals are still active, plus the conflicts used so far.",
             latex=[r"\text{state} = (F, c):\ F=\text{finish times of selected active intervals},\ c=\text{conflicts so far}",
                    r"a \le a^{*},\quad \tfrac{a(a-1)}{2} \le B \quad\Rightarrow\quad a^{*}\approx\sqrt{2B}",
                    r"S(\omega,B)=\sum_{a\le\min(\omega,a^{*})}\binom{\omega}{a}"],
             solve="Selected active intervals all contain the current time, so they pairwise overlap: a of them already "
                   "cost a(a−1)/2 conflicts. Each of the n layers holds at most (B+1)·S(ω,B) states and a transition "
                   "costs O(ω). Gaps in time split the input into independent components whose tables are merged by a "
                   "(max,+) convolution over the budget.",
             bound=r"O\bigl(n\cdot B\cdot\omega\cdot S(\omega,B)\bigr)\quad\text{(linear in } n \text{ for fixed } \omega, B)",
             measured=["dp_sweep"],
             caveat="A parameterised result: exponential in ω when B is large, so it is not a polynomial-time "
                    "algorithm for Problem B."),
    ]),
    "S": ("Supporting: sweep line", [
        dict(key="pairwise", title="1. Pairwise comparison", unit="Unit I",
             idea="For every interval, count the intervals covering its start.",
             latex=[r"T(n) = n^2\ \text{pair checks}"],
             solve="n intervals times n comparisons.", bound=r"\Theta(n^2)", measured=["pairwise"]),
        dict(key="sweep", title="2. Sweep line", unit="Unit II (divide and conquer, Master theorem)",
             idea="Sort the 2n start and end events and scan once; ends sort before starts at equal times.",
             latex=[r"T(n) = 2\,T(n/2) + \Theta(n)"],
             solve="Master theorem case 2 for the sort, then an O(n) scan. The same idea builds the conflict graph in "
                   "O(n log n + m); the output itself can have m = Θ(n²) edges, which no algorithm can avoid.",
             bound=r"\Theta(n\log n)", measured=["sweep"]),
    ]),
}


# ----------------------------------------------------------------------------- measured verdicts
def _fit(x: np.ndarray, y: np.ndarray) -> tuple[float, float]:
    A = np.vstack([x, np.ones_like(x)]).T
    coef, *_ = np.linalg.lstsq(A, y, rcond=None)
    pred = A @ coef
    ss_tot = float(((y - y.mean()) ** 2).sum()) or 1.0
    return float(coef[0]), 1 - float(((y - pred) ** 2).sum()) / ss_tot


def _doubling(n: np.ndarray, ops: np.ndarray) -> float | None:
    r = [ops[i + 1] / ops[i] for i in range(len(n) - 1) if abs(n[i + 1] / n[i] - 2) < 1e-9]
    return float(np.median(r)) if r else None


def measured_verdicts(rd: Path) -> dict[str, str]:
    """One plain-language sentence per algorithm, computed from the operation counts."""
    out: dict[str, str] = {}
    ladder = rd / "asym_ladder.csv"
    if ladder.is_file():
        df = pd.read_csv(ladder)

        def series(prob, algo):
            d = df[(df.problem == prob) & (df.algo == algo) & (df.completed == 1) & (df.ops > 0)].sort_values("n")
            return d.n.to_numpy(float), d.ops.to_numpy(float)

        def expo(key, prob, algo, label):
            n, o = series(prob, algo)
            if len(n) >= 4:
                b, r2 = _fit(n, np.log(o))
                out[key] = f"{label}: work multiplies by {np.exp(b):.2f} for every extra interval (fit R² = {r2:.3f})."

        def power(key, prob, algo, label):
            n, o = series(prob, algo)
            if len(n) >= 4:
                b, r2 = _fit(np.log(n), np.log(o))
                d = _doubling(n, o)
                tail = f"; doubling n multiplies work by ×{d:.2f}" if d else ""
                out[key] = f"{label}: work grows like n^{b:.2f} (R² = {r2:.3f}){tail}."

        expo("brute", "A", "brute", "Measured")
        expo("dp_naive_disjoint", "A", "dp_naive_disjoint", "Measured, disjoint intervals")
        expo("dp_naive", "A", "dp_naive", "Measured, p(i) = i−2 family")
        power("dp_memo", "A", "dp_memo", "Measured")
        power("pairwise", "conc", "pairwise", "Measured")
        power("sweep", "conc", "sweep", "Measured")
        expo("backtrack", "B", "backtrack", "Measured (B = 3, random inputs)")
        expo("bnb", "B", "bnb", "Measured (B = 3, random inputs)")
        power("dp_sweep", "B", "dp_sweep", "Measured (fixed density and B)")
    fs = rd / "flow_scaling.csv"
    if fs.is_file():
        d = pd.read_csv(fs)
        d = d[d.k == 4].sort_values("n") if (d.k == 4).any() else d
        n, o = d.n.to_numpy(float), d.ops.to_numpy(float)
        if len(n) >= 4:
            b, r2 = _fit(np.log(n), np.log(o))
            dd = _doubling(n, o)
            extra = ""
            fk = rd / "flow_k.csv"
            if fk.is_file():
                kk = pd.read_csv(fk)
                extra = f" Work grows linearly in k up to the maximum overlap ω = {int(kk.omega.iloc[0])}, then stays flat."
            out["flow"] = (f"Measured (k = 4): work grows like n^{b:.2f}" + (f"; doubling n multiplies work by ×{dd:.2f}" if dd else "")
                           + f" (R² = {r2:.3f}).{extra}")
    fg = rd / "flow_greedy.csv"
    if fg.is_file():
        g = pd.read_csv(fg)
        m = g.groupby("rule").ratio.mean()
        out["greedy"] = ("Measured against the exact flow optimum: on average "
                         + ", ".join(f"{r.replace('_', ' ')} {v:.0%}" for r, v in m.items())
                         + f" of the best profit; the worst single instance reached {g.ratio.min():.0%}.")
    return out
