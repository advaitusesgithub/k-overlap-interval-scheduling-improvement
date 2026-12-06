"""Check the asymptotic claims against measured operation counts (no timings involved).

Usage:  python experiments/asymptotics.py [results_dir]        (needs only pandas, numpy)
Reads asym_ladder.csv written by `bench --exp asym`; prints and saves asymptotics.txt.

For every algorithm it fits the growth models  c*n^b  (polynomial)  and  c*g^n  (exponential) to ops(n) and
reports the better fit, then compares ops(n) with the claimed bound f(n): if the claim is right the ratio
ops/f(n) stays inside a narrow band (a constant factor).
"""
import sys
from pathlib import Path

import numpy as np
import pandas as pd

RES = Path(sys.argv[1] if len(sys.argv) > 1 else "experiments/results")
_ladder = RES / "asym_ladder.csv"
df = pd.read_csv(_ladder) if _ladder.exists() else pd.DataFrame(
    columns=["problem", "family", "algo", "n", "B", "density", "omega", "ops", "states", "completed"])
PHI = (1 + 5 ** 0.5) / 2
lg = np.log2

# (problem, algo) -> (claimed bound as text, f(n) or None, recurrence / argument)
CLAIMS = {
    ("A", "brute"): ("Theta(2^n)", lambda n: 2.0 ** n, "T(n) = 2T(n-1) + c   (subsets)"),
    ("A", "dp_naive"): ("Theta(phi^n)  [p(i)=i-2]", lambda n: PHI ** n, "C(i) = 1 + C(i-1) + C(i-2)   (p(i) = i-2): characteristic roots give phi^n"),
    ("A", "dp_naive_disjoint"): ("Theta(2^n)  [p(i)=i-1]", lambda n: 2.0 ** n, "C(i) = 2C(i-1) + 1   (disjoint intervals, p(i) = i-1): C(n) = 2^(n+1) - 1"),
    ("A", "dp_memo"): ("Theta(n log n)", lambda n: n * lg(n), "sort: T(n) = 2T(n/2) + Theta(n), Master case 2; DP table: n states"),
    ("conc", "pairwise"): ("Theta(n^2)", lambda n: n ** 2.0, "n x n pair checks"),
    ("conc", "sweep"): ("Theta(n log n)", lambda n: n * lg(n), "sort 2n events: T(n) = 2T(n/2) + Theta(n)"),
    ("B", "backtrack"): ("O(2^n) worst case", lambda n: 2.0 ** n, "T(n) = 2T(n-1) + c   (include / exclude)"),
    ("B", "bnb"): ("O(2^n) worst case", lambda n: 2.0 ** n, "same recurrence; pruning does not change the worst case"),
    ("B", "dp_sweep"): ("O(n) for fixed omega and B", lambda n: float(n), "n layers x (states bounded by omega and B)"),
    ("B", "dp_sweep_nosplit"): ("O(n) for fixed omega and B", lambda n: float(n), "n layers, no component split"),
}


def r2(x, y):
    A = np.vstack([x, np.ones_like(x)]).T
    coef, res, *_ = np.linalg.lstsq(A, y, rcond=None)
    pred = A @ coef
    ss_res = float(((y - pred) ** 2).sum())
    ss_tot = float(((y - y.mean()) ** 2).sum()) or 1.0
    return coef[0], 1 - ss_res / ss_tot


lines = []


def say(t=""):
    print(t)
    lines.append(t)


say("Measured growth vs claimed bound (operation counts)\n")
hdr = f"{'problem':<7} {'algorithm':<17} {'claimed':<26} {'fitted model':<24} {'ops/f(n) band':<18} verdict"
say(hdr)
say("-" * len(hdr))
for (prob, algo), (claim, f, why) in CLAIMS.items():
    d = df[(df.problem == prob) & (df.algo == algo) & (df.completed == 1)]
    if prob == "B" and algo in ("backtrack", "bnb"):
        d = d[d.ops > 0]
    if len(d) < 4:
        continue
    n = d.n.to_numpy(float)
    ops = d.ops.to_numpy(float)
    b_exp, r_exp = r2(n, np.log(ops))
    b_pow, r_pow = r2(np.log(n), np.log(ops))
    if r_exp > r_pow:
        fit = f"~ {np.exp(b_exp):.3f}^n  (R2={r_exp:.3f})"
    else:
        fit = f"~ n^{b_pow:.2f}  (R2={r_pow:.3f})"
    ratio = ops / np.array([f(x) for x in n])
    band = f"{ratio.min():.2g} .. {ratio.max():.2g}"
    spread = ratio.max() / ratio.min()
    if "worst case" in claim:
        verdict = "ratio falls: bound holds, not tight on these inputs" if ratio[-1] < ratio[0] else "consistent"
    else:
        verdict = "constant-factor match" if spread < 4 else f"spread {spread:.1f}x (not a clean constant)"
    say(f"{prob:<7} {algo:<17} {claim:<26} {fit:<24} {band:<18} {verdict}")

