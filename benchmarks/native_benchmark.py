"""Compare two execution paths with identical models and complete final state hashes."""
import argparse
from datetime import datetime, timezone
import json
import hashlib
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def sparse_model(dormant):
    transition = lambda name, source, target: {"id": name, "compartment": "A", "delay_ticks": 1,
        "inputs": [{"place": source, "weight": 1}], "outputs": [{"place": target, "weight": 1}]}
    return {"schema": "simcell.model.v1", "name": f"One active token, {dormant} dormant transitions",
        "units": {"time": "s", "length": "um", "amount": "molecule"}, "tick_seconds": 1,
        "space": {"min": [-1, -1, -1], "max": [1, 1, 1]}, "species": ["x"], "symbols": [],
        "compartments": [{"id": "A", "position": [0, 0, 0], "volume_um3": 1}],
        "places": [{"id": "A.x", "compartment": "A", "species": "x", "initial": 1},
                   {"id": "A.y", "compartment": "A", "species": "x", "initial": 0},
                   {"id": "A.empty", "compartment": "A", "species": "x", "initial": 0}],
        "transitions": [transition("forward", "A.x", "A.y"), transition("back", "A.y", "A.x")] +
            [transition(f"idle-{i:06}", "A.empty", "A.empty") for i in range(dormant)]}


def execute(engine, model, ticks, mode):
    start = time.perf_counter()
    process = subprocess.run([str(engine), "--model", str(model), "--ticks", str(ticks), "--mode", mode],
        capture_output=True, text=True, check=True, timeout=180)
    result = json.loads(process.stdout)
    result["process_seconds"] = time.perf_counter() - start
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", type=Path, required=True)
    parser.add_argument("--ticks", type=int, default=100000)
    parser.add_argument("--dormant", type=int, default=1000)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--output", type=Path, default=ROOT / "build/native-benchmark.json")
    args = parser.parse_args()
    if min(args.ticks, args.repetitions) < 1 or args.dormant < 0:
        parser.error("positive ticks/repetitions and nonnegative dormant count required")
    engine = args.engine.resolve()
    report = {"measured_at_utc": datetime.now(timezone.utc).isoformat(), "platform": platform.platform(),
        "logical_cpus": os.cpu_count(), "python": platform.python_version(), "ticks": args.ticks, "repetitions": args.repetitions,
        "dormant_transitions": args.dormant, "benchmark_source_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        "scope": "serial native core; preparation, state hashing and JSON I/O excluded from core_seconds; no external-engine/language comparison", "cases": {}}
    with tempfile.TemporaryDirectory() as directory:
        sparse = Path(directory) / "sparse.json"
        sparse.write_text(json.dumps(sparse_model(args.dormant)), encoding="utf-8")
        for name, model in [("coupled-feedback", ROOT / "examples/feedback.json"), ("sparse-worklist", sparse)]:
            warmups = {mode: execute(engine, model, args.ticks, mode) for mode in ["reference", "indexed"]}
            expected = warmups["reference"]["metrics"]["final_state_hash"]
            if warmups["indexed"]["metrics"]["final_state_hash"] != expected:
                raise RuntimeError("execution paths disagree")
            records = {"reference": [], "indexed": []}
            for repetition in range(args.repetitions):
                # Alternate order to reduce a consistent warm/cache-order advantage.
                for mode in (["reference", "indexed"] if repetition % 2 == 0 else ["indexed", "reference"]):
                    run = execute(engine, model, args.ticks, mode)
                    if run["metrics"]["final_state_hash"] != expected:
                        raise RuntimeError("trajectory result changed between repetitions")
                    records[mode].append({**run["metrics"], "process_seconds": run["process_seconds"]})
            medians = {mode: statistics.median(r["core_seconds"] for r in records[mode]) for mode in records}
            report["cases"][name] = {"manifest": warmups["indexed"]["manifest"], "final_state_hash": expected,
                "median_core_seconds": medians, "reference_over_indexed": medians["reference"] / medians["indexed"], "measurements": records}
            print(f"{name}: reference {medians['reference']:.6f}s, indexed {medians['indexed']:.6f}s; same complete state hash")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(args.output)


if __name__ == "__main__":
    main()
