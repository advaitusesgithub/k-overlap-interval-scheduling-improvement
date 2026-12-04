"""Turn the CSV files written by `bench` into plots and a text summary.

Usage:  python experiments/plot_results.py [results_dir]
Needs:  pip install pandas matplotlib
Output: <results_dir>/plots/*.png and <results_dir>/summary.txt
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd

RES = Path(sys.argv[1] if len(sys.argv) > 1 else "experiments/results")
PLOTS = RES / "plots"
PLOTS.mkdir(parents=True, exist_ok=True)
summary = []


def load(name):
    p = RES / name
    if not p.exists():
        print(f"skip: {name} not found")
        return None
    return pd.read_csv(p)


def say(text=""):
    print(text)
    summary.append(text)


def save(fig, name):
    fig.tight_layout()
    fig.savefig(PLOTS / name, dpi=150)
    plt.close(fig)
    print(f"wrote {PLOTS / name}")


# ---------------------------------------------------------------- H1
d = load("h1_dp_vs_brute.csv")
if d is not None:
    say("H1a  DP vs brute force (k=1)")
    say(f"  profits matched on every instance: {bool(d.profit_match.all())}")
    g = d.groupby("n")[["brute_ms", "dp_ms"]].median()
    say(g.to_string())
    fig, ax = plt.subplots(figsize=(6, 4))
    ax.semilogy(g.index, g.brute_ms, "o-", label="brute force  O(n·2^n)")
    ax.semilogy(g.index, g.dp_ms, "s-", label="DP  O(n log n)")
    ax.set_xlabel("n (intervals)"); ax.set_ylabel("median runtime (ms, log scale)")
    ax.set_title("H1: exact DP vs exhaustive search (k = 1)"); ax.legend(); ax.grid(alpha=.3)
    save(fig, "h1_dp_vs_brute.png")

d = load("h1_dp_scaling.csv")
if d is not None:
    say("\nH1b  DP scaling")
    say(d.to_string(index=False))
    fig, ax = plt.subplots(figsize=(6, 4))
    ax.loglog(d.n, d.dp_ms, "o-", label="DP measured")
    ref = d.dp_ms.iloc[0] * (d.n * np.log2(d.n)) / (d.n.iloc[0] * np.log2(d.n.iloc[0]))
    ax.loglog(d.n, ref, "--", label="n log n (scaled to first point)")
    ax.set_xlabel("n"); ax.set_ylabel("median runtime (ms)")
    ax.set_title("H1: DP scaling (sort + binary search + recurrence)"); ax.legend(); ax.grid(alpha=.3, which="both")
    save(fig, "h1_dp_scaling.png")

d = load("h1_greedy_quality.csv")
if d is not None:
    say("\nH1c  greedy profit / DP optimum (k=1), mean over instances")
    t = d.groupby(["density", "rule"]).ratio.mean().unstack()
    say(t.round(3).to_string())
    say("  worst single ratio per rule:")
    say(d.groupby("rule").ratio.min().round(3).to_string())
    fig, ax = plt.subplots(figsize=(6.5, 4))
    for rule in t.columns:
        ax.plot(t.index, t[rule], "o-", label=rule)
    ax.axhline(1.0, color="k", lw=.8, ls=":")
    ax.set_xscale("log", base=2)
    ax.set_xlabel("overlap density (avg. intervals covering a time point)")
    ax.set_ylabel("greedy profit / optimal profit")
    ax.set_title("H1: how far are greedy heuristics from the DP optimum?"); ax.legend(); ax.grid(alpha=.3)
    save(fig, "h1_greedy_quality.png")

# ---------------------------------------------------------------- H2
d = load("h2_sweep.csv")
if d is not None:
    say("\nH2  sweep line vs pairwise (median ms)")
    say(d.to_string(index=False))
    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    sp = d[d.family == "sparse"]
    ax = axes[0]
    ax.loglog(sp.n, sp.sweep_conc_ms, "o-", label="sweep line  O(n log n)")
    ax.loglog(sp.n, sp.naive_conc_ms, "s-", label="pairwise  O(n²)")
    ax.set_title("Maximum concurrency"); ax.set_xlabel("n"); ax.set_ylabel("median runtime (ms)")
    ax.legend(); ax.grid(alpha=.3, which="both")
    ax = axes[1]
    ax.loglog(sp.n, sp.sweep_graph_ms, "o-", label="sweep, sparse (density 4)")
    ax.loglog(sp.n, sp.naive_graph_ms, "s-", label="pairwise, sparse")
    de = d[d.family == "dense"]
    ax.loglog(de.n, de.sweep_graph_ms, "^--", label="sweep, dense (m ~ n²/8)")
    ax.loglog(de.n, de.naive_graph_ms, "v--", label="pairwise, dense")
    ax.set_title("Conflict-graph construction"); ax.set_xlabel("n"); ax.set_ylabel("median runtime (ms)")
    ax.legend(); ax.grid(alpha=.3, which="both")
    fig.suptitle("H2: sweep line vs pairwise comparison")
    save(fig, "h2_sweep.png")

# ---------------------------------------------------------------- H3 / H4
s = load("ablation_small.csv")
if s is not None:
    say("\nH3/H4  Ablation, small n (exhaustive baselines included). Median search nodes.")
    s = s.copy()
    s["variant"] = s.apply(lambda r: ("incumbent+" if r.incumbent else "") + ("bound" if r.bound else "") or "plain", axis=1)
    s.loc[s.variant == "", "variant"] = "plain"
    s["variant"] = s.variant.replace({"incumbent+": "incumbent only"})
    base = s[s.order == "input"].groupby(["n", "variant"]).nodes.median().unstack()
    base = base[[c for c in ["plain", "incumbent only", "bound", "incumbent+bound"] if c in base.columns]]
    say("order=input, effect of each enhancement:")
    say(base.to_string())

    fig, ax = plt.subplots(figsize=(6.5, 4))
    for col in base.columns:
        ax.semilogy(base.index, base[col], "o-", label=col)
    ax.set_xlabel("n"); ax.set_ylabel("median nodes visited (log scale)")
    ax.set_title("H3: incumbent and bound ablation (input order)"); ax.legend(); ax.grid(alpha=.3)
    save(fig, "h3_ablation.png")

    full = s[(s.incumbent == 1) & (s.bound == 1)]
    by_order = full.groupby(["n", "order"]).nodes.median().unstack()
    say("\nincumbent+bound, effect of ordering (median nodes):")
    say(by_order.to_string())
    win = (full.groupby(["n", "density", "B", "seed", "order"]).nodes.min().unstack()
           .idxmin(axis=1).value_counts())
    say("\nbest ordering per instance (fewest nodes), counts across all small instances:")
    say(win.to_string())

    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    ax = axes[0]
    for o in by_order.columns:
        ax.semilogy(by_order.index, by_order[o], "o-", label=o)
    ax.set_xlabel("n"); ax.set_ylabel("median nodes (log)"); ax.set_title("by n (all densities, all B)")
    ax.legend(title="order"); ax.grid(alpha=.3)
    ax = axes[1]
    rel = full.copy()
    plain = s[(s.incumbent == 0) & (s.bound == 0) & (s.order == "input")][["n", "density", "B", "seed", "nodes"]].rename(columns={"nodes": "plain_nodes"})
    rel = rel.merge(plain, on=["n", "density", "B", "seed"])
    rel["speedup"] = rel.plain_nodes / rel.nodes
    t = rel.groupby(["B", "order"]).speedup.median().unstack()
    for o in t.columns:
        ax.semilogy(t.index, t[o], "o-", label=o)
    ax.set_xlabel("conflict budget B"); ax.set_ylabel("median node reduction vs plain (x, log)")
    ax.set_title("by B"); ax.legend(title="order"); ax.grid(alpha=.3)
    fig.suptitle("H4: no single ordering dominates?")
    save(fig, "h4_orderings.png")

    inc = s[(s.incumbent == 1) & (s.bound == 1) & (s.order == "degree")]
    inc = inc[inc.optimum > 0]
    say(f"\ngreedy incumbent quality (profit / optimum): mean {(inc.inc_profit / inc.optimum).mean():.3f}, "
        f"min {(inc.inc_profit / inc.optimum).min():.3f}")

sc = load("ablation_scale.csv")
if sc is not None:
    say("\nAblation, scale (incumbent+bound, node cap). Fraction of runs that finished and median nodes of finished runs:")
    comp = sc.groupby(["n", "order"]).completed.mean().unstack()
    say("completion rate:"); say(comp.round(2).to_string())
    done = sc[sc.completed == 1]
    med = done.groupby(["n", "order"]).nodes.median().unstack()
    say("median nodes (finished runs only):"); say(med.to_string())
    fig, axes = plt.subplots(1, 2, figsize=(11, 4))
    for o in med.columns:
        axes[0].semilogy(med.index, med[o], "o-", label=o)
    axes[0].set_xlabel("n"); axes[0].set_ylabel("median nodes (finished runs, log)")
    axes[0].set_title("search effort vs n"); axes[0].legend(title="order"); axes[0].grid(alpha=.3)
    for o in comp.columns:
        axes[1].plot(comp.index, comp[o], "o-", label=o)
    axes[1].set_xlabel("n"); axes[1].set_ylabel("fraction finished within node cap")
    axes[1].set_title("exponential wall: runs finishing under the cap"); axes[1].set_ylim(0, 1.05)
    axes[1].legend(title="order"); axes[1].grid(alpha=.3)
    save(fig, "scale_branch_and_bound.png")

(RES / "summary.txt").write_text("\n".join(summary) + "\n", encoding="utf-8")
print(f"wrote {RES / 'summary.txt'}")
