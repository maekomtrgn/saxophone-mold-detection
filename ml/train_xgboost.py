"""Train and evaluate an XGBoost baseline on chronological ThingSpeak data."""

import argparse
import math
from pathlib import Path

import joblib
import pandas as pd
from sklearn.metrics import (
    accuracy_score,
    classification_report,
    confusion_matrix,
    roc_auc_score,
)
from xgboost import XGBClassifier

FEATURE_COLUMNS = ["field1", "field2", "field3", "field4"]
FEATURE_NAMES = {
    "field1": "Temperature (°C)",
    "field2": "Humidity (%)",
    "field3": "Gas Resistance (Ohms)",
    "field4": "Pressure (hPa)",
}
LABEL_COLUMN = "field5"


def non_negative_int(value: str) -> int:
    """Parse a non-negative integer CLI argument."""
    try:
        parsed = int(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError("must be a non-negative integer") from error
    if parsed < 0:
        raise argparse.ArgumentTypeError("must be a non-negative integer")
    return parsed


def test_size_fraction(value: str) -> float:
    """Parse a test fraction strictly between zero and one."""
    try:
        parsed = float(value)
    except ValueError as error:
        raise argparse.ArgumentTypeError("must be a number between 0 and 1") from error
    if not 0 < parsed < 1:
        raise argparse.ArgumentTypeError("must be greater than 0 and less than 1")
    return parsed


def remove_transition_rows(data: pd.DataFrame, rows_to_drop: int) -> pd.DataFrame:
    """Drop rows from the first observed label switch onward for the given window."""
    if rows_to_drop == 0:
        return data

    labels = data[LABEL_COLUMN].to_numpy()
    transitions = [
        index
        for index in range(1, len(labels))
        if labels[index] != labels[index - 1]
    ]
    if not transitions:
        return data

    start = transitions[0]
    end = min(len(data), start + rows_to_drop)
    return pd.concat([data.iloc[:start], data.iloc[end:]])


def load_dataset(
    csv_path: Path,
    drop_initial_rows: int,
    drop_transition_rows: int,
) -> tuple[pd.DataFrame, pd.Series]:
    """Load, order, validate, and preprocess ThingSpeak fields."""
    data = pd.read_csv(csv_path)
    required_columns = FEATURE_COLUMNS + [LABEL_COLUMN]
    missing_columns = [column for column in required_columns if column not in data]
    if missing_columns:
        raise ValueError(
            "CSV is missing ThingSpeak columns: " + ", ".join(missing_columns)
        )

    if "created_at" in data.columns:
        data["_parsed_timestamp"] = pd.to_datetime(
            data["created_at"],
            errors="coerce",
            utc=True,
        )
        data = (
            data.dropna(subset=["_parsed_timestamp"])
            .sort_values("_parsed_timestamp", kind="mergesort")
        )

    if drop_initial_rows >= len(data):
        raise ValueError(
            f"Cannot drop {drop_initial_rows} initial rows: "
            f"only {len(data)} rows are available."
        )
    data = data.iloc[drop_initial_rows:][required_columns]
    data = data.apply(pd.to_numeric, errors="coerce").dropna()
    labels = data[LABEL_COLUMN]
    if not labels.isin([0, 1]).all():
        raise ValueError("Label field5 must contain only 0 (Control) or 1 (Fungi).")

    valid_rows = (
        data["field1"].between(-40, 85)
        & data["field2"].between(0, 100)
        & (data["field3"] > 0)
        & data["field4"].between(300, 1100)
    )
    data = data.loc[valid_rows].copy()
    data = remove_transition_rows(data, drop_transition_rows)

    labels = data[LABEL_COLUMN].astype(int)
    class_counts = labels.value_counts()
    if class_counts.size != 2:
        found_labels = sorted(class_counts.index.tolist())
        raise ValueError(
            "Both labels (0 = Control, 1 = Fungi) are required after preprocessing; "
            f"found {found_labels}."
        )
    if class_counts.min() < 4:
        raise ValueError(
            "At least four valid rows per label are required after preprocessing."
        )

    return data[FEATURE_COLUMNS], labels


def chronological_split(
    features: pd.DataFrame,
    labels: pd.Series,
    test_size: float,
) -> tuple[pd.DataFrame, pd.DataFrame, pd.Series, pd.Series]:
    """Split each label chronologically so both partitions contain both classes."""
    train_feature_parts = []
    test_feature_parts = []
    train_label_parts = []
    test_label_parts = []

    for label in (0, 1):
        class_features = features.loc[labels == label]
        class_labels = labels.loc[labels == label]
        test_rows = math.ceil(len(class_features) * test_size)
        split_index = len(class_features) - test_rows
        if split_index < 2 or test_rows < 2:
            raise ValueError(
                f"Label {label} needs at least two rows in both train and test "
                f"partitions for test_size={test_size}; found {len(class_features)}."
            )

        train_feature_parts.append(class_features.iloc[:split_index])
        test_feature_parts.append(class_features.iloc[split_index:])
        train_label_parts.append(class_labels.iloc[:split_index])
        test_label_parts.append(class_labels.iloc[split_index:])

    train_features = pd.concat(train_feature_parts)
    test_features = pd.concat(test_feature_parts)
    train_labels = pd.concat(train_label_parts)
    test_labels = pd.concat(test_label_parts)
    return train_features, test_features, train_labels, test_labels


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("csv_path", type=Path, help="Path to a ThingSpeak CSV export")
    parser.add_argument(
        "--test-size",
        type=test_size_fraction,
        default=0.25,
        help="Fraction of each label's latest rows reserved for testing (default: 0.25)",
    )
    parser.add_argument(
        "--drop-initial-rows",
        type=non_negative_int,
        default=40,
        help="Initial rows to discard for sensor stabilization (default: 40)",
    )
    parser.add_argument(
        "--drop-transition-rows",
        type=non_negative_int,
        default=60,
        help="Rows to discard after the first label switch (default: 60)",
    )
    parser.add_argument(
        "--model-out",
        type=Path,
        default=Path("ml/model.joblib"),
        help="Path to save the trained model (default: ml/model.joblib)",
    )
    args = parser.parse_args()

    if not args.csv_path.is_file():
        parser.error(f"CSV file not found: {args.csv_path}")

    features, labels = load_dataset(
        args.csv_path,
        drop_initial_rows=args.drop_initial_rows,
        drop_transition_rows=args.drop_transition_rows,
    )
    (
        train_features,
        test_features,
        train_labels,
        test_labels,
    ) = chronological_split(features, labels, args.test_size)

    class_counts = train_labels.value_counts()
    scale_pos_weight = class_counts[0] / class_counts[1]
    model = XGBClassifier(
        n_estimators=200,
        max_depth=4,
        learning_rate=0.05,
        eval_metric="logloss",
        random_state=42,
        scale_pos_weight=scale_pos_weight,
    )
    model.fit(train_features, train_labels)

    predictions = model.predict(test_features)
    probabilities = model.predict_proba(test_features)[:, 1]
    print(f"Training rows: {len(train_features)}")
    print(f"Test rows: {len(test_features)}")
    print(f"Scale positive weight: {scale_pos_weight:.3f}")
    print(f"Accuracy: {accuracy_score(test_labels, predictions):.3f}")
    print(f"ROC AUC:  {roc_auc_score(test_labels, probabilities):.3f}")
    print("Confusion matrix (rows = actual, columns = predicted; labels 0, 1):")
    print(confusion_matrix(test_labels, predictions, labels=[0, 1]))
    print(
        classification_report(
            test_labels,
            predictions,
            labels=[0, 1],
            target_names=["Control", "Fungi"],
            zero_division=0,
        )
    )

    args.model_out.parent.mkdir(parents=True, exist_ok=True)
    joblib.dump(model, args.model_out)
    print(f"Saved model: {args.model_out}")
    print("Feature importances:")
    importances = sorted(
        zip(FEATURE_COLUMNS, model.feature_importances_),
        key=lambda item: item[1],
        reverse=True,
    )
    for column, importance in importances:
        print(f"  {FEATURE_NAMES[column]} ({column}): {importance:.4f}")


if __name__ == "__main__":
    main()
