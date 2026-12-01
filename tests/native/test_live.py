"""Persistent native lifecycle, causal rewind and loopback gateway contracts."""
import json
from pathlib import Path
import queue
import subprocess
import sys
import threading
import time
import unittest
from urllib.error import HTTPError
from urllib.request import Request, urlopen

ENGINE = Path(sys.argv.pop(1)).resolve()
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from live_gateway import NativeBridge, make_server


class LiveProtocol(unittest.TestCase):
    def bridge(self, model="feedback.json", **options):
        bridge = NativeBridge(ENGINE, ROOT / "examples" / model, **options)
        self.addCleanup(bridge.close)
        return bridge

    def command(self, bridge, op, **options):
        reply = bridge.request({"op": op, **options})
        self.assertTrue(reply["ok"], reply.get("error"))
        return reply

    def test_idle_step_and_reset_match_the_complete_native_recording(self):
        bridge = self.bridge()
        self.assertEqual(bridge.snapshot()["state"]["tick"], 0)
        expected = json.loads((ROOT / "src/viewer/sample-run.json").read_text())["frames"]
        state = self.command(bridge, "step", ticks=100)["state"]
        self.assertEqual(state, expected[100])
        state = self.command(bridge, "reset")["state"]
        self.assertEqual(state, expected[0])

    def test_start_runs_without_observer_requests_and_pause_freezes(self):
        bridge = self.bridge()
        self.command(bridge, "speed", speed=128)
        self.command(bridge, "start")
        time.sleep(0.25)  # No browser or status requests drive these ticks.
        paused = self.command(bridge, "pause")
        self.assertGreater(paused["state"]["tick"], 8)
        time.sleep(0.1)
        self.assertEqual(self.command(bridge, "status")["state"], paused["state"])

    def test_stop_retains_state_and_resume_advances(self):
        bridge = self.bridge()
        self.command(bridge, "step", ticks=40)
        stopped = self.command(bridge, "stop")
        self.assertEqual(stopped["session"]["status"], "stopped")
        self.assertEqual(self.command(bridge, "status")["state"], stopped["state"])
        self.command(bridge, "speed", speed=128)
        self.command(bridge, "start")
        time.sleep(0.1)
        self.assertGreater(self.command(bridge, "pause")["state"]["tick"], 40)

    def test_seek_restores_pending_reactions_and_transport_then_replays_exactly(self):
        bridge = self.bridge()
        expected = self.command(bridge, "step", ticks=240)["state"]
        for tick in [3, 10, 128, 28, 0]:
            self.command(bridge, "start")
            rewound = self.command(bridge, "seek", tick=tick)
            self.assertEqual(rewound["state"]["tick"], tick)
            self.assertEqual(rewound["session"]["status"], "paused")
            self.assertEqual(self.command(bridge, "step", ticks=240-tick)["state"], expected)

    def test_future_doses_are_replayed_once_after_rewind(self):
        bridge = self.bridge()
        self.command(bridge, "step", ticks=50)
        at_dose = self.command(bridge, "inputs", inputs=[{"place": "A.inhibitor", "delta": 5}])["state"]
        expected = self.command(bridge, "step", ticks=100)["state"]
        self.command(bridge, "seek", tick=40)
        self.assertEqual(self.command(bridge, "step", ticks=10)["state"], at_dose)
        self.assertEqual(self.command(bridge, "step", ticks=100)["state"], expected)
        self.command(bridge, "seek", tick=50)
        self.assertEqual(self.command(bridge, "step", ticks=100)["state"], expected)

    def test_edits_after_seek_discard_the_old_future_only_on_success(self):
        bridge = self.bridge()
        self.command(bridge, "step", ticks=120)
        old = self.command(bridge, "seek", tick=20)
        invalid = bridge.request({"op": "inputs", "inputs": [{"place": "A.inhibitor", "delta": -1000}]})
        self.assertFalse(invalid["ok"])
        self.assertEqual(invalid["state"], old["state"])
        self.assertEqual(invalid["session"], old["session"])
        valid = self.command(bridge, "inputs", inputs=[{"place": "A.inhibitor", "delta": 5}])
        self.assertGreater(valid["session"]["generation"], old["session"]["generation"])
        self.assertEqual(valid["session"]["frontier_tick"], 20)
        self.assertEqual(valid["state"]["ledger"]["external_in"][0], 5)
        self.assertFalse(bridge.request({"op": "seek", "tick": 120})["ok"])

    def test_brownian_rewind_restores_all_rng_streams(self):
        bridge = self.bridge("diffusion.json")
        expected = self.command(bridge, "step", ticks=180)["state"]
        for tick in [1, 23, 128]:
            self.command(bridge, "seek", tick=tick)
            self.assertEqual(self.command(bridge, "step", ticks=180-tick)["state"], expected)

    def test_invalid_model_preserves_old_state_and_future(self):
        bridge = self.bridge()
        self.command(bridge, "step", ticks=80)
        old = self.command(bridge, "seek", tick=10)
        invalid = bridge.request({"op": "model", "model": {"schema": "unknown"}})
        self.assertFalse(invalid["ok"])
        self.assertEqual(invalid["state"], old["state"])
        self.assertEqual(invalid["session"], old["session"])
        model = json.loads((ROOT / "examples/feedback.json").read_text())
        model["places"][0]["initial"] = 5
        fresh = self.command(bridge, "model", model=model)
        self.assertEqual(fresh["state"]["tick"], 0)
        self.assertEqual(fresh["state"]["marking"][0], 5)
        self.assertNotEqual(fresh["manifest"]["model_hash"], old["manifest"]["model_hash"])
        duplicate = json.dumps(model)[:-1] + ', "tick_seconds":0.5}'
        invalid = bridge.request({"op": "model", "model_text": duplicate})
        self.assertFalse(invalid["ok"])
        self.assertEqual(invalid["state"], fresh["state"])

    def test_history_window_prunes_and_rejects_unavailable_times(self):
        bridge = self.bridge(history_ticks=64, checkpoint_every=16)
        for _ in range(4):
            result = self.command(bridge, "step", ticks=64)
        self.assertGreaterEqual(result["session"]["earliest_tick"], 192)
        self.assertLessEqual(result["session"]["checkpoint_count"], 6)
        self.assertFalse(bridge.request({"op": "seek", "tick": 0})["ok"])
        self.command(bridge, "seek", tick=result["session"]["earliest_tick"])

    def test_history_memory_budget_discards_old_checkpoints(self):
        bridge = self.bridge(history_ticks=1000, checkpoint_every=1, history_mb=1)
        result = self.command(bridge, "step", ticks=1000)
        self.assertLessEqual(result["session"]["history_bytes"], 1024 * 1024)
        self.assertGreater(result["session"]["earliest_tick"], 0)

    def test_editing_running_state_is_rejected_and_checkpoint_is_complete(self):
        bridge = self.bridge()
        self.command(bridge, "start")
        self.assertFalse(bridge.request({"op": "inputs", "inputs": [{"place": "A.inhibitor", "delta": 1}]})["ok"])
        self.command(bridge, "pause")
        checkpoint = self.command(bridge, "checkpoint")
        self.assertEqual(checkpoint["state"], checkpoint["checkpoint"]["state"])
        for invalid in [{"op": "speed", "speed": 0}, {"op": "seek", "tick": -1}, {"op": "step", "ticks": 0}, {"op": "status", "extra": 1}]:
            self.assertFalse(bridge.request(invalid)["ok"])
        with self.assertRaises(ValueError):
            bridge.request({"op": "speed", "speed": float("nan")})

    def test_unread_stdout_does_not_block_the_simulation_owner(self):
        process = subprocess.Popen([str(ENGINE), "--model", str(ROOT / "examples/feedback.json"), "--serve"],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, encoding="utf-8", bufsize=1)
        events = queue.Queue()
        reader = None
        def send(identifier, op, **fields):
            process.stdin.write(json.dumps({"id": identifier, "op": op, **fields}) + "\n")
            process.stdin.flush()
        try:
            model = json.loads((ROOT / "examples/diffusion.json").read_text())
            model["places"][0]["initial"] = 2048
            model["transitions"][0]["inputs"][0]["weight"] = 2048
            model["transitions"][0]["outputs"][0]["weight"] = 2048
            send(1, "model", model=model); send(2, "step")
            send(3, "speed", speed=64); send(4, "start")
            # The step reply contains hundreds of KiB, filling normal OS pipes.
            # It remains unread while the independent native owner must keep advancing.
            time.sleep(0.5)
            send(5, "pause")
            def read():
                for line in process.stdout:
                    events.put(json.loads(line))
            reader = threading.Thread(target=read, daemon=True); reader.start()
            deadline = time.monotonic() + 10
            while time.monotonic() < deadline:
                event = events.get(timeout=10)
                if event.get("type") == "reply" and event.get("id") == 5:
                    self.assertGreater(event["state"]["tick"], 1)
                    break
            else:
                self.fail("pause reply not received")
            send(6, "shutdown"); process.wait(timeout=5)
            self.assertEqual(process.returncode, 0)
        finally:
            if process.poll() is None:
                process.kill(); process.wait(timeout=5)
            if reader:
                reader.join(timeout=2)
            for stream in [process.stdin, process.stdout, process.stderr]:
                stream.close()


