#!/usr/bin/env python3
"""Selects a development subset from the results of a full run of benchmark.py, for runs that take minutes.

From each family (a top-level directory below the directory that contains all the benchmarks), it takes
  - all benchmarks solved in under 0.1 s or not supported,
  - up to 15 benchmarks solved in 0.1-8 s, evenly spread by their rank in CPU time,
  - up to 4 timeouts, evenly spread in name order.
The upper bound keeps out benchmarks solved close to the default CPU limit of 10 s, whose result depends on
timing noise.

Writes the subset to standard output as a list that benchmark.py reads.

Example, run from the repository root:
  scripts/select_dev_subset.py benchmarks/results/534fc9e.csv > scripts/qf_lra_dev.txt
"""

import argparse
import csv
import os
import pathlib
from collections import defaultdict

TRIVIAL_TIME = 0.1  # Seconds
MAX_TIME = 8  # Seconds
SOLVED_PER_FAMILY = 15
TIMEOUTS_PER_FAMILY = 4


def spread(items, count):
    """Returns at most count items of the sorted list items, evenly spread from the first to the last"""
    if len(items) <= count:
        return items
    return [items[round(i * (len(items) - 1) / (count - 1))] for i in range(count)]


def select(rows):
    root = os.path.commonpath([row["benchmark"] for row in rows])
    families = defaultdict(list)
    for row in rows:
        families[pathlib.Path(row["benchmark"]).relative_to(root).parts[0]].append(row)
    selected = []
    for family in families.values():
        solved = sorted((float(row["cpu_time"]), row["benchmark"]) for row in family if row["result"] == "solved")
        selected += [benchmark for time, benchmark in solved if time < TRIVIAL_TIME]
        selected += [row["benchmark"] for row in family if row["result"] == "unsupported"]
        selected += spread([benchmark for time, benchmark in solved if TRIVIAL_TIME <= time < MAX_TIME],
                           SOLVED_PER_FAMILY)
        selected += spread(sorted(row["benchmark"] for row in family if row["result"] == "timeout"),
                           TIMEOUTS_PER_FAMILY)
    return root, sorted(selected)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("results", type=pathlib.Path, help="CSV file of a full run of benchmark.py")
    args = parser.parse_args()
    with open(args.results, newline="") as file:
        rows = list(csv.DictReader(file))
    root, benchmarks = select(rows)
    print(f"# Development subset of the benchmarks in {root}, for runs that take minutes.")
    print(f"# Selected by scripts/select_dev_subset.py from the results {args.results.name}. "
          "Paths are relative to the repository root.")
    for benchmark in benchmarks:
        print(benchmark)


if __name__ == "__main__":
    main()
