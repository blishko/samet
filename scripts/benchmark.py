#!/usr/bin/env python3
"""Runs samet on SMT-LIB benchmarks and records answers, CPU times and statistics.

BENCHMARKS are .smt2 files, directories (searched recursively for .smt2 files),
or text files listing one benchmark path per line (relative to the current
directory; empty lines and lines starting with # are ignored).

Each benchmark is classified as:
  wrong        sat or unsat, contradicting the expected status (even if the solver fails afterwards)
  timeout      the CPU time limit was reached
  unsupported  the solver hit a missing implementation
  error        anything else that is not an answer, e.g., a crash or a parse error
  solved       sat or unsat, matching the expected status (or no status is known)
  unknown      the solver answered unknown

With --dolmen, the solver also prints models, and dolmen checks them. A wrong model counts as a wrong answer. If
dolmen cannot check a model, the result stays the same, and the summary lists the benchmark. The CPU time includes
computing the model, but not dolmen.

With --carcara, the solver also prints proofs, and carcara checks them. A wrong proof counts as a wrong answer. If
carcara cannot read the benchmark or takes too long, the result stays the same, and the summary lists the benchmark.
The CPU time includes writing the proof, but not carcara. The solver does not preprocess the formulas in this mode.

Example, run from the repository root:
  scripts/benchmark.py --solver build/src/samet --output results.csv benchmarks/non-incremental/QF_LRA

Exits with 1 if any answer is wrong.
"""

import argparse
import concurrent.futures
import csv
import math
import os
import pathlib
import re
import resource
import signal
import subprocess
import sys
from collections import Counter

STATUS_PATTERN = re.compile(r"\(set-info\s+:status\s+(sat|unsat|unknown)\s*\)")
STATISTIC_PATTERN = re.compile(r":([\w-]+)\s+([^\s)]+)")
DOLMEN_OPTIONS = ["--strict=false", "--check-model=true", "--report-style=minimal", "--warn=-all"]  # As in SMT-COMP
WRONG_MODEL = "E:bad-model"  # Dolmen's message
CARCARA_OPTIONS = ["--no-color", "--expand-let-bindings", "--apply-function-defs"]  # As samet does
CARCARA_TIME_LIMIT = 60  # Seconds
RESULTS = ["solved", "wrong", "unknown", "timeout", "unsupported", "error"]


def collect_benchmarks(paths):
    benchmarks = set()
    for path in paths:
        if path.is_dir():
            benchmarks.update(path.rglob("*.smt2"))
        elif path.suffix == ".smt2":
            benchmarks.add(path)
        else:
            lines = (line.strip() for line in path.read_text().splitlines())
            benchmarks.update(pathlib.Path(line) for line in lines if line and not line.startswith("#"))
    return sorted(benchmarks)


def expected_status(path):
    with open(path, errors="replace") as file:
        for line in file:
            match = STATUS_PATTERN.search(line)
            if match:
                return match.group(1)
    return "unknown"


def classify(expected, answer, returncode, stderr, timed_out):
    if {expected, answer} == {"sat", "unsat"}:
        return "wrong"
    if timed_out:
        return "timeout"
    if "Missing implementation" in stderr:
        return "unsupported"
    if returncode != 0 or answer not in ("sat", "unsat", "unknown"):
        return "error"
    return "unknown" if answer == "unknown" else "solved"


def check_model(dolmen, path, solver_output):
    """Returns dolmen's message if the model is wrong or cannot be checked, and nothing if it is valid."""
    process = subprocess.run([dolmen, *DOLMEN_OPTIONS, path], input=solver_output, capture_output=True, text=True,
                             errors="replace")
    if process.returncode == 0:
        return ""
    return (process.stderr.strip().splitlines() or [f"dolmen: exit code {process.returncode}"])[-1]


def check_proof(carcara, path, solver_output):
    """Returns carcara's verdict (valid, holey, invalid) or "not checked", and its message if there is a problem."""
    try:
        process = subprocess.run([carcara, "check", *CARCARA_OPTIONS, "-", path], input=solver_output,
                                 capture_output=True, text=True, errors="replace", timeout=CARCARA_TIME_LIMIT)
    except subprocess.TimeoutExpired:
        return "not checked", "carcara: timeout"
    verdict = process.stdout.strip()
    if process.returncode == 0 and verdict in ("valid", "holey"):
        return verdict, ""
    message = (process.stderr.strip().splitlines() or [f"carcara: exit code {process.returncode}"])[0]
    # An error in another file is a problem with the benchmark
    return ("invalid" if "in file <stdin>" in process.stderr else "not checked"), message