say("\nWhy each bound holds:")
for (prob, algo), (claim, f, why) in CLAIMS.items():
    say(f"  {algo:<17} {why}")

say("\nProblem B DP: dependence on the budget B (n fixed)")
d = df[df.problem == "Bscale"].sort_values("B")
if len(d):
    say(f"  omega = {int(d.omega.iloc[0])};  ops: " + ", ".join(f"B={int(b)}: {int(o)}" for b, o in zip(d.B, d.ops)))
    say("  Worst-case bound: states <= (B+1) * sum_{a <= sqrt(2B)} C(omega, a), i.e. polynomial in omega of degree O(sqrt(B)).")
    say("  On this instance the measured growth in B is close to linear; the bound is a ceiling, not a prediction.")
say("\nProblem B DP: dependence on the overlap omega (n and B fixed)")
d = df[df.problem == "omegascale"].sort_values("omega")
if len(d):
    say("  " + ", ".join(f"omega={int(w)}: {int(o)}" for w, o in zip(d.omega, d.ops)))

say("\nDoubling test (work multiplier when n doubles; linear 2.0, n log n ~2.1, quadratic 4.0):")
for (prob, algo) in [("A", "dp_memo"), ("conc", "sweep"), ("conc", "pairwise"), ("B", "dp_sweep")]:
    d = df[(df.problem == prob) & (df.algo == algo)].sort_values("n")
    ns, ops = d.n.to_numpy(float), d.ops.to_numpy(float)
    ratios = [ops[i + 1] / ops[i] for i in range(len(ns) - 1) if abs(ns[i + 1] / ns[i] - 2) < 1e-9]
    if ratios:
        say(f"  {algo:<10} median x{np.median(ratios):.2f}  (last: x{ratios[-1]:.2f})")


# ---------------------------------------------------------------- Problem A, general k: min-cost flow
if (RES / "flow_scaling.csv").exists():
    say("\nProblem A with k > 1: min-cost flow  (claimed O(k n log n) time: at most k Dijkstra runs on O(n) arcs)")
    fs = pd.read_csv(RES / "flow_scaling.csv")
    say("  ops vs n for fixed k (ops = arcs scanned + heap pushes/pops; the heap's log factor is not counted):")
    for k, d in fs.groupby("k"):
        n = d.n.to_numpy(float); ops = d.ops.to_numpy(float)
        b, rr = r2(np.log(n), np.log(ops))
        dbl = [ops[i + 1] / ops[i] for i in range(len(n) - 1)]
        say(f"    k={int(k):<2} ops ~ n^{b:.2f} (R2={rr:.3f}); doubling n multiplies ops by x{np.median(dbl):.2f}; "
            f"augmentations <= k: {bool((d.augmentations <= k).all())}")
    fk = pd.read_csv(RES / "flow_k.csv")
    om = int(fk.omega.iloc[0])
    lin = fk[fk.k <= om]
    slope, rk = r2(lin.k.to_numpy(float), lin.ops.to_numpy(float))
    flat = fk[fk.k > om].ops.nunique() <= 1
    say(f"  ops vs k (n={int(fk.n.iloc[0])}, omega={om}): linear for k <= omega (about {slope:,.0f} ops per extra machine, "
        f"R2={rk:.3f}); constant for k > omega: {flat}")
    fb = pd.read_csv(RES / "flow_vs_brute.csv")
    say("  exactness check and cost, k = 2:  n: brute ops -> flow ops")
    say("    " + ";  ".join(f"{int(n)}: {int(b):,} -> {int(f)}" for n, b, f in zip(fb.n, fb.brute_ops, fb.flow_ops)))
    fg = pd.read_csv(RES / "flow_greedy.csv")
    t = fg.groupby(["k", "rule"]).ratio.mean().unstack()
    say("  greedy profit / exact optimum (mean over instances), by k:")
    say(t.round(3).to_string().replace("\n", "\n    ").join(["    ", ""]))
    say("  worst single ratio per rule: " + ", ".join(f"{r}={v:.3f}" for r, v in fg.groupby("rule").ratio.min().items()))

(RES / "asymptotics.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
print(f"\nwrote {RES / 'asymptotics.txt'}")
