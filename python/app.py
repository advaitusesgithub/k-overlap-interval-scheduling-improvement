"""k-Overlap Interval Scheduling: Streamlit demonstrator.   Run:  streamlit run python/app.py

Three tabs: Run (compare algorithms on one dataset), Learn (recurrence, solution method and bound for every
algorithm), Evidence (three headline measurements). All scheduling logic runs in the C++ engine.
"""
from __future__ import annotations

import io
import time

import pandas as pd
import streamlit as st

import charts
import learn
from bridge import EngineError, engine_info, find_executable, generate_instance, results_dir, run_engine
from datasets import SAMPLES, sample, to_csv_bytes, validate

A_ALGOS = {
    "greedy_finish": "Greedy: earliest finish",
    "greedy_profit": "Greedy: highest profit",
    "greedy_ratio": "Greedy: profit per duration",
    "dp": "Weighted-interval DP (k = 1)",
    "flow": "Min-cost flow (exact, any k)",
    "dp_naive": "Plain recursion, no memo (k = 1)",
    "brute": "Brute force (n <= 25)",
}
B_ALGOS = {
    "backtrack": "Backtracking",
    "bnb": "Branch-and-bound",
    "dp_sweep": "Sweep-order DP",
    "brute": "Brute force (n <= 25)",
}
A_EXACT = {"dp", "flow", "brute", "dp_naive"}
ORDERS = ["input", "degree", "profit", "ratio"]
NAIVE_CALL_LIMIT = 5_000_000

st.set_page_config(page_title="k-Overlap Interval Scheduling", layout="wide")


# ----------------------------------------------------------------------------- helpers
@st.cache_data(show_spinner=False)
def cached_info(csv_text: str) -> dict:
    return engine_info(pd.read_csv(io.StringIO(csv_text)))


@st.cache_data(show_spinner=False)
def cached_verdicts(path: str, stamp: float) -> dict:
    from pathlib import Path
    return learn.measured_verdicts(Path(path))


def results_stamp() -> float:
    rd = results_dir()
    files = list(rd.glob("*.csv")) if rd.is_dir() else []
    return max((f.stat().st_mtime for f in files), default=0.0)


def build_runs(mode: str, algos: list[str], p: dict) -> list[dict]:
    runs = []
    for a in algos:
        if mode == "A":
            kw = {"k": p["k"]}
            if a == "dp_naive":
                kw["limit"] = NAIVE_CALL_LIMIT
            runs.append({"label": A_ALGOS[a], "algo": a, "kw": kw})
        elif a == "backtrack":
            runs.append({"label": "Backtracking", "algo": a,
                         "kw": {"B": p["B"], "order": p["bt_order"], "limit": p["limit"]}})
        elif a == "bnb":
            for o in (ORDERS if p["compare_orders"] else [p["bnb_order"]]):
                runs.append({"label": f"Branch-and-bound ({o} order)", "algo": a,
                             "kw": {"B": p["B"], "order": o, "incumbent": p["incumbent"], "bound": p["bound"],
                                    "limit": p["limit"]}})
        elif a == "dp_sweep":
            runs.append({"label": "Sweep-order DP", "algo": a,
                         "kw": {"B": p["B"], "split": p["split"], "pareto": p["pareto"]}})
        else:
            runs.append({"label": "Brute force", "algo": a, "kw": {"B": p["B"]}})
    return runs


def work_of(algo: str, out: dict) -> int | None:
    if algo.startswith("greedy"):
        return None
    ops, nodes = int(out.get("ops", 0)), int(out.get("nodes", 0))
    return ops if ops else (nodes if nodes else None)


