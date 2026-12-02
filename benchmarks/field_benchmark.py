"""Reproducible serial v2 workloads: mixed pools, spatial fields and secretion.

Timings are local observations, not a ranking against unmeasured external engines.
Core, process and sampled output are recorded separately. No browser is involved.
"""
import argparse
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def grid_model(shape, mode):
    """Fixed one-um voxels: increasing shape increases physical size, not accuracy."""
    return {"schema": "simcell.model.v2", "name": f"{mode} scaling {shape}",
        "units": {"time": "s", "length": "um", "amount": "molecule", "concentration": "molecule/um3"},
        "tick_seconds": .02, "space": {"min": [0, 0, 0], "max": shape},
        "species": ["x", "y"], "symbols": ["idle"], "field_grid": {"shape": shape},
        "fields": [{"species": "x", "diffusion_um2_s": .1}, {"species": "y", "diffusion_um2_s": .2}],
        "domains": [{"id": "world", "mode": mode, "min": [0, 0, 0], "max": shape,
            "initial": [{"species": "x", "concentration": 1}, {"species": "y", "concentration": 2}]}],
        "field_seeds": [{"domain": "world", "species": "x", "position": [.5, .5, .5], "amount": 10}],
        "membranes": [], "compartments": [{"id": "A", "domain": "world", "position": [.5, .5, .5], "volume_um3": 1}],
        "places": [], "transitions": [], "rules": [], "modules": [], "routes": []}


def execute(engine, model, ticks, seed, extra=()):
    start = time.perf_counter()
    p = subprocess.run([str(engine), "--model", str(model), "--ticks", str(ticks), "--seed", str(seed),
        *map(str, extra)], capture_output=True, text=True, timeout=180, check=True)
    return {**json.loads(p.stdout), "process_seconds": time.perf_counter() - start}


