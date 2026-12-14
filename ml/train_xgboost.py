"""Train a baseline XGBoost classifier from a ThingSpeak CSV export."""

import argparse
from pathlib import Path

import pandas as pd
from sklearn.metrics import accuracy_score, roc_auc_score
from sklearn.model_selection import train_test_split
from xgboost import XGBClassifier

FEATURE_COLUMNS = ["field1", "field2", "field3", "field4"]
LABEL_COLUMN = "field5"


def load_dataset(csv_path: Path) -> tuple[pd.DataFrame, pd.Series]:
    """Load ThingSpeak fields, coerce numeric values, and drop incomplete rows."""
    data = pd.read_csv(csv_path)
    required_columns = FEATURE_COLUMNS + [LABEL_COLUMN]
    missing_columns = [column for column in required_columns if column not in data]
    if missing_columns:
        raise ValueError(
            "CSV is missing ThingSpeak columns: " + ", ".join(missing_columns)
        )

    data = data[required_columns].apply(pd.to_numeric, errors="coerce").dropna()
    labels = data[LABEL_COLUMN]
    if not labels.isin([0, 1]).all():
        raise ValueError("Label field5 must contain only 0 (Control) or 1 (Fungi).")
    labels = labels.astype(int)
    if labels.value_counts().size != 2 or labels.value_counts().min() < 4:
        raise ValueError("Provide at least four valid rows for each label.")

    return data[FEATURE_COLUMNS], labels


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_path", type=Path, help="Path to a ThingSpeak CSV export")
    args = parser.parse_args()

    # TODO: Run only on real labelled ThingSpeak observations; no sample data is provided.
    # TODO: Use experiment-aware validation when run/session identifiers are available.
    features, labels = load_dataset(args.csv_path)
    train_features, test_features, train_labels, test_labels = train_test_split(
        features,
        labels,
        test_size=0.25,
        random_state=42,
        stratify=labels,
    )

    model = XGBClassifier(
        n_estimators=200,
        max_depth=4,
        learning_rate=0.05,
        eval_metric="logloss",
        random_state=42,
    )
    model.fit(train_features, train_labels)

    predictions = model.predict(test_features)
    probabilities = model.predict_proba(test_features)[:, 1]
    print(f"Accuracy: {accuracy_score(test_labels, predictions):.3f}")
    print(f"ROC AUC:  {roc_auc_score(test_labels, probabilities):.3f}")


if __name__ == "__main__":
    main()