def run_all(df: pd.DataFrame, mode: str, algos: list[str], p: dict) -> dict:
    rows, outputs, notes = [], {}, []
    for run in build_runs(mode, algos, p):
        label, algo = run["label"], run["algo"]
        if algo == "brute" and len(df) > 25:
            notes.append(f"{label}: skipped (brute force is limited to n <= 25; this dataset has n = {len(df)}).")
            continue
        if mode == "A" and algo in ("dp", "dp_naive") and p["k"] != 1:
            notes.append(f"{label}: skipped (it is exact for k = 1 only; k = {p['k']}). Use min-cost flow for k > 1.")
            continue
        try:
            out = run_engine(df, mode, algo, **run["kw"])
        except EngineError as exc:
            notes.append(f"{label}: {exc}")
            continue
        outputs[label] = out
        completed = bool(out.get("completed", True))
        exact = completed and ((algo in A_EXACT) if mode == "A" else True)
        rows.append({"label": label, "algo": algo, "profit": out["total_profit"], "selected": len(out["selected"]),
                     "feasible": out["feasible"], "used": out["max_concurrency"] if mode == "A" else out["conflicts_used"],
                     "work": work_of(algo, out), "nodes": out.get("nodes", 0), "pruned": out.get("pruned", 0),
                     "completed": completed, "runtime_ms": out["runtime_ms"], "exact": exact,
                     "growth": learn.COMPLEXITY.get((mode, algo), "")})
        if not completed:
            notes.append(f"{label}: stopped at its limit, so its profit is only a lower bound.")
    res = pd.DataFrame(rows)
    edges = None
    if mode == "B" and len(df) <= 300:
        try:
            edges = engine_info(df, edges=True).get("edges", [])
        except EngineError as exc:
            notes.append(f"conflict graph: {exc}")
    return {"mode": mode, "params": p, "table": res, "outputs": outputs, "notes": notes, "edges": edges,
            "stamp": time.strftime("%H:%M:%S")}


def banner(mode: str, res: pd.DataFrame):
    exact = res[res["exact"]]
    if exact.empty:
        st.info("No exact algorithm finished. Add " + ("the DP, min-cost flow or brute force" if mode == "A" else "the sweep-order DP or branch-and-bound")
                + " to see how close the others are.")
        return None
    best = int(exact["profit"].max())
    if exact["profit"].nunique() > 1:
        st.error("The exact algorithms disagree on the optimum. This should never happen: please report the dataset.")
        return best
    names = ", ".join(exact["label"])
    st.success(f"**Optimum profit: {best}**, confirmed by {names}.")
    heur = res[~res["exact"] & res["completed"]]
    if not heur.empty:
        st.markdown("Heuristics reach: " + "; ".join(f"{r.label} **{r.profit / best:.0%}**" for r in heur.itertuples()) + ".")
    work = exact.dropna(subset=["work"]).sort_values("work")
    if len(work) >= 2 and work["work"].iloc[0] > 0:
        lo, hi = work.iloc[0], work.iloc[-1]
        if hi["work"] > lo["work"]:
            st.markdown(f"Work to reach the optimum: **{lo['label']}** used {int(lo['work']):,} operations, "
                        f"**{hi['label']}** used {int(hi['work']):,} (**{hi['work'] / lo['work']:.1f}x** more).")
    return best


def compact_table(res: pd.DataFrame, best: int | None) -> pd.DataFrame:
    t = pd.DataFrame({
        "Algorithm": res["label"],
        "Profit": res["profit"],
        "% of optimum": [f"{p / best:.0%}" if best else "-" for p in res["profit"]],
        "Work (operations)": [f"{int(w):,}" if pd.notna(w) else "not counted" for w in res["work"]],
        "Growth": res["growth"],
    })
    return t


# ----------------------------------------------------------------------------- engine check
try:
    find_executable("engine")
    find_executable("gen")
except EngineError as exc:
    st.error(str(exc))
    st.stop()

st.title("k-Overlap Interval Scheduling")
st.caption("Choosing the most valuable intervals under two overlap rules, and how much faster each better algorithm is. "
           "Algorithms run in a C++17 engine.")