def run_benchmark(solver, path, cpu_limit, memory_limit, dolmen, carcara):
    """Runs the solver on one benchmark. Must run in a single-threaded process, one benchmark at a time."""

    def set_limits():
        # The system can stop a process before its measured time reaches the limit, so leave some headroom
        system_limit = math.ceil(1.1 * cpu_limit)
        resource.setrlimit(resource.RLIMIT_CPU, (system_limit, system_limit + 1))
        resource.setrlimit(resource.RLIMIT_AS, (memory_limit, memory_limit))

    solver_input, script = path, None
    if dolmen or carcara:
        solver_input = "/dev/stdin"
        query = "(get-model)" if dolmen else "(get-proof)"
        script = path.read_text(errors="replace").replace("(check-sat)", "(check-sat)" + query)
    if carcara:
        script = "(set-option :produce-proofs true)" + script
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    try:
        process = subprocess.run([solver, "smt", "--stats", solver_input], input=script, capture_output=True, text=True,
                                 errors="replace", preexec_fn=set_limits, timeout=2 * cpu_limit + 10)
        stdout, stderr, returncode = process.stdout, process.stderr, process.returncode
    except subprocess.TimeoutExpired:  # Safety net, e.g., if the solver is blocked
        stdout, stderr, returncode = "", "", None
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu_time = (after.ru_utime - before.ru_utime) + (after.ru_stime - before.ru_stime)
    timed_out = returncode is None or returncode == -signal.SIGXCPU or cpu_time >= cpu_limit

    statistics = {}
    details = re.findall(r"^\(error .*", stdout, re.MULTILINE) if returncode else []
    for line in stderr.splitlines():
        if line.startswith("(:"):
            statistics.update(STATISTIC_PATTERN.findall(line))
        elif line.strip():
            details.append(line.strip())
    answer = stdout.partition("(")[0].strip()  # Without the model or proof
    expected = expected_status(path)
    result = classify(expected, answer, returncode, stderr, timed_out)
    detail = details[-1][:200] if details else ""  # E.g., where a missing implementation is
    if dolmen and answer == "sat" and result == "solved":
        detail = check_model(dolmen, path, stdout)
        if detail == WRONG_MODEL:
            result = "wrong"
    proof = {}
    if carcara and answer == "unsat" and result == "solved":
        verdict, detail = check_proof(carcara, path, stdout)
        proof = {"proof": verdict}
        if verdict == "invalid":
            result = "wrong"
    return {
        "benchmark": str(path),
        "expected": expected,
        "answer": answer,
        "result": result,
        "cpu_time": round(cpu_time, 3),
        "exit_code": returncode,
        "detail": detail,
        **proof,
        **statistics,
    }


def write_results(file, results):
    results = sorted(results, key=lambda result: result["benchmark"])
    writer = csv.DictWriter(file, fieldnames=list(dict.fromkeys(key for result in results for key in result)))
    writer.writeheader()
    writer.writerows(results)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("benchmarks", nargs="+", type=pathlib.Path, help="files, directories or lists of files")
    parser.add_argument("--solver", required=True, type=pathlib.Path, help="the samet binary")
    parser.add_argument("--output", required=True, type=pathlib.Path, help="CSV file for the results")
    parser.add_argument("--cpu-limit", type=int, default=10, help="CPU seconds per benchmark (default: 10)")
    parser.add_argument("--memory-limit", type=int, default=2048, help="MiB per benchmark (default: 2048)")
    parser.add_argument("--jobs", type=int, default=3, help="benchmarks run in parallel (default: 3)")
    checkers = parser.add_mutually_exclusive_group()
    checkers.add_argument("--dolmen", type=pathlib.Path, help="the dolmen binary, to check the models of sat answers")
    checkers.add_argument("--carcara", type=pathlib.Path, help="the carcara binary, to check the proofs of unsat")
    args = parser.parse_args()

    benchmarks = collect_benchmarks(args.benchmarks)
    if not benchmarks:
        sys.exit("No benchmarks found")
    missing = [benchmark for benchmark in benchmarks if not benchmark.is_file()]
    if missing:
        sys.exit(f"{len(missing)} benchmarks are not files, e.g., {missing[0]}")
    solver = args.solver.resolve()
    dolmen = args.dolmen.resolve() if args.dolmen else None
    carcara = args.carcara.resolve() if args.carcara else None
    for binary in filter(None, (solver, dolmen, carcara)):
        if not (binary.is_file() and os.access(binary, os.X_OK)):
            sys.exit(f"Not an executable file: {binary}")
    results = []
    with (open(args.output, "w", newline="") as output,
          concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as executor):
        futures = [executor.submit(run_benchmark, solver, path, args.cpu_limit, args.memory_limit * 1024 * 1024, dolmen,
                                   carcara)
                   for path in benchmarks]
        for done, future in enumerate(concurrent.futures.as_completed(futures), start=1):
            result = future.result()
            results.append(result)
            print(f"[{done}/{len(benchmarks)}] {result['result']:<11} {result['cpu_time']:7.2f}s {result['benchmark']}",
                  file=sys.stderr)
        write_results(output, results)

    counts = Counter(result["result"] for result in results)
    print(f"{len(results)} benchmarks: " + ", ".join(f"{name} {counts[name]}" for name in RESULTS))
    if dolmen:
        unchecked = sorted(f"{result['benchmark']} ({result['detail']})" for result in results
                           if result["answer"] == "sat" and result["result"] == "solved" and result["detail"])
        for benchmark in unchecked:
            print(f"MODEL NOT CHECKED: {benchmark}")
    if carcara:
        proofs = Counter(result["proof"] for result in results if "proof" in result)
        print("Proofs: " + ", ".join(f"{verdict} {count}" for verdict, count in sorted(proofs.items())))
        for result in sorted(results, key=lambda result: result["benchmark"]):
            if result.get("proof") == "not checked":
                print(f"PROOF NOT CHECKED: {result['benchmark']} ({result['detail']})")
    wrong = sorted(result["benchmark"] for result in results if result["result"] == "wrong")
    for benchmark in wrong:
        print(f"WRONG: {benchmark}")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main())
