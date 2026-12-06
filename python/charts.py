"""Plotly figures: timeline, concurrency profile, conflict graph, comparison charts.
Pure presentation: no scheduling decisions are made here."""
from __future__ import annotations

import pandas as pd
import plotly.graph_objects as go

SELECTED = "#0f9d8a"
REJECTED = "#b8bec6"
CONFLICT = "#d6453d"
MAX_LABELS = 80  # hide text labels on very crowded charts


def assign_lanes(df: pd.DataFrame) -> dict[str, int]:
    """Interval partitioning for display only: each interval gets a row so none overlap in a row."""
    lane_end: list[int] = []
    lanes: dict[str, int] = {}
    for _, r in df.sort_values(["start", "end"]).iterrows():
        for li, e in enumerate(lane_end):
            if e <= r["start"]:
                lane_end[li] = r["end"]
                lanes[r["id"]] = li
                break
        else:
            lane_end.append(r["end"])
            lanes[r["id"]] = len(lane_end) - 1
    return lanes


def timeline_figure(df: pd.DataFrame, selected_ids: list[str], title: str = "") -> go.Figure:
    lanes = assign_lanes(df)
    sel = set(selected_ids)
    fig = go.Figure()
    show_text = len(df) <= MAX_LABELS
    for name, mask, color in (("Selected", df["id"].isin(sel), SELECTED), ("Rejected", ~df["id"].isin(sel), REJECTED)):
        part = df[mask]
        if part.empty:
            continue
        fig.add_trace(go.Bar(
            orientation="h", name=name, y=[lanes[i] for i in part["id"]],
            x=(part["end"] - part["start"]).tolist(), base=part["start"].tolist(),
            marker=dict(color=color, line=dict(color="white", width=1)),
            text=part["id"] if show_text else None, textposition="inside", insidetextanchor="middle",
            customdata=part[["id", "start", "end", "profit"]].values,
            hovertemplate="<b>%{customdata[0]}</b><br>[%{customdata[1]}, %{customdata[2]})<br>profit %{customdata[3]}<extra></extra>",
        ))
    fig.update_layout(
        title=title, barmode="overlay", height=max(220, 60 + 34 * (max(lanes.values(), default=0) + 1)),
        margin=dict(l=10, r=10, t=50 if title else 20, b=40), xaxis_title="time",
        yaxis=dict(autorange="reversed", showticklabels=False, showgrid=False),
        legend=dict(orientation="h", y=-0.25),
    )
    return fig


def concurrency_profile(df: pd.DataFrame, selected_ids: list[str]) -> tuple[list[int], list[int]]:
    """Step profile of how many selected intervals are active over time (ends before starts at ties)."""
    sel = df[df["id"].isin(set(selected_ids))]
    events = sorted([(int(s), 1) for s in sel["start"]] + [(int(e), -1) for e in sel["end"]])
    xs, ys, cur = [], [], 0
    for t, d in events:
        xs.append(t)
        ys.append(cur)
        cur += d
        xs.append(t)
        ys.append(cur)
    return xs, ys


def concurrency_figure(df: pd.DataFrame, selected_ids: list[str], k: int) -> go.Figure:
    xs, ys = concurrency_profile(df, selected_ids)
    fig = go.Figure()
    if xs:
        fig.add_trace(go.Scatter(x=xs, y=ys, mode="lines", line=dict(color=SELECTED, width=3, shape="hv"),
                                 name="selected intervals active", fill="tozeroy"))
        fig.add_hline(y=k, line=dict(color=CONFLICT, dash="dash"), annotation_text=f"k = {k}")
    fig.update_layout(height=240, margin=dict(l=10, r=10, t=20, b=40), xaxis_title="time",
                      yaxis=dict(title="active", rangemode="tozero", dtick=1), showlegend=False)
    return fig


def conflict_graph_figure(df: pd.DataFrame, edges: list[list[str]], selected_ids: list[str] | None = None,
                          title: str = "") -> go.Figure:
    lanes = assign_lanes(df)
    pos = {r["id"]: ((r["start"] + r["end"]) / 2, lanes[r["id"]]) for _, r in df.iterrows()}
    sel = set(selected_ids or [])
    groups = {"conflict": ([], []), "other": ([], [])}  # selected-selected edges are the conflicts used
    for a, b in edges:
        key = "conflict" if (a in sel and b in sel) else "other"
        xs, ys = groups[key]
        xs += [pos[a][0], pos[b][0], None]
        ys += [pos[a][1], pos[b][1], None]
    fig = go.Figure()
    if groups["other"][0]:
        fig.add_trace(go.Scatter(x=groups["other"][0], y=groups["other"][1], mode="lines",
                                 line=dict(color="#d5d9de", width=1), hoverinfo="skip", name="overlap (not both selected)"))
    if groups["conflict"][0]:
        fig.add_trace(go.Scatter(x=groups["conflict"][0], y=groups["conflict"][1], mode="lines",
                                 line=dict(color=CONFLICT, width=2.5), hoverinfo="skip", name="conflict used (both selected)"))
    deg = {i: 0 for i in df["id"]}
    for a, b in edges:
        deg[a] += 1
        deg[b] += 1
    ids = df["id"].tolist()
    fig.add_trace(go.Scatter(
        x=[pos[i][0] for i in ids], y=[pos[i][1] for i in ids], mode="markers+text" if len(ids) <= MAX_LABELS else "markers",
        text=ids, textposition="top center",
        marker=dict(size=14, color=[SELECTED if i in sel else REJECTED for i in ids], line=dict(color="white", width=1)),
        customdata=[[i, deg[i]] for i in ids], hovertemplate="<b>%{customdata[0]}</b><br>conflicts with %{customdata[1]} intervals<extra></extra>",
        name="intervals", showlegend=False,
    ))
    fig.update_layout(title=title, height=380, margin=dict(l=10, r=10, t=50 if title else 20, b=30),
                      xaxis_title="interval midpoint (time)", yaxis=dict(autorange="reversed", showticklabels=False, showgrid=False),
                      legend=dict(orientation="h", y=-0.2))
    return fig