def exact_balance(run):
    """Independent integer ledger check over every exported boundary and species."""
    model, layout = run["model"], run["manifest"]["field_layout"]
    quantum = layout["quanta_per_molecule"]
    for frame in run["frames"]:
        for i, species in enumerate(model["species"]):
            fields = sum(sum(frame["field_state"]["amounts"][f]) for f, spec in enumerate(layout["fields"]) if spec["species"] == i)
            free = sum(n for n, place in zip(frame["marking"], model["places"]) if place["species"] == species)
            moving = sum(p["amount"] for p in frame["particles"] if model["places"][p["place"]]["species"] == species)
            ledger, state = frame["ledger"], frame["field_state"]
            actual = fields + quantum * (free + moving + ledger["reacting"][i])
            initial = sum(p.get("initial", 0) for p in model["places"] if p["species"] == species)
            expected = layout["initial_species_quanta"][i] + state["external_in"][i] - state["external_out"][i] + quantum * (
                initial + ledger["produced"][i] - ledger["consumed"][i] + ledger["external_in"][i] - ledger["external_out"][i])
            if actual != expected:
                raise RuntimeError(f"balance mismatch at tick {frame['tick']}, species {species}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", required=True, type=Path)
    parser.add_argument("--ticks", type=int, default=1000)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--output", type=Path, default=ROOT / "build/field-benchmark.json")
    args = parser.parse_args()
    if min(args.ticks, args.repetitions) < 1:
        parser.error("positive ticks and repetitions required")
    engine = args.engine.resolve()
    report = {"format": "simcell.field-benchmark.v1", "measured_at_utc": datetime.now(timezone.utc).isoformat(),
        "platform": platform.platform(), "logical_cpus": os.cpu_count(), "python": platform.python_version(),
        "ticks": args.ticks, "repetitions": args.repetitions, "seed": args.seed,
        "benchmark_source_sha256": sha(Path(__file__)), "engine_binary_sha256": sha(engine),
        "scope": "serial indexed Release core, one warmup and repeated headless runs. core_seconds measures advance only; process_seconds includes startup, compilation, invariant checks, final hashing and summary JSON. One sampled export measured separately. No affinity/frequency control. Scaling uses fixed voxel spacing and different physical sizes, not an accuracy study. Numeric bytes exclude allocator, compiled geometry, PN/events, history, process RSS and browser.",
        "cases": {}}
    quota = Path("/sys/fs/cgroup/cpu.max")
    if quota.is_file():
        report["cgroup_cpu_max"] = quota.read_text().strip()
    cpuinfo = Path("/proc/cpuinfo")
    if cpuinfo.is_file():
        report["cpu"] = next((s.split(":", 1)[1].strip() for s in cpuinfo.read_text().splitlines() if s.startswith("model name")), "unknown")
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        cases = [(name, ROOT / f"examples/{name}.json") for name in ["shared", "spatial", "secretory"]]
        for mode, shape in [("mixed", [64, 64, 1]), ("spatial", [16, 16, 1]), ("spatial", [32, 32, 1]),
                            ("spatial", [64, 64, 1]), ("spatial", [16, 16, 16]), ("spatial", [32, 32, 32])]:
            name = mode + "-" + "x".join(map(str, shape))
            path = work / f"{name}-model.json"
            path.write_text(json.dumps(grid_model(shape, mode), indent=2) + "\n", encoding="utf-8")
            cases.append((name, path))
        for name, path in cases:
            warm = execute(engine, path, args.ticks, args.seed)
            expected = warm["metrics"]["final_state_hash"]
            measurements = []
            for _ in range(args.repetitions):
                value = execute(engine, path, args.ticks, args.seed)
                if value["metrics"]["final_state_hash"] != expected:
                    raise RuntimeError(f"{name}: complete state changed on repeat")
                measurements.append({**value["metrics"], "process_seconds": value["process_seconds"]})
            recording, checkpoint = work / "run.json", work / "checkpoint.json"
            interval = max(1, (args.ticks + 3) // 4)
            exported = execute(engine, path, args.ticks, args.seed,
                ["--output", recording, "--sample-every", interval, "--checkpoint", checkpoint])
            if exported["metrics"]["final_state_hash"] != expected:
                raise RuntimeError(f"{name}: observation changed complete state")
            run = json.loads(recording.read_text(encoding="utf-8"))
            exact_balance(run)
            manifest = warm["manifest"]
            layout = manifest.pop("field_layout")
            nodes, edges, fields, membranes = len(layout["node_volume_um3"]), layout["edge_count"], len(layout["fields"]), len(layout["membranes"])
            median = statistics.median(v["core_seconds"] for v in measurements)
            report["cases"][name] = {"model_file_sha256": sha(path), "manifest": manifest,
                "shape": layout["shape"], "voxels": len(layout["voxel_node"]), "nodes": nodes, "edges": edges,
                "fields": fields, "domains": len(layout["domains"]), "substeps": layout["substeps"],
                "field_causal_numeric_bytes": 8 * (fields * (nodes + edges) + membranes * fields + 2 * len(run["model"]["species"])),
                "field_solver_scratch_numeric_bytes": 16 * nodes,
                "median_core_seconds": median, "median_ticks_per_second": args.ticks / median,
                "median_process_seconds": statistics.median(v["process_seconds"] for v in measurements),
                "all_hashes_identical": True, "exact_balances": True, "measurements": measurements,
                "sampled_export": {"interval_ticks": interval, "frames": len(run["frames"]),
                    "process_seconds": exported["process_seconds"], "core_seconds": exported["metrics"]["core_seconds"],
                    "file_bytes": recording.stat().st_size, "checkpoint_json_bytes": checkpoint.stat().st_size}}
            print(f"{name}: core {median:.6f}s, {args.ticks/median:,.0f} ticks/s; {nodes} nodes, {edges} edges; exact repeats/balances", flush=True)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(args.output)


if __name__ == "__main__":
    main()
