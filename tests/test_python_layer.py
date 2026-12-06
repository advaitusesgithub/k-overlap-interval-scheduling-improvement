"""Tests for the Python layer (bridge, datasets, charts, Streamlit app).
Run from the repo root:   python -m unittest tests.test_python_layer -v
Requires the C++ engine to be built (build/engine, build/gen) and: pip install -r python/requirements.txt
"""
import io
import sys
import unittest
from pathlib import Path

import pandas as pd

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "python"))

import bridge  # noqa: E402
import charts  # noqa: E402
import datasets  # noqa: E402

PROPOSAL = datasets.sample("Proposal sample (5 intervals)")
WORKSHOPS = datasets.sample("College workshops (12 intervals)")


class TestDatasets(unittest.TestCase):
    def test_samples_valid(self):
        for name in datasets.SAMPLES:
            errs, df = datasets.validate(datasets.sample(name))
            self.assertEqual(errs, [], name)
            self.assertIsNotNone(df)

    def test_validation_errors(self):
        bad = pd.DataFrame([("A", 5, 5, 10), ("A", 1, 2, 0), ("", 1, 2, 3)], columns=bridge.CSV_COLUMNS)
        errs, df = datasets.validate(bad)
        self.assertIsNone(df)
        text = " ".join(errs)
        self.assertIn("duplicate id", text)
        self.assertIn("empty id", text)

    def test_validation_start_end_and_profit(self):
        errs, _ = datasets.validate(pd.DataFrame([("A", 5, 5, 10), ("B", 1, 2, 0)], columns=bridge.CSV_COLUMNS))
        self.assertTrue(any("start must be < end" in e and "row 2" in e for e in errs))
        self.assertTrue(any("profit must be positive" in e and "row 3" in e for e in errs))

    def test_validation_wrong_columns_and_non_numeric(self):
        errs, _ = datasets.validate(pd.DataFrame({"a": [1]}))
        self.assertTrue(errs)
        errs, _ = datasets.validate(pd.DataFrame([("A", "x", 2, 3)], columns=bridge.CSV_COLUMNS))
        self.assertTrue(any("invalid start" in e for e in errs))
        errs, _ = datasets.validate(pd.DataFrame([("A", 1.5, 2, 3)], columns=bridge.CSV_COLUMNS))
        self.assertTrue(any("integer" in e for e in errs))

    def test_validation_cleans_types(self):
        errs, df = datasets.validate(pd.DataFrame([(" A ", 1.0, 2.0, 3.0)], columns=bridge.CSV_COLUMNS))
        self.assertEqual(errs, [])
        self.assertEqual(df.at[0, "id"], "A")
        self.assertEqual(str(df["start"].dtype), "int64")

    def test_csv_bytes_round_trip(self):
        back = pd.read_csv(io.BytesIO(datasets.to_csv_bytes(PROPOSAL)))
        self.assertTrue(back.equals(PROPOSAL))


class TestBridge(unittest.TestCase):
    def test_problem_a_known_optimum(self):
        for algo in ("dp", "brute"):
            out = bridge.run_engine(PROPOSAL, "A", algo, k=1)
            self.assertEqual(out["total_profit"], 115, algo)
            self.assertEqual(sorted(out["selected"]), ["A", "D", "E"])
            self.assertTrue(out["feasible"])

    def test_workshops_greedy_rules_differ_from_optimum(self):
        opt = bridge.run_engine(WORKSHOPS, "A", "dp", k=1)["total_profit"]
        self.assertEqual(opt, bridge.run_engine(WORKSHOPS, "A", "brute", k=1)["total_profit"])
        g = bridge.run_engine(WORKSHOPS, "A", "greedy_finish", k=1)["total_profit"]
        self.assertLess(g, opt)

    def test_problem_b_solvers_agree(self):
        df = datasets.sample("Conflict-budget sample (6 intervals)")
        res = {a: bridge.run_engine(df, "B", a, B=2) for a in ("backtrack", "bnb", "brute")}
        self.assertEqual({r["total_profit"] for r in res.values()}, {150})
        for r in res.values():
            self.assertLessEqual(r["conflicts_used"], 2)
            self.assertTrue(r["feasible"])
        self.assertLess(res["bnb"]["nodes"], res["backtrack"]["nodes"])

    def test_dp_sweep_matches_other_exact_solvers(self):
        df = bridge.generate_instance(24, 3.0, 4)
        ref = bridge.run_engine(df, "B", "bnb", B=4)["total_profit"]
        out = bridge.run_engine(df, "B", "dp_sweep", B=4)
        self.assertEqual(out["total_profit"], ref)
        self.assertTrue(out["feasible"])
        self.assertGreater(out["ops"], 0)
        self.assertGreaterEqual(out["omega"], 1)

    def test_flow_is_exact_for_general_k(self):
        df = bridge.generate_instance(14, 3.0, 8)
        for k in (1, 2, 3):
            f = bridge.run_engine(df, "A", "flow", k=k)
            self.assertEqual(f["total_profit"], bridge.run_engine(df, "A", "brute", k=k)["total_profit"])
            self.assertTrue(f["feasible"])
            self.assertLessEqual(f["max_concurrency"], k)

    def test_naive_recursion_matches_dp(self):
        self.assertEqual(bridge.run_engine(WORKSHOPS, "A", "dp_naive", k=1)["total_profit"],
                         bridge.run_engine(WORKSHOPS, "A", "dp", k=1)["total_profit"])

    def test_bnb_options_pass_through(self):
        df = datasets.sample("Conflict-budget sample (6 intervals)")
        full = bridge.run_engine(df, "B", "bnb", B=2, order="degree", incumbent=True, bound=True)
        none = bridge.run_engine(df, "B", "bnb", B=2, order="degree", incumbent=False, bound=False)
        self.assertEqual(none["pruned"], 0)
        self.assertGreater(full["pruned"], 0)
        self.assertEqual(full["total_profit"], none["total_profit"])

    def test_node_limit_marks_incomplete(self):
        df = bridge.generate_instance(40, 4.0, 3)
        out = bridge.run_engine(df, "B", "backtrack", B=10, limit=1000)
        self.assertFalse(out["completed"])

    def test_info(self):
        info = bridge.engine_info(PROPOSAL, edges=True)
        self.assertEqual(info["n"], 5)
        self.assertEqual(info["total_profit"], 180)
        self.assertEqual(info["max_concurrency"], 2)
        self.assertEqual(info["conflict_edges"], len(info["edges"]))
        self.assertFalse(info["edges_truncated"])

    def test_engine_errors_become_exceptions(self):
        with self.assertRaises(bridge.EngineError):
            bridge.run_engine(PROPOSAL, "A", "dp", k=2)
        with self.assertRaises(bridge.EngineError):
            bridge.run_engine(PROPOSAL, "A", "no_such_algo", k=1)
        big = bridge.generate_instance(30, 3.0, 1)
        with self.assertRaises(bridge.EngineError):
            bridge.run_engine(big, "A", "brute", k=1)
        bad = PROPOSAL.copy()
        bad.loc[0, "start"] = 99
        with self.assertRaises(bridge.EngineError):
            bridge.run_engine(bad, "A", "dp", k=1)

    def test_generator_reproducible(self):
        a = bridge.generate_instance(50, 3.0, 11)
        b = bridge.generate_instance(50, 3.0, 11)
        c = bridge.generate_instance(50, 3.0, 12)
        self.assertTrue(a.equals(b))
        self.assertFalse(a.equals(c))
        self.assertEqual(datasets.validate(a)[0], [])


