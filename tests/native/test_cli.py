"""Exercise the real process/file boundary, not a duplicate implementation."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ENGINE = Path(sys.argv.pop(1)).resolve()
ROOT = Path(sys.argv.pop(1)).resolve()


class CliContract(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.work = Path(self.temp.name)

    def run_engine(self, *args, success=True, model="feedback.json"):
        result = subprocess.run(
            [str(ENGINE), "--model", str(ROOT / "examples" / model), *map(str, args)],
            capture_output=True, text=True, timeout=30,
        )
        self.assertEqual(result.returncode, 0 if success else 2, result.stderr)
        return json.loads(result.stdout) if success and result.stdout.startswith("{") else result

    def load(self, name):
        return json.loads((self.work / name).read_text(encoding="utf-8"))

    def test_sample_cadence_and_reference_path_preserve_complete_final_state(self):
        summaries = []
        for mode, stride in [("indexed", 1), ("reference", 7), ("indexed", 120)]:
            name = f"{mode}-{stride}.json"
            summaries.append(self.run_engine("--ticks", 240, "--mode", mode,
                "--sample-every", stride, "--output", self.work / name))
        expected = self.load("indexed-1.json")["frames"][-1]
        self.assertEqual(expected, self.load("reference-7.json")["frames"][-1])
        self.assertEqual(expected, self.load("indexed-120.json")["frames"][-1])
        bundled = json.loads((ROOT / "src/viewer/sample-run.json").read_text(encoding="utf-8"))
        self.assertEqual(self.load("indexed-1.json")["frames"], bundled["frames"])
        headless = self.run_engine("--ticks", 240)
        self.assertEqual(headless["metrics"]["final_state_hash"], summaries[0]["metrics"]["final_state_hash"])

    def test_checkpoint_survives_a_new_process(self):
        self.run_engine("--ticks", 23, "--checkpoint", self.work / "state.json")
        resumed = self.run_engine("--resume", self.work / "state.json", "--ticks", 97,
            "--output", self.work / "resumed.json")
        complete = self.run_engine("--ticks", 120, "--output", self.work / "complete.json")
        self.assertEqual(resumed["metrics"]["final_state_hash"], complete["metrics"]["final_state_hash"])
        self.assertEqual(self.load("resumed.json")["frames"][-1], self.load("complete.json")["frames"][-1])
        self.run_engine("--resume", self.work / "state.json", "--seed", 99, success=False)

    def test_zero_ticks_records_one_boundary(self):
        result = self.run_engine("--ticks", 0, "--output", self.work / "zero.json")
        self.assertEqual(result["metrics"]["end_tick"], 0)
        self.assertEqual(len(self.load("zero.json")["frames"]), 1)

    def test_invalid_options_and_frame_limits_are_rejected(self):
        for args in [("--ticks", "-1"), ("--ticks", "1.5"), ("--mode", "magic"),
                     ("--sample-every", 0), ("--ticks", 3, "--ticks", 4),
                     ("--unknown", 1), ("--ticks",),
                     ("--ticks", 10, "--max-frames", 2, "--output", self.work / "bad.json")]:
            with self.subTest(args=args):
                self.run_engine(*args, success=False)
        self.assertFalse((self.work / "bad.json").exists())

    def test_corrupt_checkpoint_and_input_file_are_rejected(self):
        self.run_engine("--ticks", 12, "--checkpoint", self.work / "state.json")
        checkpoint = self.load("state.json")
        checkpoint["state"]["marking"][0] += 1
        (self.work / "state.json").write_text(json.dumps(checkpoint), encoding="utf-8")
        self.run_engine("--resume", self.work / "state.json", success=False)
        (self.work / "inputs.json").write_text('[{"place":"A.inhibitor","delta":-1}]', encoding="utf-8")
        self.run_engine("--inputs", self.work / "inputs.json", success=False)

    def test_manifest_records_a_replayable_execution_profile(self):
        manifest = self.run_engine("--ticks", 1, "--seed", 123)["manifest"]
        self.assertEqual(manifest["seed"], 123)
        self.assertEqual(manifest["profile"], "discrete-ticks-v1")
        for key in ("version", "revision", "compiler", "platform", "build", "pointer_bits"):
            self.assertTrue(manifest["engine"][key])
        self.assertTrue(manifest["model_hash"].startswith("fnv1a64:"))
        diffusion = self.run_engine("--ticks", 5, model="diffusion.json")["manifest"]
        self.assertEqual(diffusion["profile"], "brownian-pcg32-v1")
        self.assertIn("pcg-xsh-rr", diffusion["rng"])


if __name__ == "__main__":
    unittest.main()
