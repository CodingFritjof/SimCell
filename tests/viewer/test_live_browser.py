"""Drive native start/pause/rewind and model edits through the actual browser UI."""
import argparse
import json
from pathlib import Path
import sys
import threading
import time
import unittest
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from live_gateway import NativeBridge, make_server

OPTIONS = None


class LiveBrowser(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.bridge = NativeBridge(OPTIONS.engine, ROOT / "examples/feedback.json")
        cls.server = make_server(cls.bridge, ROOT / "src/viewer", 0)
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True); cls.thread.start()
        cls.url = f"http://127.0.0.1:{cls.server.server_address[1]}"
        cls.playwright = sync_playwright().start()
        kwargs = {"headless": True}
        if OPTIONS.browser:
            kwargs["executable_path"] = OPTIONS.browser
        if OPTIONS.single_process:
            kwargs["args"] = ["--single-process", "--no-zygote"]
        cls.browser = cls.playwright.chromium.launch(**kwargs)
        cls.context = cls.browser.new_context(viewport={"width": 1440, "height": 1180}, device_scale_factor=1, accept_downloads=True)
        cls.anchor = cls.context.new_page()
        if OPTIONS.screenshots:
            OPTIONS.screenshots.mkdir(parents=True, exist_ok=True)

    @classmethod
    def tearDownClass(cls):
        cls.context.close(); cls.browser.close(); cls.playwright.stop()
        cls.server.shutdown(); cls.server.server_close(); cls.thread.join(timeout=3); cls.bridge.close()

    def page_open(self):
        self.page = self.context.new_page()
        self.page.on("pageerror", lambda failure: self.errors.append(str(failure)))
        self.page.goto(self.url, wait_until="domcontentloaded")
        self.page.wait_for_function("document.getElementById('play-text').textContent !== 'Abspielen'")

    def setUp(self):
        self.bridge.request({"op": "reset"})
        self.bridge.request({"op": "model", "model": json.loads((ROOT / "examples/feedback.json").read_text())})
        self.bridge.request({"op": "speed", "speed": 1})
        self.errors = []
        self.page_open()

    def tearDown(self):
        self.assertEqual(self.errors, [])
        self.page.close()

    def wait_tick(self, tick):
        self.page.wait_for_function("value => document.getElementById('timeline').value === String(value) && !document.getElementById('play').disabled", arg=tick)

    def seek(self, tick):
        self.page.locator("#timeline").evaluate("(e,tick)=>{e.value=tick;e.dispatchEvent(new Event('input'))}", tick)
        self.wait_tick(tick)

    def step_native(self, ticks):
        response = self.bridge.request({"op": "step", "ticks": ticks})
        self.assertTrue(response["ok"], response.get("error"))
        self.wait_tick(response["state"]["tick"])

    def test_start_pause_and_stop_control_the_native_clock(self):
        self.assertEqual(self.page.locator("#play-text").inner_text(), "Start")
        self.page.locator("#play").click()
        self.page.wait_for_function("Number(document.getElementById('timeline').value) >= 2")
        self.page.locator("#play").click()
        self.page.wait_for_function("document.getElementById('play-text').textContent === 'Fortsetzen' && !document.getElementById('play').disabled")
        tick = self.page.locator("#timeline").input_value()
        self.page.wait_for_timeout(300)
        self.assertEqual(self.page.locator("#timeline").input_value(), tick)
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["tick"], int(tick))
        self.page.locator("#stop").click()
        self.page.wait_for_function("document.getElementById('record-label').textContent === 'Simulation gestoppt'")
        self.assertEqual(self.page.locator("#timeline").input_value(), tick)

    def test_seek_changes_the_actual_kernel_state_and_next_steps(self):
        self.step_native(80); self.seek(28)
        reference = json.loads((ROOT / "src/viewer/sample-run.json").read_text())["frames"][28]
        self.assertEqual(self.bridge.request({"op": "status"})["state"], reference)
        self.page.locator("#next").click(); self.wait_tick(29)
        self.assertEqual(self.page.locator(".module-status").first.inner_text(), "gehemmt")
        self.page.locator("#previous").click(); self.wait_tick(28)
        self.assertEqual(self.bridge.request({"op": "status"})["state"], reference)

    def test_inhibitor_can_be_added_without_editing_a_model_file(self):
        self.step_native(20)
        self.page.locator("#live-editor > summary").click()
        self.page.locator("#dose-place").select_option("A.inhibitor")
        self.page.locator("#dose-delta").fill("5")
        self.page.locator("#apply-dose").click()
        self.page.wait_for_function("document.querySelector('.compartment-amount').textContent === '5 Inhibitor'")
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["ledger"]["external_in"][0], 5)
        self.page.locator("#next").click(); self.wait_tick(21)
        self.assertEqual(self.page.locator(".module-status").first.inner_text(), "gehemmt")
        self.assertEqual(self.page.locator("#balance-status").inner_text(), "Ausgeglichen")
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "live-viewer-desktop.png"), full_page=True)

    def test_model_editor_validates_and_downloads_the_active_definition(self):
        self.page.locator("#live-editor > summary").click()
        self.page.locator(".model-editor > summary").click()
        self.page.locator("#model-json").fill('{}')
        self.page.locator("#apply-model").click()
        self.page.wait_for_selector("#error:not([hidden])")
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["tick"], 0)
        model = json.loads((ROOT / "examples/feedback.json").read_text()); model["places"][0]["initial"] = 5
        self.page.locator("#model-json").fill(json.dumps(model))
        self.page.locator("#apply-model").click()
        self.page.wait_for_function("document.querySelector('.compartment-amount').textContent === '5 Inhibitor'")
        with self.page.expect_download() as downloaded:
            self.page.locator("#save-model").click()
        active = json.loads(Path(downloaded.value.path()).read_text())
        self.assertEqual(active["places"][0]["initial"], 5)
        with self.page.expect_download() as checkpoint:
            self.page.locator("#save-checkpoint").click()
        cp = json.loads(Path(checkpoint.value.path()).read_text())
        self.assertEqual(cp["format"], "simcell.checkpoint.v1")
        self.assertEqual(cp["state"]["marking"][0], 5)

    def test_closing_the_page_does_not_stop_the_core_and_reload_reattaches(self):
        self.page.locator("#speed").select_option("4")
        self.page.wait_for_function("!document.getElementById('play').disabled")
        self.page.locator("#play").click()
        self.page.wait_for_function("Number(document.getElementById('timeline').value) >= 2")
        tick = int(self.page.locator("#timeline").input_value()); pid = self.bridge.process.pid
        self.page.close(); time.sleep(0.3)
        result = self.bridge.request({"op": "pause"}); self.assertGreater(result["state"]["tick"], tick)
        self.page_open(); self.wait_tick(result["state"]["tick"])
        self.assertEqual(pid, self.bridge.process.pid)

    def test_offline_import_and_return_do_not_replace_the_live_simulation(self):
        self.step_native(100)
        self.page.locator("#import-file").set_input_files(str(ROOT / "src/viewer/sample-run.json"))
        self.page.wait_for_function("document.getElementById('play-text').textContent === 'Abspielen'")
        self.page.locator("#next").click()
        self.assertEqual(self.page.locator("#timeline").input_value(), "1")
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["tick"], 100)
        self.page.locator("#return-live").click(); self.wait_tick(100)
        self.assertTrue(self.page.locator("#stop").is_visible())

    def test_mobile_controls_and_model_editor_fit_the_viewport(self):
        self.page.set_viewport_size({"width": 390, "height": 844})
        self.step_native(38)
        self.page.locator("#live-editor > summary").click()
        self.page.locator(".model-editor > summary").click()
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.assertTrue(self.page.locator("#stop").is_visible())
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "live-viewer-mobile.png"), full_page=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("engine", type=Path)
    parser.add_argument("--browser")
    parser.add_argument("--single-process", action="store_true")
    parser.add_argument("--screenshots", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[__file__, *remaining])