class GatewayContract(unittest.TestCase):
    def setUp(self):
        self.bridge = NativeBridge(ENGINE, ROOT / "examples/feedback.json")
        self.server = make_server(self.bridge, ROOT / "src/viewer", 0)
        self.thread = threading.Thread(target=self.server.serve_forever, daemon=True); self.thread.start()
        self.url = f"http://127.0.0.1:{self.server.server_address[1]}"

    def tearDown(self):
        self.server.shutdown(); self.server.server_close(); self.thread.join(timeout=2); self.bridge.close()

    def http(self, path="/api/state", command=None, headers=None, raw=None):
        data = (json.dumps(command).encode() if command is not None else raw)
        request = Request(self.url + path, data=data, headers={"Content-Type": "application/json", **(headers or {})})
        try:
            response = urlopen(request, timeout=15)
        except HTTPError as failure:
            response = failure
        with response:
            return response.status, json.loads(response.read())

    def test_browser_reads_cached_state_without_advancing_or_sending_commands(self):
        identifier = self.bridge._next_id
        for _ in range(4):
            status, state = self.http()
            self.assertEqual(status, 200); self.assertEqual(state["state"]["tick"], 0)
        self.assertEqual(self.bridge._next_id, identifier)

    def test_start_stop_and_reconnect_observe_the_same_native_process(self):
        self.http("/api/command", {"op": "speed", "speed": 128})
        status, _ = self.http("/api/command", {"op": "start"}); self.assertEqual(status, 200)
        time.sleep(0.2)
        _, state = self.http("/api/command", {"op": "stop"})
        self.assertGreater(state["state"]["tick"], 8)
        _, reconnected = self.http()
        self.assertEqual(reconnected["state"], state["state"])

    def test_unsafe_origins_hosts_and_wrong_content_types_cannot_control(self):
        for headers in [{"Origin": "https://example.com"}, {"Host": "evil.example"}, {"Content-Type": "text/plain"}]:
            status, _ = self.http("/api/command", {"op": "start"}, headers=headers)
            self.assertIn(status, [403, 415])
        self.assertEqual(self.bridge.snapshot()["session"]["status"], "ready")

    def test_invalid_commands_report_errors_without_changing_the_native_state(self):
        before = self.bridge.snapshot()["state"]
        for data in [b"invalid json", b"[]", b'{"op":"missing"}', b'{"id":1,"op":"start"}', b'{"op":"status","op":"start"}', b'{"op":"speed","speed":NaN}']:
            status, _ = self.http("/api/command", raw=data); self.assertEqual(status, 400)
        self.assertEqual(self.bridge.snapshot()["state"], before)


if __name__ == "__main__":
    unittest.main()