class TestCharts(unittest.TestCase):
    def test_lanes_have_no_overlaps(self):
        df = bridge.generate_instance(120, 6.0, 5)
        lanes = charts.assign_lanes(df)
        for lane in set(lanes.values()):
            part = df[df["id"].map(lanes) == lane].sort_values("start")
            self.assertTrue((part["start"].values[1:] >= part["end"].values[:-1]).all())

    def test_lane_count_equals_max_concurrency(self):
        df = bridge.generate_instance(120, 6.0, 5)
        self.assertEqual(max(charts.assign_lanes(df).values()) + 1, bridge.engine_info(df)["max_concurrency"])

    def test_profile_peak_matches_engine(self):
        out = bridge.run_engine(WORKSHOPS, "A", "greedy_finish", k=2)
        _, ys = charts.concurrency_profile(WORKSHOPS, out["selected"])
        self.assertEqual(max(ys), out["max_concurrency"])

    def test_figures_build(self):
        out = bridge.run_engine(WORKSHOPS, "A", "dp", k=1)
        self.assertTrue(charts.timeline_figure(WORKSHOPS, out["selected"], "t").data)
        self.assertTrue(charts.timeline_figure(WORKSHOPS, []).data)
        self.assertTrue(charts.concurrency_figure(WORKSHOPS, out["selected"], 1).data)
        edges = bridge.engine_info(WORKSHOPS, edges=True)["edges"]
        self.assertTrue(charts.conflict_graph_figure(WORKSHOPS, edges, out["selected"]).data)
        res = pd.DataFrame({"label": ["x", "y"], "profit": [1, 2], "nodes": [0, 5], "runtime_ms": [0.1, 0.2],
                            "exact": [False, True]})
        self.assertEqual(len(charts.comparison_figures(res)), 3)


class TestApp(unittest.TestCase):
    def setUp(self):
        try:
            from streamlit.testing.v1 import AppTest
        except ImportError:
            self.skipTest("streamlit.testing not available")
        self.AppTest = AppTest

    def _app(self):
        return self.AppTest.from_file(str(ROOT / "python" / "app.py"), default_timeout=90)

    def test_loads_without_error(self):
        at = self._app().run()
        self.assertFalse(at.exception, [e.value for e in at.exception])

    def test_mode_a_run(self):
        at = self._app().run()
        run_btn = [b for b in at.sidebar.button if b.label == "Run"][0]
        run_btn.click().run()
        self.assertFalse(at.exception, [e.value for e in at.exception])
        table = at.session_state["run"]["table"]
        self.assertEqual(set(table["label"]), {"Greedy: earliest finish", "Greedy: highest profit",
                                               "Greedy: profit per duration", "DP"})
        self.assertEqual(table.loc[table["label"] == "DP", "profit"].iloc[0], 295)

    def test_mode_b_run(self):
        at = self._app().run()
        at.sidebar.radio[1].set_value("B: at most B overlapping pairs").run()
        run_btn = [b for b in at.sidebar.button if b.label == "Run"][0]
        run_btn.click().run()
        self.assertFalse(at.exception, [e.value for e in at.exception])
        table = at.session_state["run"]["table"]
        self.assertEqual(len(table), 2)
        self.assertEqual(table["profit"].nunique(), 1)  # both exact solvers agree
        self.assertTrue(table["feasible"].all())

    def test_invalid_manual_data_is_rejected(self):
        at = self._app().run()
        at.sidebar.radio[0].set_value("Manual entry").run()
        self.assertFalse(at.exception, [e.value for e in at.exception])


if __name__ == "__main__":
    unittest.main(verbosity=2)