# ----------------------------------------------------------------------------- sidebar
sb = st.sidebar
sb.header("1. Dataset")
source = sb.radio("Source", ["Sample", "Upload CSV", "Generate random", "Manual entry"], label_visibility="collapsed")
raw: pd.DataFrame | None = None
if source == "Sample":
    raw = sample(sb.selectbox("Sample dataset", list(SAMPLES), index=2))
elif source == "Upload CSV":
    up = sb.file_uploader("CSV with columns id,start,end,profit", type="csv")
    if up is not None:
        try:
            raw = pd.read_csv(up)
        except Exception as exc:  # noqa: BLE001
            sb.error(f"Could not read the file: {exc}")
elif source == "Generate random":
    gn = sb.slider("Intervals (n)", 5, 300, 20)
    gd = sb.slider("Overlap density", 0.5, 16.0, 3.0, 0.5, help="Average number of intervals covering a time point.")
    gs = int(sb.number_input("Seed", 0, 10**9, 1))
    if sb.button("Generate") or "gen_df" not in st.session_state:
        try:
            st.session_state["gen_df"] = generate_instance(gn, gd, gs)
        except EngineError as exc:
            sb.error(str(exc))
    raw = st.session_state.get("gen_df")
else:
    st.subheader("Manual entry")
    st.caption("Edit the table; add or delete rows. Columns: id, start, end, profit.")
    base = st.session_state.get("manual_df", sample(list(SAMPLES)[0]))
    raw = st.data_editor(base, num_rows="dynamic", width="stretch", key="manual_editor")
    st.session_state["manual_df"] = raw

if raw is None:
    st.info("Choose or upload a dataset in the sidebar.")
    st.stop()
errors, df = validate(raw)
if errors:
    st.error("The dataset is invalid:\n\n" + "\n".join(f"- {e}" for e in errors[:10]))
    st.stop()

sb.header("2. Problem")
mode_label = sb.radio("Constraint", ["A: at most k intervals active at once", "B: at most B overlapping pairs"],
                      label_visibility="collapsed")
mode = "A" if mode_label.startswith("A") else "B"
params: dict = {}
if mode == "A":
    params["k"] = int(sb.number_input("k (rooms / machines)", 1, 1000, 1))
    default = ["greedy_finish", "greedy_ratio", "dp"] if params["k"] == 1 else ["greedy_ratio", "flow"]
    algos = sb.multiselect("Algorithms", list(A_ALGOS), default=default, format_func=A_ALGOS.get,
                           key=f"algos_A_{'k1' if params['k'] == 1 else 'kn'}")
else:
    params["B"] = int(sb.number_input("B (conflict-pair budget)", 0, 100000, 2))
    default = ["backtrack", "bnb", "dp_sweep"] if len(df) <= 22 else ["bnb", "dp_sweep"]
    algos = sb.multiselect("Algorithms", list(B_ALGOS), default=default, format_func=B_ALGOS.get,
                           key=f"algos_B_{'small' if len(df) <= 22 else 'large'}")
    with sb.expander("Search options"):
        params["bt_order"] = st.selectbox("Backtracking order", ORDERS, index=0)
        params["bnb_order"] = st.selectbox("Branch-and-bound order", ORDERS, index=1,
                                           help="degree: most conflicts first. profit: highest profit first. "
                                                "ratio: profit / (1 + degree).")
        params["compare_orders"] = st.checkbox("Compare all 4 orderings (branch-and-bound)", value=False)
        params["incumbent"] = st.checkbox("Greedy starting solution", value=True)
        params["bound"] = st.checkbox("Upper-bound pruning", value=True)
        params["split"] = st.checkbox("Sweep DP: split into components", value=True)
        params["pareto"] = st.checkbox("Sweep DP: prune dominated states", value=True)
        params["limit"] = int(st.number_input("Node limit (0 = unlimited)", 0, 10**9, 5_000_000, step=1_000_000,
                                              help="Stops a search that explodes; such a run is not proven optimal."))
    if len(df) > 30:
        sb.warning("Searching is exponential in n. Keep the node limit on for n > 30.")

