#!/usr/bin/env python3
"""Compares two result files of benchmark.py: a baseline and a new run.

Reports, in this order:
  - wrong answers in the new run, and benchmarks where the runs give different definite answers
    (one of them is wrong, even if the expected status is unknown)
  - benchmarks solved by only one of the runs
  - for benchmarks solved by both runs and not trivial (at least 0.1 s of CPU time in one of the runs):
    the change of the CPU time and of each statistic, as the geometric mean of the ratios
    new / baseline, and the benchmarks that changed most

Only benchmarks present in both files are compared. CPU times are comparable only between
runs on the same machine with the same number of jobs; statistics are deterministic.

Example:
  scripts/compare.py baseline.csv new.csv

Exits with 1 if the new run has a wrong answer or disagrees with the baseline.
"""

import argparse
import csv
import math
import sys
from collections import Counter

FIXED_FIELDS = ["benchmark", "expected", "answer", "result", "cpu_time", "exit_code", "detail", "proof"]
RESULTS = ["solved", "wrong", "unknown", "timeout", "unsupported", "error"]
CPU_TIME_FLOOR = 0.1  # Seconds; benchmarks solved faster are trivial, and their times are too noisy to compare


def load(path):
    with open(path, newline="") as file:
        return {row["benchmark"]: row for row in csv.DictReader(file)}


def contradict(first, second):
    return {first, second} == {"sat", "unsat"}


def ratio(old_row, new_row, metric):
    """Returns new / old, or None if a value is missing"""
    if not old_row.get(metric) or not new_row.get(metric):
        return None
    old, new = float(old_row[metric]), float(new_row[metric])
    if metric == "cpu_time":
        return max(new, CPU_TIME_FLOOR) / max(old, CPU_TIME_FLOOR)
    return (new + 1) / (old + 1)  # Counters can be zero


def percent(r):
    return f"{(r - 1) * 100:+.1f}%"


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("baseline", help="results of the baseline run")
    parser.add_argument("new", help="results of the new run")
    parser.add_argument("--metric", default="cpu_time", help="metric for the list of largest changes "
                        "(default: cpu_time; e.g., sat-conflicts)")
    parser.add_argument("--top", type=int, default=10, help="length of the list of largest changes (default: 10)")
    args = parser.parse_args()

    baseline, new = load(args.baseline), load(args.new)
    common = sorted(baseline.keys() & new.keys())
    if not common:
        sys.exit("The runs have no benchmarks in common; were they started from the same directory?")
    metrics = ["cpu_time"] + [field for field in new[common[0]] if field not in FIXED_FIELDS]
    if args.metric not in metrics:
        sys.exit(f"Unknown metric '{args.metric}'; the metrics are: {', '.join(metrics)}")
    print(f"{len(common)} benchmarks in both runs; {len(baseline.keys() - new.keys())} only in the baseline, "
          f"{len(new.keys() - baseline.keys())} only in the new run")
    for name, rows in (("baseline", baseline), ("new", new)):
        counts = Counter(rows[b]["result"] for b in common)
        print(f"  {name:<8} " + ", ".join(f"{result} {counts[result]}" for result in RESULTS))

    wrong = [b for b in common if new[b]["result"] == "wrong"]
    disagree = [b for b in common if contradict(baseline[b]["answer"], new[b]["answer"])]
    for b in wrong:
        print(f"WRONG: {b} (expected {new[b]['expected']}, answered {new[b]['answer']}) {new[b]['detail']}")
    for b in disagree:
        print(f"DISAGREE: {b} (baseline {baseline[b]['answer']}, new {new[b]['answer']})")

    gained = [b for b in common if new[b]["result"] == "solved" and baseline[b]["result"] != "solved"]
    lost = [b for b in common if baseline[b]["result"] == "solved" and new[b]["result"] != "solved"]
    print(f"\nSolved only by the new run: {len(gained)}")
    for b in gained:
        print(f"  {b} (baseline: {baseline[b]['result']}, {new[b]['cpu_time']}s)")
    print(f"Solved only by the baseline: {len(lost)}")
    for b in lost:
        print(f"  {b} (new: {new[b]['result']}, baseline {baseline[b]['cpu_time']}s)")

    solved = [b for b in common if baseline[b]["result"] == "solved" and new[b]["result"] == "solved"]
    compared = [b for b in solved if max(float(baseline[b]["cpu_time"]), float(new[b]["cpu_time"])) >= CPU_TIME_FLOOR]
    print(f"\nSolved by both: {len(solved)}; geometric means of new / baseline over the {len(compared)} "
          f"that took at least {CPU_TIME_FLOOR}s in one of the runs")
    for metric in metrics:
        ratios = [r for b in compared if (r := ratio(baseline[b], new[b], metric)) is not None]
        if ratios:
            print(f"  {metric:<22} {percent(math.exp(sum(math.log(r) for r in ratios) / len(ratios))):>8}")
        else:
            print(f"  {metric:<22}      n/a  (no values in both runs)")

    changes = sorted(((r, b) for b in compared if (r := ratio(baseline[b], new[b], args.metric)) not in (None, 1)),
                     key=lambda change: abs(math.log(change[0])), reverse=True)
    print(f"\nLargest changes of {args.metric}:")
    for r, b in changes[:args.top]:
        print(f"  {percent(r):>9}  {baseline[b][args.metric]} -> {new[b][args.metric]}  {b}")
    return 1 if wrong or disagree else 0


if __name__ == "__main__":
    sys.exit(main())