def comparison_figures(res: pd.DataFrame) -> list[go.Figure]:
    """res columns: label, profit, nodes, runtime_ms, exact (bool)."""
    colors = [SELECTED if e else "#7a8aa0" for e in res["exact"]]
    figs = []
    f = go.Figure(go.Bar(x=res["label"], y=res["profit"], marker_color=colors, text=res["profit"], textposition="outside"))
    f.update_layout(title="Total profit (teal = exact, grey = heuristic)", height=320, margin=dict(l=10, r=10, t=50, b=10),
                    yaxis=dict(rangemode="tozero"))
    figs.append(f)
    if (res["nodes"] > 0).any():
        f = go.Figure(go.Bar(x=res["label"], y=res["nodes"].clip(lower=1), marker_color=colors, text=res["nodes"], textposition="outside"))
        f.update_layout(title="Search nodes visited (log scale)", height=320, yaxis_type="log", margin=dict(l=10, r=10, t=50, b=10))
        figs.append(f)
    f = go.Figure(go.Bar(x=res["label"], y=res["runtime_ms"], marker_color=colors, text=[f"{v:.3g}" for v in res["runtime_ms"]], textposition="outside"))
    f.update_layout(title="Algorithm runtime, ms (measured inside C++)", height=320, margin=dict(l=10, r=10, t=50, b=10),
                    yaxis=dict(rangemode="tozero"))
    figs.append(f)
    return figs


# ----------------------------------------------------------------------------- evidence figures (operation counts)
def _line(fig, d, name, color, dash=None):
    d = d.sort_values("n")
    fig.add_trace(go.Scatter(x=d["n"], y=d["ops"], mode="lines+markers", name=name,
                             line=dict(color=color, width=2.5, dash=dash), marker=dict(size=6)))


def evidence_exponential_vs_poly(df: pd.DataFrame) -> go.Figure:
    """Problem A, k = 1: work against n for subsets, plain recursion and the memoised DP (small n)."""
    fig = go.Figure()
    ok = df[(df.problem == "A") & (df.completed == 1) & (df.n <= 36)]
    _line(fig, ok[ok.algo == "brute"], "Brute force, 2ⁿ", "#d6453d")
    _line(fig, ok[ok.algo == "dp_naive_disjoint"], "Plain recursion, disjoint intervals, 2ⁿ", "#e8913a", "dot")
    _line(fig, ok[ok.algo == "dp_naive"], "Plain recursion, overlapping chain, φⁿ", "#8e6bbf")
    _line(fig, ok[ok.algo == "dp_memo_small"], "Memoised DP, n log n", SELECTED)
    fig.update_layout(height=360, yaxis_type="log", xaxis_title="number of intervals n",
                      yaxis_title="operations (log scale)", margin=dict(l=10, r=10, t=20, b=40),
                      legend=dict(orientation="h", y=-0.3))
    return fig


def evidence_quadratic_vs_nlogn(df: pd.DataFrame) -> go.Figure:
    fig = go.Figure()
    ok = df[(df.problem == "conc") & (df.completed == 1)]
    _line(fig, ok[ok.algo == "pairwise"], "Pairwise comparison, n²", "#d6453d")
    _line(fig, ok[ok.algo == "sweep"], "Sweep line, n log n", SELECTED)
    fig.update_layout(height=360, xaxis_type="log", yaxis_type="log", xaxis_title="number of intervals n (log scale)",
                      yaxis_title="operations (log scale)", margin=dict(l=10, r=10, t=20, b=40),
                      legend=dict(orientation="h", y=-0.3))
    return fig


def evidence_problem_b_wall(df: pd.DataFrame) -> go.Figure:
    fig = go.Figure()
    ok = df[(df.problem == "B") & (df.completed == 1)]
    _line(fig, ok[ok.algo == "backtrack"], "Backtracking", "#d6453d")
    _line(fig, ok[ok.algo == "bnb"], "Branch-and-bound", "#e8913a")
    _line(fig, ok[ok.algo == "dp_sweep"], "Sweep-order DP", SELECTED)
    fig.update_layout(height=360, xaxis_type="log", yaxis_type="log", xaxis_title="number of intervals n (log scale)",
                      yaxis_title="search nodes / operations (log scale)", margin=dict(l=10, r=10, t=20, b=40),
                      legend=dict(orientation="h", y=-0.3))
    return fig
