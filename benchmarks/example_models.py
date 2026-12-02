"""Measure bounded example workloads; core speed is separate from sampled JSON export."""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from example_catalog import ExampleCatalog, model_counts


def execute(engine, model, ticks, seed, extra=()):
    start = time.perf_counter()
    process = subprocess.run([str(engine), "--model", str(model), "--ticks", str(ticks), "--seed", str(seed),
        *map(str, extra)], capture_output=True, text=True, check=True, timeout=180)
    result = json.loads(process.stdout)
    return {**result, "process_seconds": time.perf_counter() - start}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", type=Path, required=True)
    parser.add_argument("--ticks", type=int, default=5000)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--output", type=Path, default=ROOT / "build/example-benchmark.json")
    args = parser.parse_args()
    if min(args.ticks, args.repetitions) < 1:
        parser.error("positive ticks and repetitions required")
    engine, catalog = args.engine.resolve(), ExampleCatalog()
    report = {"format": "simcell.example-benchmark.v1", "measured_at_utc": datetime.now(timezone.utc).isoformat(),
        "platform": platform.platform(), "logical_cpus": os.cpu_count(), "python": platform.python_version(),
        "ticks": args.ticks, "repetitions": args.repetitions, "seed": args.seed,
        "scope": "serial native indexed core; one warmup, then headless timings without snapshots; preparation, final hashing and JSON excluded from core_seconds; sampled export measured separately; not a hardware capacity limit or cross-language comparison",
        "benchmark_source_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        "engine_binary_sha256": hashlib.sha256(engine.read_bytes()).hexdigest(), "cases": {}}
    quota = Path("/sys/fs/cgroup/cpu.max")
    if quota.is_file():
        report["cgroup_cpu_max"] = quota.read_text().strip()
    with tempfile.TemporaryDirectory() as directory:
        for identifier in ["simple", "medium", "complex"]:
            path = catalog.path(identifier)
            warm = execute(engine, path, args.ticks, args.seed)
            expected = warm["metrics"]["final_state_hash"]
            measurements = []
            for _ in range(args.repetitions):
                result = execute(engine, path, args.ticks, args.seed)
                if result["metrics"]["final_state_hash"] != expected:
                    raise RuntimeError(f"{identifier}: complete final state changed between repetitions")
                measurements.append({**result["metrics"], "process_seconds": result["process_seconds"]})
            output = Path(directory) / f"{identifier}.json"
            interval = max(1, (args.ticks + 19) // 20)
            exported = execute(engine, path, args.ticks, args.seed, ["--sample-every", interval, "--output", output])
            if exported["metrics"]["final_state_hash"] != expected:
                raise RuntimeError(f"{identifier}: observation changed the native result")
            recording = json.loads(output.read_text(encoding="utf-8"))
            populations = [{"tick": f["tick"], "particles": len(f["particles"]), "modules": len(f["modules"]),
                "molecules": sum(f["marking"]) + sum(f["ledger"]["reacting"]) + sum(p["amount"] for p in f["particles"])}
                for f in recording["frames"]]
            median = statistics.median(r["core_seconds"] for r in measurements)
            report["cases"][identifier] = {"model_file_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
                "counts": model_counts(catalog.model(identifier)), "manifest": warm["manifest"],
                "median_core_seconds": median, "median_process_seconds": statistics.median(r["process_seconds"] for r in measurements),
                "median_ticks_per_second": args.ticks / median, "measurements": measurements,
                "sampled_export": {"interval_ticks": interval, "frames": len(populations), "file_bytes": output.stat().st_size,
                    "process_seconds": exported["process_seconds"], "sampled_peak_particles": max(p["particles"] for p in populations),
                    "sampled_peak_modules": max(p["modules"] for p in populations), "populations": populations}}
            print(f"{identifier}: median core {median:.6f}s, {args.ticks / median:,.0f} ticks/s; all complete state hashes identical", flush=True)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(args.output)


if __name__ == "__main__":
    main()