run_clicked = sb.button("Run", type="primary", width="stretch")

# ----------------------------------------------------------------------------- tabs
tab_run, tab_learn, tab_evidence = st.tabs(["Run", "Learn", "Evidence"])

with tab_run:
    try:
        info = cached_info(df.to_csv(index=False))
    except EngineError as exc:
        st.error(str(exc))
        st.stop()
    st.caption(f"{info['n']} intervals  |  max overlap ω = {info['max_concurrency']}  |  "
               f"{info['conflict_edges']} overlapping pairs  |  total profit {info['total_profit']}")
    if mode == "A" and params["k"] >= info["max_concurrency"]:
        st.info(f"k = {params['k']} is at least the maximum overlap ω = {info['max_concurrency']}, so every interval fits.")
    if mode == "B" and params["B"] >= info["conflict_edges"]:
        st.info(f"B = {params['B']} is at least the number of overlapping pairs ({info['conflict_edges']}), so every interval fits.")
    with st.expander("Dataset"):
        st.plotly_chart(charts.timeline_figure(df, [], "All intervals"), width="stretch", key="input_timeline")
        st.dataframe(df, hide_index=True, width="stretch")
        st.download_button("Download CSV", to_csv_bytes(df), "intervals.csv", "text/csv")

    key_now = (df.to_csv(index=False), mode, tuple(sorted(params.items())), tuple(algos))
    if run_clicked:
        if not algos:
            st.warning("Select at least one algorithm.")
        else:
            with st.spinner("Running in the C++ engine..."):
                st.session_state["run"] = run_all(df, mode, algos, params)
                st.session_state["run_key"] = key_now

    run = st.session_state.get("run")
    if run is None:
        st.info("Set the constraint and algorithms in the sidebar, then press Run.")
    else:
        if st.session_state.get("run_key") != key_now:
            st.caption(f"Showing results from {run['stamp']}. Inputs have changed since: press Run to refresh.")
        run_df = pd.read_csv(io.StringIO(st.session_state["run_key"][0]))
        res = run["table"]
        for note in run["notes"]:
            st.warning(note)
        if res.empty:
            st.error("No algorithm produced a result.")
        else:
            best = banner(run["mode"], res)
            st.dataframe(compact_table(res, best), hide_index=True, width="stretch")

            shown = [r.label for r in res.itertuples() if run["outputs"][r.label]["selected"]]
            if shown:
                exact_first = [r.label for r in res.itertuples() if r.exact and r.label in shown] or shown
                pick = st.selectbox("Show the schedule chosen by", shown, index=shown.index(exact_first[0]))
                out = run["outputs"][pick]
                st.plotly_chart(charts.timeline_figure(run_df, out["selected"], f"{pick}: selected (teal) and rejected (grey)"),
                                width="stretch", key="main_timeline")
                with st.expander("Details"):
                    full = res.rename(columns={"label": "algorithm", "used": "max overlap" if run["mode"] == "A" else "conflicts used",
                                               "runtime_ms": "runtime (ms)"}).drop(columns=["algo", "exact"])
                    st.dataframe(full, hide_index=True, width="stretch")
                    figs = charts.comparison_figures(res)
                    for i, (c, fig) in enumerate(zip(st.columns(len(figs)), figs)):
                        c.plotly_chart(fig, width="stretch", key=f"cmp_{i}")
                    if run["mode"] == "A":
                        st.plotly_chart(charts.concurrency_figure(run_df, out["selected"], run["params"]["k"]),
                                        width="stretch", key="main_conc")
                    elif run["edges"] is not None:
                        st.plotly_chart(charts.conflict_graph_figure(run_df, run["edges"], out["selected"],
                                                                     "Conflict graph: red edges are the conflicts used"),
                                        width="stretch", key="main_graph")
                    st.dataframe(run_df[run_df["id"].isin(out["selected"])], hide_index=True, width="stretch")
            else:
                st.caption("The selected algorithms returned values only (plain recursion reports the optimum without a schedule).")

