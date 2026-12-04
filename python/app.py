"""k-Overlap Interval Scheduling: Streamlit demonstrator.   Run:  streamlit run python/app.py

All scheduling logic runs in the C++ engine; this file only collects inputs, calls
bridge.py and renders results.
"""
from __future__ import annotations

import io
import time
from pathlib import Path

import pandas as pd
import streamlit as st

import charts
from bridge import REPO_ROOT, EngineError, engine_info, find_executable, generate_instance, run_engine
from datasets import SAMPLES, sample, to_csv_bytes, validate

A_ALGOS = {
    "greedy_finish": "Greedy: earliest finish",
    "greedy_profit": "Greedy: highest profit",
    "greedy_ratio": "Greedy: profit per duration",
    "dp": "DP (exact, k = 1 only)",
    "brute": "Brute force (exact, n <= 25)",
}
B_ALGOS = {
    "backtrack": "Standard backtracking (exact)",
    "bnb": "Adaptive branch-and-bound (exact)",
    "brute": "Brute force (exact, n <= 25)",
}
ORDERS = ["input", "degree", "profit", "ratio"]
BENCH_PLOTS = [
    ("h1_dp_vs_brute.png", "H1: exact DP vs exhaustive search (k = 1)"),
    ("h1_dp_scaling.png", "H1: DP scaling up to 10^6 intervals"),
    ("h1_greedy_quality.png", "H1: greedy heuristics vs the DP optimum"),
    ("h2_sweep.png", "H2: sweep line vs pairwise comparison"),
    ("h3_ablation.png", "H3: effect of the greedy incumbent and the bound"),
    ("h4_orderings.png", "H4: variable-ordering heuristics"),
    ("scale_branch_and_bound.png", "Branch-and-bound at larger n (exponential wall)"),
]

st.set_page_config(page_title="k-Overlap Interval Scheduling", layout="wide")


# ----------------------------------------------------------------------------- helpers
@st.cache_data(show_spinner=False)
def cached_info(csv_text: str, edges: bool) -> dict:
    return engine_info(pd.read_csv(io.StringIO(csv_text)), edges=edges)


def build_runs(mode: str, algos: list[str], p: dict) -> list[dict]:
    """Expand the UI selection into concrete engine runs (label + arguments)."""
    runs = []
    for a in algos:
        if mode == "A":
            runs.append({"label": A_ALGOS[a].split(" (")[0], "algo": a, "kw": {"k": p["k"]}})
        elif a == "backtrack":
            runs.append({"label": f"Backtracking ({p['bt_order']})", "algo": a,
                         "kw": {"B": p["B"], "order": p["bt_order"], "limit": p["limit"]}})
        elif a == "bnb":
            orders = ORDERS if p["compare_orders"] else [p["bnb_order"]]
            for o in orders:
                tag = ("+inc" if p["incumbent"] else "") + ("+bound" if p["bound"] else "")
                runs.append({"label": f"B&B ({o}{tag})", "algo": a,
                             "kw": {"B": p["B"], "order": o, "incumbent": p["incumbent"], "bound": p["bound"],
                                    "limit": p["limit"]}})
        else:
            runs.append({"label": "Brute force", "algo": a, "kw": {"B": p["B"]}})
    return runs


def run_all(df: pd.DataFrame, mode: str, algos: list[str], p: dict) -> dict:
    rows, outputs, notes = [], {}, []
    for run in build_runs(mode, algos, p):
        label, algo = run["label"], run["algo"]
        if algo == "brute" and len(df) > 25:
            notes.append(f"{label}: skipped (brute force is limited to n <= 25; this dataset has n = {len(df)}).")
            continue
        if mode == "A" and algo == "dp" and p["k"] != 1:
            notes.append(f"{label}: skipped (the DP recurrence is exact for k = 1 only; k = {p['k']}).")
            continue
        try:
            out = run_engine(df, mode, algo, **run["kw"])
        except EngineError as exc:
            notes.append(f"{label}: {exc}")
            continue
        outputs[label] = out
        used = out["max_concurrency"] if mode == "A" else out["conflicts_used"]
        exact = (algo in ("dp", "brute")) if mode == "A" else bool(out.get("completed", True))
        rows.append({"label": label, "profit": out["total_profit"], "selected": len(out["selected"]),
                     "feasible": out["feasible"], "used": used, "nodes": out.get("nodes", 0),
                     "pruned": out.get("pruned", 0), "completed": out.get("completed", True),
                     "runtime_ms": out["runtime_ms"], "exact": exact})
    res = pd.DataFrame(rows)
    edges = None
    if mode == "B" and len(df) <= 300:
        try:
            edges = engine_info(df, edges=True).get("edges", [])
        except EngineError as exc:
            notes.append(f"conflict graph: {exc}")
    return {"mode": mode, "params": p, "table": res, "outputs": outputs, "notes": notes, "edges": edges,
            "stamp": time.strftime("%H:%M:%S")}


