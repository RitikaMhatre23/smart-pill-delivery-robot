"""
Train the static vs dynamic obstacle classifier.

Input CSV (made by obstacle_bridge.py --log): columns  distance,label,session
Each session is cut into 1-second windows, converted to features and used to
train both an SVM and a Decision Tree. The better model is saved.

Usage:
    python train_classifier.py data.csv
"""
import sys

import joblib
import numpy as np
import pandas as pd
from sklearn.metrics import classification_report, confusion_matrix
from sklearn.model_selection import train_test_split
from sklearn.pipeline import make_pipeline
from sklearn.preprocessing import StandardScaler
from sklearn.svm import SVC
from sklearn.tree import DecisionTreeClassifier

from features import WINDOW, extract_features, FEATURE_NAMES


def build_dataset(df):
    X, y = [], []
    for _, grp in df.groupby("session"):
        dist = grp["distance"].to_numpy()
        label = grp["label"].iloc[0]
        for start in range(0, len(dist) - WINDOW + 1, WINDOW // 2):  # 50% overlap
            X.append(extract_features(dist[start:start + WINDOW]))
            y.append(label)
    return np.array(X), np.array(y)


def main(path):
    df = pd.read_csv(path)
    X, y = build_dataset(df)
    print(f"{len(X)} windows | classes: {dict(zip(*np.unique(y, return_counts=True)))}")

    X_tr, X_te, y_tr, y_te = train_test_split(X, y, test_size=0.25, stratify=y, random_state=42)

    models = {
        "SVM": make_pipeline(StandardScaler(), SVC(kernel="rbf", C=10, gamma="scale")),
        "DecisionTree": DecisionTreeClassifier(max_depth=5, random_state=42),
    }

    best_name, best_model, best_acc = None, None, -1
    for name, model in models.items():
        model.fit(X_tr, y_tr)
        pred = model.predict(X_te)
        acc = (pred == y_te).mean()
        print(f"\n=== {name}: accuracy {acc:.3f} ===")
        print(confusion_matrix(y_te, pred))
        print(classification_report(y_te, pred))
        if acc > best_acc:
            best_name, best_model, best_acc = name, model, acc

    tree = models["DecisionTree"]
    print("\nDecision Tree feature importance:")
    for n, imp in sorted(zip(FEATURE_NAMES, tree.feature_importances_), key=lambda p: -p[1]):
        print(f"  {n:>14}: {imp:.3f}")

    joblib.dump(best_model, "obstacle_model.joblib")
    print(f"\nSaved {best_name} (accuracy {best_acc:.3f}) -> obstacle_model.joblib")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit("usage: python train_classifier.py data.csv")
    main(sys.argv[1])
