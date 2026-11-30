#!/usr/bin/env python3
"""Verify committed complete states against the unchanged native model; never rewrite fixtures."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
fixture = json.loads((ROOT / "tests/SimCell.Basic.Tests/Fixtures/basic-ring-v1.json").read_text())
source = ROOT / fixture["reference"]["source"]
if hashlib.sha256(source.read_bytes()).hexdigest() != fixture["reference"]["sourceSha256"]:
    raise SystemExit("C++ reference source changed; review the model and baseline provenance.")
compiler = shutil.which(os.environ.get("CXX", "c++"))
if compiler is None:
    raise SystemExit("A C++20 compiler is required for the independent reference check.")

with tempfile.TemporaryDirectory(prefix="simcell-reference-") as folder:
    binary = Path(folder) / ("cpp_golden.exe" if os.name == "nt" else "cpp_golden")
    subprocess.run([compiler, "-std=c++20", "-O2", str(ROOT / "tests/reference/cpp_golden.cpp"),
                    "-o", str(binary)], check=True)
    for case in fixture["cases"]:
        output = subprocess.check_output([str(binary), str(case["entities"]), str(case["places"]),
                                          str(case["steps"])], text=True)
        if json.loads(output) != case["expected"]:
            raise SystemExit(f"C++ complete state differs for {case['id']}.")

print(f"Verified {len(fixture['cases'])} complete golden states against C++.")