with tab_learn:
    st.write("Each problem is an **improvement ladder**: the recurrence behind a method, how it is solved, and the bound "
             "that results. The last line of every step is what we measured, not what we assumed.")
    verdicts = cached_verdicts(str(results_dir()), results_stamp())
    choice = st.radio("Problem", list(learn.LADDERS), format_func=lambda k: learn.LADDERS[k][0], horizontal=False)
    heading, rungs = learn.LADDERS[choice]
    st.markdown("**Ladder:** " + "  →  ".join(r["title"].split(". ", 1)[1] for r in rungs))
    for i, r in enumerate(rungs):
        with st.expander(r["title"], expanded=(i == len(rungs) - 1)):
            st.markdown(f"**Idea.** {r['idea']}")
            if r["latex"]:
                st.markdown("**Recurrence / model**")
                for line in r["latex"]:
                    st.latex(line)
            st.markdown(f"**How it is solved.** {r['solve']}")
            st.markdown("**Bound**")
            st.latex(r["bound"])
            texts = [verdicts[m] for m in r["measured"] if m in verdicts]
            if texts:
                for t in texts:
                    st.success(t)
            else:
                st.caption("Measured verdict: generate the experiment data first (see the Evidence tab).")
            if r.get("caveat"):
                st.warning(r["caveat"])
            st.caption(f"Course link: {r['unit']}")

with tab_evidence:
    rd = results_dir()
    ladder = rd / "asym_ladder.csv"
    if not ladder.is_file():
        st.info("No experiment data yet. Generate it with:\n\n"
                "    .\\build\\bench.exe --exp asym --out experiments\\results\n"
                "    .\\build\\bench.exe --exp flow --out experiments\\results")
    else:
        ev = pd.read_csv(ladder)
        verdicts = cached_verdicts(str(rd), results_stamp())
        st.write("Three measurements, in operation counts (not seconds), so the shape of each curve is what matters.")
        st.subheader("1. Exponential to polynomial")
        st.plotly_chart(charts.evidence_exponential_vs_poly(ev), width="stretch", key="ev1")
        st.caption("Memoising the recurrence turns a call tree of size 2ⁿ (or φⁿ) into n table entries. "
                   + verdicts.get("brute", "") + " " + verdicts.get("dp_memo", ""))
        st.subheader("2. Quadratic to n log n")
        st.plotly_chart(charts.evidence_quadratic_vs_nlogn(ev), width="stretch", key="ev2")
        st.caption("The sweep line sorts 2n events instead of comparing all pairs. "
                   + verdicts.get("pairwise", "") + " " + verdicts.get("sweep", ""))
        st.subheader("3. Problem B: removing the exponential wall")
        st.plotly_chart(charts.evidence_problem_b_wall(ev), width="stretch", key="ev3")
        st.caption("Search is limited to about 36 intervals; the sweep-order DP keeps going because its work depends on "
                   "the overlap and the budget, not on 2ⁿ. " + verdicts.get("dp_sweep", ""))
        with st.expander("More evidence (text summary and the other plots)"):
            if "flow" in verdicts:
                st.markdown("**Min-cost flow (Problem A, any k).** " + verdicts["flow"])
            if "greedy" in verdicts:
                st.markdown("**Greedy rules.** " + verdicts["greedy"])
            for name in ("asymptotics.txt", "summary.txt"):
                f = rd / name
                if f.is_file():
                    st.code(f.read_text(encoding="utf-8"))
            plots = rd / "plots"
            if plots.is_dir():
                for img in sorted(plots.glob("*.png")):
                    st.image(str(img), caption=img.stem.replace("_", " "))
