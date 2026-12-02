"""Exercise the workload definitions through the real native CLI/live protocol."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import unittest
from urllib.error import HTTPError
from urllib.request import urlopen

ENGINE = Path(sys.argv.pop(1)).resolve()
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from example_catalog import ExampleCatalog, model_counts
from live_gateway import NativeBridge, make_server


class ExampleWorkloads(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)
        self.catalog = ExampleCatalog()

    def execute(self, identifier, name, ticks=360, mode="indexed", extra=()):
        output = self.work / f"{name}.json"
        cp = self.work / f"{name}-checkpoint.json"
        seed = [] if "--resume" in extra else ["--seed", "42"]
        result = subprocess.run([str(ENGINE), "--model", str(self.catalog.path(identifier)), *seed,
            "--ticks", str(ticks), "--mode", mode, "--sample-every", "20", "--output", str(output),
            "--checkpoint", str(cp), *map(str, extra)], capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        return json.loads(result.stdout), json.loads(output.read_text()), json.loads(cp.read_text())

    def test_definitions_are_reproducible_and_closed_workloads_have_finite_mass(self):
        check = subprocess.run([sys.executable, str(ROOT / "tools/generate_examples.py"), "--check"],
            capture_output=True, text=True, timeout=10)
        self.assertEqual(check.returncode, 0, check.stderr + check.stdout)
        for key, counts in [("medium", (8, 32, 48, 24, 814)), ("complex", (16, 96, 192, 48, 8912))]:
            model = self.catalog.model(key)
            actual = model_counts(model)
            self.assertEqual(tuple(actual[k] for k in ["compartments", "places", "transitions", "routes", "initial_molecules"]), counts)
            self.assertLess(actual["initial_molecules"], model["limits"]["particles"])
            self.assertGreater(actual["diffusion_routes"], 0)
            for transition in model["transitions"]:
                self.assertEqual(sum(a["weight"] for a in transition.get("inputs", [])),
                    sum(a["weight"] for a in transition.get("outputs", [])), transition["id"])

    def test_complete_states_repeat_and_match_reference_with_diffusion_and_rewriting(self):
        for identifier in ["medium", "complex"]:
            with self.subTest(model=identifier):
                records = [self.execute(identifier, f"{identifier}-{i}", mode=mode)
                    for i, mode in enumerate(["indexed", "indexed", "reference"])]
                self.assertEqual(records[0][1]["frames"], records[1][1]["frames"])
                self.assertEqual(records[0][1]["frames"], records[2][1]["frames"])
                self.assertEqual(records[0][2], records[1][2])
                self.assertEqual(len({r[0]["metrics"]["final_state_hash"] for r in records}), 1)
                run = records[0][1]; model = run["model"]
                initial = sum(p["initial"] for p in model["places"])
                for frame in run["frames"]:
                    self.assertEqual(sum(frame["marking"]) + sum(frame["ledger"]["reacting"]) +
                        sum(p["amount"] for p in frame["particles"]), initial)
                    self.assertFalse(any(frame["ledger"]["external_in"] + frame["ledger"]["external_out"]))
                    for i, species in enumerate(model["species"]):
                        actual = sum(n for n, place in zip(frame["marking"], model["places"]) if place["species"] == species)
                        actual += frame["ledger"]["reacting"][i]
                        actual += sum(p["amount"] for p in frame["particles"] if model["places"][p["place"]]["species"] == species)
                        expected = sum(p["initial"] for p in model["places"] if p["species"] == species)
                        expected += frame["ledger"]["produced"][i] - frame["ledger"]["consumed"][i]
                        self.assertEqual(actual, expected)
                fired = dict(zip(run["manifest"]["transition_ids"], run["frames"][-1]["firing_counts"]))
                self.assertGreater(sum(fired.values()), 100)
                if identifier == "complex":
                    state = records[0][2]["state"]
                    self.assertGreater(state["next_module"], len(model["modules"]) + 1)
                    self.assertGreater(state["next_module"] - 1, len(state["modules"]))
                    for suffix in ["protein_synthesis", "energy_activation"]:
                        self.assertTrue(any(count > 0 for key, count in fired.items() if key.endswith(suffix)), suffix)

    def test_complex_checkpoint_restart_preserves_all_rng_and_pending_work(self):
        self.execute("complex", "prefix", ticks=127)
        _, resumed, _ = self.execute("complex", "resumed", ticks=233, extra=["--resume", self.work / "prefix-checkpoint.json"])
        _, full, _ = self.execute("complex", "full", ticks=360)
        self.assertEqual(resumed["frames"][-1], full["frames"][-1])

    def test_complex_live_rewind_restores_the_complete_trajectory(self):
        with NativeBridge(ENGINE, self.catalog.path("complex")) as bridge:
            expected = bridge.request({"op": "step", "ticks": 192})
            self.assertTrue(expected["ok"])
            for tick in [83, 128]:
                self.assertTrue(bridge.request({"op": "seek", "tick": tick})["ok"])
                replay = bridge.request({"op": "step", "ticks": 192 - tick})
                self.assertTrue(replay["ok"])
                self.assertEqual(replay["state"], expected["state"])

    def test_runner_exports_the_selected_example_with_all_viewer_modules(self):
        result = subprocess.run([sys.executable, str(ROOT / "tools/run_demo.py"), "--skip-build",
            "--build-dir", str(ENGINE.parent), "--example", "medium", "--export-only", "--ticks", "20", "--sample-every", "10"],
            capture_output=True, text=True, timeout=30)
        self.assertEqual(result.returncode, 0, result.stderr)
        directory = ROOT / "build/demo"
        run = json.loads((directory / "sample-run.json").read_text(encoding="utf-8"))
        self.assertEqual(len(run["model"]["compartments"]), 8)
        self.assertEqual([frame["tick"] for frame in run["frames"]], [0, 10, 20])
        for module in ["viewer.mjs", "run-data.mjs", "model-editor.mjs", "simulation-info.mjs", "field-data.mjs", "field-view.mjs"]:
            self.assertEqual((directory / module).read_bytes(), (ROOT / "src/viewer" / module).read_bytes())

    def test_catalog_is_read_only_allowlisted_and_loaded_models_are_native_validated(self):
        with NativeBridge(ENGINE, self.catalog.path("medium")) as bridge:
            with make_server(bridge, ROOT / "src/viewer", 0) as server:
                thread = threading.Thread(target=server.serve_forever, daemon=True); thread.start()
                try:
                    url = f"http://127.0.0.1:{server.server_address[1]}/api/examples"
                    before = bridge.request({"op": "step", "ticks": 10})
                    with urlopen(url, timeout=5) as response:
                        listing = json.load(response)
                    self.assertEqual(listing["initial_example_id"], "medium")
                    self.assertEqual(listing["initial_model_hash"], before["manifest"]["model_hash"])
                    self.assertEqual([x["id"] for x in listing["examples"]], ["simple", "medium", "complex", "shared", "spatial", "secretory"])
                    with urlopen(url + "/complex", timeout=5) as response:
                        model = json.load(response)
                    self.assertEqual(bridge.request({"op": "status"})["state"], before["state"])
                    for key in ["unknown", "../feedback.json", "%2e%2e%2fREADME.md"]:
                        with self.assertRaises(HTTPError) as failure:
                            urlopen(url + "/" + key, timeout=5)
                        self.assertEqual(failure.exception.code, 404)
                    loaded = bridge.request({"op": "model", "model": model})
                    self.assertTrue(loaded["ok"])
                    self.assertEqual(loaded["state"]["tick"], 0)
                    model["routes"][0]["target"] = "missing"
                    rejected = bridge.request({"op": "model", "model": model})
                    self.assertFalse(rejected["ok"])
                    self.assertEqual(rejected["state"], loaded["state"])
                finally:
                    server.shutdown(); thread.join(timeout=3)


if __name__ == "__main__":
    unittest.main()
