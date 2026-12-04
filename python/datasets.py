"""Dataset helpers: bundled samples, validation and CSV conversion (presentation-side checks;
the C++ engine validates again and remains the authority)."""
from __future__ import annotations

import pandas as pd

from bridge import CSV_COLUMNS

SAMPLES = {
    "Proposal sample (5 intervals)": [
        ("A", 1, 4, 40), ("B", 3, 5, 35), ("C", 5, 7, 30), ("D", 6, 9, 55), ("E", 9, 11, 20)],
    "Conflict-budget sample (6 intervals)": [
        ("A", 1, 4, 40), ("B", 3, 6, 35), ("C", 5, 8, 30), ("D", 7, 10, 55), ("E", 2, 9, 45), ("F", 9, 12, 20)],
    "College workshops (12 intervals)": [
        ("W1", 9, 11, 50), ("W2", 10, 13, 90), ("W3", 11, 12, 40), ("W4", 12, 15, 60),
        ("W5", 13, 16, 70), ("W6", 14, 17, 30), ("W7", 15, 18, 80), ("W8", 9, 10, 20),
        ("W9", 16, 19, 55), ("W10", 17, 20, 45), ("W11", 10, 12, 35), ("W12", 18, 21, 65)],
}


def sample(name: str) -> pd.DataFrame:
    return pd.DataFrame(SAMPLES[name], columns=CSV_COLUMNS)


def validate(df: pd.DataFrame) -> tuple[list[str], pd.DataFrame | None]:
    """Return (errors, cleaned_df). cleaned_df is None when errors is non-empty."""
    errors: list[str] = []
    if list(df.columns) != CSV_COLUMNS:
        return [f"Columns must be exactly {CSV_COLUMNS}, got {list(df.columns)}"], None
    if df.empty:
        return ["The dataset has no intervals."], None
    out = pd.DataFrame()
    out["id"] = df["id"].astype(str).str.strip()
    for col in ("start", "end", "profit"):
        num = pd.to_numeric(df[col], errors="coerce")
        for i in df.index[num.isna()]:
            errors.append(f"row {i + 2}: invalid {col} '{df.at[i, col]}'")
        for i in df.index[(num.notna()) & (num != num.round())]:
            errors.append(f"row {i + 2}: {col} must be an integer")
        out[col] = num
    for i in out.index[out["id"] == ""]:
        errors.append(f"row {i + 2}: empty id")
    for i in out.index[out["id"].duplicated(keep="first") & (out["id"] != "")]:
        errors.append(f"row {i + 2}: duplicate id '{out.at[i, 'id']}'")
    if not errors:
        for i in out.index[out["start"] >= out["end"]]:
            errors.append(f"row {i + 2}: start must be < end")
        for i in out.index[out["profit"] <= 0]:
            errors.append(f"row {i + 2}: profit must be positive")
    if errors:
        return errors, None
    for col in ("start", "end", "profit"):
        out[col] = out[col].astype("int64")
    return [], out.reset_index(drop=True)


def to_csv_bytes(df: pd.DataFrame) -> bytes:
    return df[CSV_COLUMNS].to_csv(index=False).encode("utf-8")
