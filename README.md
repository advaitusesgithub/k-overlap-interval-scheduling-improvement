# k-Overlap Interval Scheduling

Algorithmic study of weighted interval selection under two different overlap constraints:

* **Problem A, bounded overlap:** at most **k** selected intervals active at any time. Exact O(n log n) DP for k = 1,
  greedy heuristics and brute force for general k.
* **Problem B, conflict budget:** at most **B** overlapping pairs among the selected intervals. Exact backtracking and an
  adaptive branch-and-bound (greedy incumbent, conflict-aware ordering, admissible bound).

C++17 engine, Python/Streamlit demonstrator, reproducible benchmarks. Intervals are half-open `[start, end)`.

## Repository layout

```
cpp/include, cpp/src   engine: CSV parsing, sweep line, greedy, DP, brute force, conflict graph, B&B, CLI, generator, bench
tests/                 C++ test runners + Python layer tests
python/                Streamlit app, engine bridge, charts, dataset helpers
experiments/           plot_results.py and results/ (CSV, plots, summary)
data/                  sample datasets
```

## Build and test

Requires a C++17 compiler (MSYS2 UCRT64 / MinGW-w64 GCC) and CMake.

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
.\build\run_tests.exe        # Problem A   (29 checks)
.\build\run_tests_b.exe      # Problem B   (16 checks)
.\build\run_tests_gen.exe    # generator   (7 checks)
.\build\run_tests_dp.exe     # Problem B DP, naive recursion, operation counters (22 checks)
.\build\run_tests_flow.exe   # min-cost flow for general k (19 checks)
```

After replacing source files, do a clean rebuild (`Remove-Item -Recurse -Force build`) so stale objects are not reused.

## Command line

```powershell
.\build\engine.exe --mode A --algo dp --k 1 --input data\sample.csv
.\build\engine.exe --mode A --algo greedy_finish --k 2 --input data\sample.csv
.\build\engine.exe --mode B --algo bnb --B 2 --order degree --input data\sample_b.csv
.\build\engine.exe --mode info --input data\sample.csv --edges 1
.\build\gen.exe --n 30 --density 4 --seed 7 --out data\my_instance.csv
```

| Mode | Algorithms | Options |
|---|---|---|
| A | `greedy_finish`, `greedy_profit`, `greedy_ratio`, `dp` (k = 1), `dp_naive` (k = 1, `--limit` calls), `flow` (exact, any k), `brute` (n <= 25) | `--k` |
| B | `backtrack`, `bnb`, `dp_sweep`, `brute` (n <= 25) | `--B`, `--order input\|degree\|profit\|ratio`, `--incumbent 0\|1`, `--bound 0\|1`, `--limit <nodes>`, `--split 0\|1`, `--pareto 0\|1` |
| info | dataset statistics (sweep-line concurrency and conflict graph) | `--edges 1` |

Output is JSON: selected IDs, total profit, feasibility (independently re-checked), search nodes, runtime measured inside C++.

## Experiments

```powershell
.\build\bench.exe --out experiments\results --reps 5      # about 1 minute; add --quick for a 6 second run
pip install -r python\requirements.txt
python experiments\plot_results.py experiments\results
python experiments\asymptotics.py experiments\results    # fits growth models to operation counts
```

The recurrences, solutions and proofs behind each bound are in `docs/ANALYSIS.md`.

## Streamlit demonstrator

```powershell
pip install -r python\requirements.txt
streamlit run python\app.py
```

Three tabs:

* **Run:** pick a dataset (sample, CSV upload, random, manual), choose Problem A or B and the algorithms, press **Run**.
  You get a one-line verdict (the optimum, how close the heuristics get, how much work each exact method needed), a
  compact table and one schedule picture. Full numbers and charts are under **Details**.
* **Learn:** for every algorithm, the idea, the recurrence, how it is solved (unrolling, characteristic roots, Master
  theorem, state counting, flow conservation), the resulting bound and a measured verdict from your own experiment data.
* **Evidence:** three headline measurements (exponential to polynomial, quadratic to n log n, the Problem B wall),
  in operation counts. Generate the data first with `bench --exp asym` and `bench --exp flow`.

Python layer tests
python/                Streamlit app, engine bridge, charts, dataset helpers
experiments/           plot_results.py and results/ (CSV, plots, summary)
data/                  sample datasets
```

## Build and test

Requires a C++17 compiler (MSYS2 UCRT64 / MinGW-w64 GCC) and CMake.

```powershell
cmake -S . -B build -G "MinGW Makefiles"
cmake --build build
.\build\run_tests.exe        # Problem A   (29 checks)
.\build\run_tests_b.exe      # Problem B   (16 checks)
.\build\run_tests_gen.exe    # generator   (7 checks)
.\build\run_tests_dp.exe     # Problem B DP, naive recursion, operation counters (22 checks)
.\build\run_tests_flow.exe   # min-cost flow for general k (19 checks)
```

After replacing source files, do a clean rebuild (`Remove-Item -Recurse -Force build`) so stale objects are not reused.

## Command line

```powershell
.\build\engine.exe --mode A --algo dp --k 1 --input data\sample.csv
.\build\engine.exe --mode A --algo greedy_finish --k 2 --input data\sample.csv
.\build\engine.exe --mode B --algo bnb --B 2 --order degree --input data\sample_b.csv
.\build\engine.exe --mode info --input data\sample.csv --edges 1
.\build\gen.exe --n 30 --density 4 --seed 7 --out data\my_instance.csv
```

| Mode | Algorithms | Options |
|---|---|---|
| A | `greedy_finish`, `greedy_profit`, `greedy_ratio`, `dp` (k = 1), `dp_naive` (k = 1, `--limit` calls), `flow` (exact, any k), `brute` (n <= 25) | `--k` |
| B | `backtrack`, `bnb`, `dp_sweep`, `brute` (n <= 25) | `--B`, `--order input\|degree\|profit\|ratio`, `--incumbent 0\|1`, `--bound 0\|1`, `--limit <nodes>`, `--split 0\|1`, `--pareto 0\|1` |
| info | dataset statistics (sweep-line concurrency and conflict graph) | `--edges 1` |

Output is JSON: selected IDs, total profit, feasibility (independently re-checked), search nodes, runtime measured inside C++.

## Experiments

```powershell
.\build\bench.exe --out experiments\results --reps 5      # about 1 minute; add --quick for a 6 second run
pip install -r python\requirements.txt
python experiments\plot_results.py experiments\results
python experiments\asymptotics.py experiments\results    # fits growth models to operation counts
```

The recurrences, solutions and proofs behind each bound are in `docs/ANALYSIS.md`.

## Streamlit demonstrator

```powershell
pip install -r python\requirements.txt
streamlit run python\app.py
```

Pick a sample, upload a CSV (`id,start,end,profit`), generate a random instance or edit rows by hand. Choose Problem A or
B, set k or B, select algorithms and press **Run**. The app shows a side-by-side comparison, a timeline of selected and
rejected intervals, the concurrency profile (A) or conflict graph (B), and the stored benchmark plots.

Python layer tests (needs the engine built):

```powershell
python -m unittest tests.test_python_layer -v
```

## What is and is not claimed

Proven: the DP is O(n log n) for k = 1 (vs O(n 2^n) enumeration); the sweep line gives O(n log n) max concurrency.
Measured only: the effect of the incumbent, bound and orderings on Problem B search effort; the worst case stays
exponential. Not claimed: a polynomial algorithm for Problem B, or that the k = 1 DP solves general k.
