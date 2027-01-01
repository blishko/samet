#!/usr/bin/env python3
"""Runs samet on the scripts in test/proofs and checks the proofs with carcara.

Each script is unsatisfiable and asks for a proof. The proofs of the scripts in the directory "valid" must be complete,
those in "holey" may contain holes.

Example, run from the repository root:
  scripts/check_proofs.py --solver build/src/samet --carcara carcara

Exits with 1 if a proof is missing or invalid, or has holes although it must be complete.
"""

import argparse
import pathlib
import subprocess
import sys

from benchmark import check_proof

SCRIPTS = pathlib.Path(__file__).resolve().parent.parent / "test" / "proofs"
ACCEPTED_VERDICTS = {"valid": ["valid"], "holey": ["valid", "holey"]}  # For each directory


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--solver", required=True, help="the samet binary")
    parser.add_argument("--carcara", required=True, help="the carcara binary")
    args = parser.parse_args()

    scripts = sorted(SCRIPTS.glob("*/*.smt2"))
    if not scripts:
        sys.exit("No scripts found")
    errors = []
    for script in scripts:
        process = subprocess.run([args.solver, "smt", script], capture_output=True, text=True)
        if process.returncode == 0 and process.stdout.startswith("unsat\n"):
            verdict, detail = check_proof(args.carcara, script, process.stdout)
        else:
            verdict, detail = "no proof", process.stderr.strip()
        name = script.relative_to(SCRIPTS)
        print(f"{verdict:<11} {name} {detail}".rstrip())
        if verdict not in ACCEPTED_VERDICTS[script.parent.name]:
            errors.append(f"{name} ({verdict})")
    for error in errors:
        print(f"ERROR: {error}")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