def show_result_tabs(df: pd.DataFrame, run: dict):
    mode, res = run["mode"], run["table"]
    cap = "max concurrency" if mode == "A" else "conflicts used"
    best_exact = res.loc[res["exact"], "profit"].max() if res["exact"].any() else None

    show = res.copy()
    if best_exact is not None:
        show["gap to best exact"] = show["profit"].map(lambda v: f"{(best_exact - v) / best_exact:.1%}" if best_exact else "-")
    show["type"] = show["exact"].map({True: "exact", False: "heuristic"})
    show["status"] = show["completed"].map({True: "complete", False: "node limit hit"})
    show = show.rename(columns={"label": "algorithm", "selected": "# selected", "used": cap, "runtime_ms": "runtime (ms)"})
    cols = ["algorithm", "type", "profit", "gap to best exact", "# selected", cap, "feasible", "nodes", "pruned", "status",
            "runtime (ms)"]
    st.dataframe(show[[c for c in cols if c in show.columns]], hide_index=True, width="stretch")
    if best_exact is None:
        st.caption("No exact algorithm was selected, so no optimality gap is shown. "
                   "For k > 1 the only exact solver in this release is brute force (n <= 25).")
    if (~res["completed"]).any():
        st.warning("Some runs stopped at the node limit. Their profit is only a lower bound and is not proven optimal; "
                   "they are excluded from the 'best exact' comparison.")

    figs = charts.comparison_figures(res)
    for i, (c, fig) in enumerate(zip(st.columns(len(figs)), figs)):
        c.plotly_chart(fig, width="stretch", key=f"cmp_{i}")

    st.subheader("Selected schedule per algorithm")
    tabs = st.tabs(list(res["label"]))
    for tab, label in zip(tabs, res["label"]):
        out = run["outputs"][label]
        with tab:
            m = st.columns(5)
            m[0].metric("Total profit", out["total_profit"])
            m[1].metric("Selected", len(out["selected"]))
            m[2].metric(cap.capitalize(), out["max_concurrency"] if mode == "A" else out["conflicts_used"])
            m[3].metric("Feasible", "yes" if out["feasible"] else "NO")
            m[4].metric("Runtime (ms)", f"{out['runtime_ms']:.3g}")
            st.plotly_chart(charts.timeline_figure(df, out["selected"], "Selected (teal) and rejected (grey) intervals"),
                            width="stretch", key=f"tl_{label}")
            if mode == "A":
                st.plotly_chart(charts.concurrency_figure(df, out["selected"], run["params"]["k"]),
                                width="stretch", key=f"conc_{label}")
            elif run["edges"] is not None:
                st.plotly_chart(charts.conflict_graph_figure(df, run["edges"], out["selected"],
                                                             "Conflict graph: each edge is one overlapping pair"),
                                width="stretch", key=f"graph_{label}")
            st.dataframe(df[df["id"].isin(out["selected"])], hide_index=True, width="stretch")


# ----------------------------------------------------------------------------- engine check
try:
    find_executable("engine")
    find_executable("gen")
except EngineError as exc:
    st.error(str(exc))
    st.stop()

st.title("k-Overlap Interval Scheduling")
st.caption("Weighted interval selection under bounded overlap (Problem A) and a conflict-pair budget (Problem B). "
           "Algorithms run in the C++17 engine.")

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
    algos = sb.multiselect("Algorithms", list(A_ALGOS), default=["greedy_finish", "greedy_profit", "greedy_ratio", "dp"],
                           format_func=A_ALGOS.get, key="algos_A")
else:
    params["B"] = int(sb.number_input("B (conflict-pair budget)", 0, 100000, 2))
    algos = sb.multiselect("Algorithms", list(B_ALGOS), default=["backtrack", "bnb"], format_func=B_ALGOS.get,
                           key="algos_B")
    with sb.expander("Search options", expanded=True):
        params["bt_order"] = st.selectbox("Backtracking order", ORDERS, index=0)
        params["bnb_order"] = st.selectbox("Branch-and-bound order", ORDERS, index=1,
                                           help="degree: most conflicts first. profit: highest profit first. "
                                                "ratio: profit / (1 + degree).")
        params["compare_orders"] = st.checkbox("Compare all 4 orderings for branch-and-bound", value=False)
        params["incumbent"] = st.checkbox("Greedy incumbent", value=True)
        params["bound"] = st.checkbox("Upper-bound pruning", value=True)
        params["limit"] = int(st.number_input("Node limit (0 = unlimited)", 0, 10**9, 5_000_000, step=1_000_000,
                                              help="Stops a run that explodes. Such a run is not proven optimal."))
    if len(df) > 30:
        sb.warning("Exact search is exponential in n. Keep the node limit on for n > 30.")

