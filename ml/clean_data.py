"""Clean raw ThingSpeak export into processed Control/Fungi windows."""

from pathlib import Path
import pandas as pd

RAW_PATH = Path("data/raw/thingspeak.csv")
OUT_PATH = Path("data/processed/thingspeak_clean.csv")

# Local times recorded in protocol (UTC+8)
TZ_LOCAL = "Asia/Shanghai"  # UTC+8

CONTROL_START = pd.Timestamp("2026-12-15 00:45:00", tz=TZ_LOCAL)
CONTROL_END   = pd.Timestamp("2026-12-15 09:53:00", tz=TZ_LOCAL)
FUNGI_START   = pd.Timestamp("2026-12-15 12:42:00", tz=TZ_LOCAL)
FUNGI_END     = pd.Timestamp("2026-12-15 22:13:00", tz=TZ_LOCAL)

def main() -> None:
    df = pd.read_csv(RAW_PATH)

    required = ["created_at", "field1", "field2", "field3", "field4", "field5"]
    missing = [c for c in required if c not in df.columns]
    if missing:
        raise ValueError(f"Missing columns: {missing}")

    # Parse CSV timestamps as UTC and convert to local UTC+8
    df["ts_utc"] = pd.to_datetime(df["created_at"], errors="coerce", utc=True)
    df = df.dropna(subset=["ts_utc"])
    df["ts_local"] = df["ts_utc"].dt.tz_convert(TZ_LOCAL)

    for col in ["field1", "field2", "field3", "field4", "field5"]:
        df[col] = pd.to_numeric(df[col], errors="coerce")
    df = df.dropna(subset=["field1", "field2", "field3", "field4", "field5"])

    in_control = (
        (df["field5"] == 0)
        & (df["ts_local"] >= CONTROL_START)
        & (df["ts_local"] <= CONTROL_END)
    )
    in_fungi = (
        (df["field5"] == 1)
        & (df["ts_local"] >= FUNGI_START)
        & (df["ts_local"] <= FUNGI_END)
    )

    valid_physics = (
        df["field1"].between(10, 40)
        & df["field2"].between(0, 100)
        & (df["field3"] > 5000)
        & df["field4"].between(950, 1050)
    )

    clean = df.loc[(in_control | in_fungi) & valid_physics].copy()
    clean = clean.sort_values("ts_utc", kind="mergesort")

    print("Cleaned counts per label:")
    print(clean["field5"].value_counts().sort_index())
    print("\nTime ranges per label (UTC):")
    print(clean.groupby("field5")["ts_utc"].agg(["min", "max", "count"]))
    print("\nTime ranges per label (Local UTC+8):")
    print(clean.groupby("field5")["ts_local"].agg(["min", "max", "count"]))

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    clean.to_csv(OUT_PATH, index=False)
    print(f"\nSaved {len(clean)} rows to {OUT_PATH}")

if __name__ == "__main__":
    main()