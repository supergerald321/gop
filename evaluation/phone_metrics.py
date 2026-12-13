"""Compare the original phone formula and the learned model on matched phones."""
import argparse
import csv
import json
import math
import statistics
from pathlib import Path

from fit_phones import FEATURES, matched_phones


def report(rows, records):
    groups = {"all": [], "children": [], "adults": []}
    centered = []
    for row in rows:
        if row["status"] != "0":
            continue
        scores = list(map(float, row["phone_scores"].split()))
        features = list(map(float, row["features"].split()))
        clip = []
        for i, rating in matched_phones(row, records[row["id"]]):
            start = i * FEATURES
            fit, agreement, relative = features[start + 1:start + 4]
            old = 100 * math.sqrt(.5 * fit + .2 * agreement + .3 * relative)
            clip.append((rating * 100, old, scores[i]))
        if not clip:
            continue
        groups["all"].extend(clip)
        groups["children" if int(row["age"]) < 18 else "adults"].extend(clip)
        means = list(map(statistics.mean, zip(*clip)))
        centered.extend(tuple(v - m for v, m in zip(point, means)) for point in clip)
    for name, points in groups.items():
        truth, old, new = zip(*points)
        print(name, len(points))
        for mode, scores in [("prior", old), ("standard", new),
                             ("strict", [s * s / 100 for s in new])]:
            corr = statistics.correlation(truth, scores)
            mae = statistics.mean(abs(a - b) for a, b in zip(truth, scores))
            hits = sum(t <= 50 and s < 50 for t, s in zip(truth, scores))
            flags = sum(s < 50 for s in scores)
            errors = sum(t <= 50 for t in truth)
            print(f"{mode}: r={corr:.4f} MAE={mae:.2f} hits={hits}/{errors} flags={flags}")
    # Median fitted grade for errors on the accepted training readings.
    flags = [t for t, _, score in groups["all"] if score < 88.8]
    print("Training cutoff 88.8:", sum(t <= 50 for t in flags), "hits in", len(flags), "flags")
    truth, old, new = zip(*centered)
    print("Within recordings, prior and standard:",
          statistics.correlation(truth, old), statistics.correlation(truth, new))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("test_csv", type=Path)
    parser.add_argument("scores_json", type=Path)
    args = parser.parse_args()
    with args.test_csv.open() as source:
        report(csv.DictReader(source), json.loads(args.scores_json.read_text()))