run_clicked = sb.button("Run", type="primary", width="stretch")

# ----------------------------------------------------------------------------- main
tab_run, tab_bench, tab_about = st.tabs(["Run and compare", "Benchmarks", "About"])

with tab_run:
    try:
        info = cached_info(df.to_csv(index=False), False)
    except EngineError as exc:
        st.error(str(exc))
        st.stop()
    c = st.columns(5)
    c[0].metric("Intervals", info["n"])
    c[1].metric("Time span", f"{info['time_min']} to {info['time_max']}")
    c[2].metric("Max concurrency", info["max_concurrency"], help="Computed by the C++ sweep line.")
    c[3].metric("Conflict edges", info["conflict_edges"], help="Overlapping pairs (sweep-line conflict graph).")
    c[4].metric("Total profit", info["total_profit"])
    if mode == "A" and params["k"] >= info["max_concurrency"]:
        st.info(f"k = {params['k']} is at least the dataset's max concurrency ({info['max_concurrency']}), "
                "so every interval can be selected.")
    if mode == "B" and params["B"] >= info["conflict_edges"]:
        st.info(f"B = {params['B']} is at least the number of conflict edges ({info['conflict_edges']}), "
                "so every interval can be selected.")
    with st.expander("Input timeline and data", expanded=False):
        st.plotly_chart(charts.timeline_figure(df, [], "All intervals"), width="stretch", key="input_timeline")
        st.dataframe(df, hide_index=True, width="stretch")
        st.download_button("Download CSV", to_csv_bytes(df), "intervals.csv", "text/csv")

    if run_clicked:
        if not algos:
            st.warning("Select at least one algorithm.")
        else:
            with st.spinner("Running in the C++ engine..."):
                st.session_state["run"] = run_all(df, mode, algos, params)
                st.session_state["run_key"] = (df.to_csv(index=False), mode, tuple(sorted(params.items())), tuple(algos))

    run = st.session_state.get("run")
    if run is not None:
        key_now = (df.to_csv(index=False), mode, tuple(sorted(params.items())), tuple(algos))
        if st.session_state.get("run_key") != key_now:
            st.caption(f"Showing results from {run['stamp']}. Inputs have changed since: press Run to refresh.")
        # Results always refer to the dataset they were computed on.
        run_df = pd.read_csv(io.StringIO(st.session_state["run_key"][0]))
        for note in run["notes"]:
            st.warning(note)
        if run["table"].empty:
            st.error("No algorithm produced a result.")
        else:
            show_result_tabs(run_df, run)
    else:
        st.info("Set the constraint and algorithms in the sidebar, then press Run.")

with tab_bench:
    plots = REPO_ROOT / "experiments" / "results" / "plots"
    st.write("Results of the experiments described in the report (generated by `bench` and `plot_results.py`).")
    shown = 0
    for fname, caption in BENCH_PLOTS:
        if (plots / fname).is_file():
            st.image(str(plots / fname), caption=caption)
            shown += 1
    summary = REPO_ROOT / "experiments" / "results" / "summary.txt"
    if summary.is_file():
        with st.expander("Numeric summary"):
            st.code(summary.read_text(encoding="utf-8"))
    if not shown:
        st.info("No plots found. Generate them with:\n\n"
                "    .\\build\\bench.exe --out experiments\\results\n"
                "    python experiments\\plot_results.py experiments\\results")

with tab_about:
    st.markdown(
        """
**Problem A: bounded overlap.** Choose intervals maximising total profit so that at no time more than **k** selected
intervals are active (k identical rooms or machines). For k = 1 an exact O(n log n) dynamic program applies:
sort by finish time, `OPT(i) = max(OPT(i-1), w_i + OPT(p(i)))`. For k > 1 this release provides greedy schedules and
brute force.

**Problem B: conflict budget.** Choose intervals maximising total profit so that at most **B overlapping pairs** exist among
the selected intervals (maximum-weight vertex selection inducing at most B edges of the conflict graph). It is solved
exactly by backtracking, and by branch-and-bound with a greedy incumbent, conflict-aware ordering and an admissible
bound. The worst case stays exponential; the enhancements reduce the *measured* search effort.

| Component | Reference | Used here | Claim |
|---|---|---|---|
| Weighted intervals, k = 1 | O(n 2^n) subsets | DP, O(n log n) | proven |
| Max concurrency | O(n^2) pairwise | sweep line, O(n log n) | proven |
| Conflict graph | O(n^2) pairwise | sweep line, O(n log n + m) | helps when sparse |
| Conflict-budget search | O(n 2^n) | branch-and-bound | measured only |

Intervals are half-open [start, end): an activity ending at 10 does not conflict with one starting at 10.
"""
    )
