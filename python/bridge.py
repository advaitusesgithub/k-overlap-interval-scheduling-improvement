"""Bridge between the Python UI and the C++ engine (engine / gen executables).

Every algorithmic decision happens inside the C++ engine. This module only writes the
dataset to a temporary CSV, runs the executable and parses its JSON output.
"""
from __future__ import annotations

import io
import json
import os
import subprocess
import tempfile
from pathlib import Path

import pandas as pd

REPO_ROOT = Path(__file__).resolve().parent.parent
CSV_COLUMNS = ["id", "start", "end", "profit"]


def results_dir() -> Path:
    """Where bench / plot_results.py write their output. KOIS_RESULTS_DIR overrides it."""
    return Path(os.environ.get("KOIS_RESULTS_DIR", REPO_ROOT / "experiments" / "results"))


class EngineError(RuntimeError):
    """Raised when the engine cannot be found, fails, or rejects its input."""


def find_executable(name: str) -> Path:
    """Locate build/<name>[.exe]. KOIS_BUILD_DIR overrides the build directory."""
    exe = name + (".exe" if os.name == "nt" else "")
    dirs = []
    if os.environ.get("KOIS_BUILD_DIR"):
        dirs.append(Path(os.environ["KOIS_BUILD_DIR"]))
    dirs += [REPO_ROOT / "build", REPO_ROOT / "build" / "Release", REPO_ROOT / "build" / "Debug"]
    for d in dirs:
        if (d / exe).is_file():
            return d / exe
    raise EngineError(
        f"Could not find '{exe}'. Build the C++ engine first:\n"
        f"  cmake -S . -B build -G \"MinGW Makefiles\"\n  cmake --build build"
    )


def _run(cmd: list[str], timeout: float) -> dict:
    try:
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    except subprocess.TimeoutExpired as exc:
        raise EngineError(f"Engine timed out after {timeout:.0f}s. Lower n, lower B, or set a node limit.") from exc
    out = proc.stdout.strip()
    try:
        data = json.loads(out)
    except json.JSONDecodeError as exc:
        raise EngineError(f"Engine returned unreadable output: {out[:200]!r} {proc.stderr[:200]!r}") from exc
    if proc.returncode != 0 or "error" in data:
        raise EngineError(data.get("error", f"engine exited with code {proc.returncode}"))
    return data


def _with_csv(df: pd.DataFrame, fn):
    # A temp *directory* (not NamedTemporaryFile) so this also works on Windows.
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "input.csv"
        df[CSV_COLUMNS].to_csv(path, index=False)
        return fn(str(path))


def engine_info(df: pd.DataFrame, edges: bool = False, timeout: float = 60) -> dict:
    """Dataset statistics computed by the C++ sweep line (max concurrency, conflict edges, ...)."""
    exe = str(find_executable("engine"))

    def go(path):
        cmd = [exe, "--mode", "info", "--input", path]
        if edges:
            cmd += ["--edges", "1"]
        return _run(cmd, timeout)

    return _with_csv(df, go)


def run_engine(
    df: pd.DataFrame,
    mode: str,
    algo: str,
    *,
    k: int | None = None,
    B: int | None = None,
    order: str | None = None,
    incumbent: bool | None = None,
    bound: bool | None = None,
    limit: int | None = None,
    split: bool | None = None,
    pareto: bool | None = None,
    timeout: float = 120,
) -> dict:
    """Run one algorithm. Returns the engine's JSON dict (raises EngineError on failure)."""
    exe = str(find_executable("engine"))

    def go(path):
        cmd = [exe, "--mode", mode, "--algo", algo, "--input", path]
        if mode == "A":
            cmd += ["--k", str(int(k if k is not None else 1))]
            if limit:
                cmd += ["--limit", str(int(limit))]
        else:
            cmd += ["--B", str(int(B if B is not None else 0))]
            if order:
                cmd += ["--order", order]
            if incumbent is not None and algo == "bnb":
                cmd += ["--incumbent", "1" if incumbent else "0"]
            if bound is not None and algo == "bnb":
                cmd += ["--bound", "1" if bound else "0"]
            if split is not None and algo == "dp_sweep":
                cmd += ["--split", "1" if split else "0"]
            if pareto is not None and algo == "dp_sweep":
                cmd += ["--pareto", "1" if pareto else "0"]
            if limit:
                cmd += ["--limit", str(int(limit))]
        return _run(cmd, timeout)

    return _with_csv(df, go)


def generate_instance(n: int, density: float, seed: int, maxlen: int = 10, maxw: int = 100) -> pd.DataFrame:
    """Reproducible random instance from the C++ generator (same one the benchmarks use)."""
    exe = str(find_executable("gen"))
    cmd = [exe, "--n", str(int(n)), "--density", str(float(density)), "--seed", str(int(seed)),
           "--maxlen", str(int(maxlen)), "--maxw", str(int(maxw))]
    proc = subprocess.run(cmd, capture_output=True, text=True, timeout=60)
    if proc.returncode != 0:
        raise EngineError(proc.stderr.strip() or "generator failed")
    return pd.read_csv(io.StringIO(proc.stdout))
