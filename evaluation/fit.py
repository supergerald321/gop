"""Generate calibration.h from a complete SpeechOcean762 training run."""
import argparse
import csv
from pathlib import Path


def fit(rows):
    # Pool sparse age bins towards the common curve. Five observations
    # per pooled bin regularize the tails towards a linear grade.
    curves = []
    for group in ("pooled", "child", "adult"):
        bins = [[] for _ in range(11)]
        for row in rows:
            if not row["quality"]:
                continue
            if group != "pooled" and (group == "child") != (int(row["age"]) < 18):
                continue
            index = round(float(row["quality"]) * 10)
            bins[index].append(10 * float(row["accuracy"]))
        curve = [0.]
        for i in range(1, 10):
            prior, weight = (curves[0][i], 50) if curves else (10 * i, 5)
            estimate = (sum(bins[i]) + prior * weight) / (len(bins[i]) + weight)
            curve.append(max(curve[-1], estimate))
        curves.append(curve + [100.])
    return curves


def write_header(curves, output):
    print("// SpeechOcean762 training split. Rows are pooled, under 18, and 18+.", file=output)
    print("// Columns are quality bin centers 0.0 through 1.0 in steps of 0.1.", file=output)
    print("static const double calibration[3][11] = {", file=output)
    for curve in curves:
        print("    {" + ", ".join(f"{grade:.2f}" for grade in curve) + "},", file=output)
    print("};", file=output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("training_csv", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    with args.training_csv.open() as source:
        rows = list(csv.DictReader(source))
    if len(rows) != 2500 or len({row["id"] for row in rows}) != 2500:
        parser.error("Expected the complete training split")
    with args.output.open("w") as output:
        write_header(fit(rows), output)
