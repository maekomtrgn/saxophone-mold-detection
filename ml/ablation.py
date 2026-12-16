"""Feature ablation: test which ThingSpeak features can separate Control vs Fungi."""

from pathlib import Path
import pandas as pd
from sklearn.metrics import accuracy_score, roc_auc_score, confusion_matrix
from xgboost import XGBClassifier

CSV_PATH = Path("data/processed/thingspeak_clean.csv")
DROP_INITIAL = 40
DROP_TRANSITION = 60

FEATURE_SETS = {
    "All (Temp+Hum+Gas+Press)": ["field1", "field2", "field3", "field4"],
    "No Pressure (Temp+Hum+Gas)": ["field1", "field2", "field3"],
    "Hum+Gas": ["field2", "field3"],
    "Gas only": ["field3"],
    "Humidity only": ["field2"],
    "Temperature only": ["field1"],
    "Pressure only": ["field4"],
}

def load_and_preprocess():
    df = pd.read_csv(CSV_PATH)
    df["ts"] = pd.to_datetime(df["created_at"], utc=True)
    df = df.sort_values("ts", kind="mergesort").reset_index(drop=True)

    # Drop initial warm-up rows
    df = df.iloc[DROP_INITIAL:].reset_index(drop=True)

    # Drop transition rows right after first label switch (0 -> 1)
    labels = df["field5"].to_numpy()
    switches = [i for i in range(1, len(labels)) if labels[i] != labels[i - 1]]
    if switches and DROP_TRANSITION > 0:
        start = switches[0]
        end = min(len(df), start + DROP_TRANSITION)
        df = pd.concat([df.iloc[:start], df.iloc[end:]]).reset_index(drop=True)

    return df

def chronological_split(df):
    train_idx, test_idx = [], []
    for label in (0, 1):
        idx = df.index[df["field5"] == label].tolist()
        split = int(len(idx) * 0.75)
        train_idx.extend(idx[:split])
        test_idx.extend(idx[split:])
    return train_idx, test_idx

def run(df, name, features):
    train_idx, test_idx = chronological_split(df)
    Xtr = df.loc[train_idx, features]
    Xte = df.loc[test_idx, features]
    ytr = df.loc[train_idx, "field5"].astype(int)
    yte = df.loc[test_idx, "field5"].astype(int)

    model = XGBClassifier(
        n_estimators=200,
        max_depth=4,
        learning_rate=0.05,
        eval_metric="logloss",
        random_state=42,
    )
    model.fit(Xtr, ytr)
    pred = model.predict(Xte)
    prob = model.predict_proba(Xte)[:, 1]

    acc = accuracy_score(yte, pred)
    auc = roc_auc_score(yte, prob)
    cm = confusion_matrix(yte, pred, labels=[0, 1])
    print(f"\n=== {name} ===")
    print(f"Features: {features}")
    print(f"Accuracy: {acc:.3f}  ROC AUC: {auc:.3f}")
    print(f"Confusion matrix: {cm.tolist()}")

def main():
    df = load_and_preprocess()
    print(f"Rows after warm-up + transition drop: {len(df)}")
    print(df["field5"].value_counts().sort_index().to_string())
    for name, features in FEATURE_SETS.items():
        run(df, name, features)

if __name__ == "__main__":
    main()