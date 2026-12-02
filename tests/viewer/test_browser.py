"""Real browser checks against the locally served native recording (Playwright 1.62.0)."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import threading
import unittest

from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[2]
OPTIONS = None


class QuietHandler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass


class ViewerBrowser(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.server = ThreadingHTTPServer(("127.0.0.1", 0), partial(QuietHandler, directory=str(ROOT / "src/viewer")))
        cls.thread = threading.Thread(target=cls.server.serve_forever, daemon=True)
        cls.thread.start()
        cls.playwright = sync_playwright().start()
        kwargs = {"headless": True}
        if OPTIONS.browser:
            kwargs["executable_path"] = OPTIONS.browser
        if OPTIONS.single_process:
            kwargs["args"] = ["--single-process", "--no-zygote"]
        if OPTIONS.screenshots:
            OPTIONS.screenshots.mkdir(parents=True, exist_ok=True)
        cls.browser = cls.playwright.chromium.launch(**kwargs)
        cls.context = cls.browser.new_context(viewport={"width": 1440, "height": 1180}, device_scale_factor=1)
        cls.anchor = cls.context.new_page()
        cls.url = f"http://127.0.0.1:{cls.server.server_address[1]}"

    @classmethod
    def tearDownClass(cls):
        cls.context.close()
        cls.browser.close()
        cls.playwright.stop()
        cls.server.shutdown()
        cls.server.server_close()
        cls.thread.join(timeout=5)

    def setUp(self):
        self.page = self.context.new_page()
        self.errors = []
        self.requests = []
        self.page.on("pageerror", lambda error: self.errors.append(str(error)))
        self.page.on("request", lambda request: self.requests.append(request.url))
        self.page.goto(self.url, wait_until="networkidle")
        self.assertTrue(self.page.locator("#timeline").is_enabled(), self.page.locator("#error").inner_text())

    def tearDown(self):
        self.assertEqual(self.errors, [])
        self.page.close()

    def seek(self, index):
        self.page.locator("#timeline").evaluate("(e, value) => {e.value=value; e.dispatchEvent(new Event('input'));}", index)

    def test_native_quantities_and_desktop_layout(self):
        self.seek(38)
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "9,50")
        self.assertEqual(self.page.locator("#balance-status").inner_text(), "Ausgeglichen")
        self.assertIn("Tick 38", self.page.locator("#tick-label").inner_text())
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.assertEqual(self.page.locator(".compartment-row").count(), 3)
        if OPTIONS.screenshots:
            OPTIONS.screenshots.mkdir(parents=True, exist_ok=True)
            self.page.screenshot(path=str(OPTIONS.screenshots / "native-viewer-desktop.png"), full_page=True)

    def test_info_describes_the_offline_boundary_without_contacting_the_core(self):
        self.seek(4)
        requests = len(self.requests)
        self.page.locator("#simulation-info > summary").click()
        self.page.locator("#particle-list button").first.click()
        self.assertEqual(self.page.locator("#particle-title").inner_text(), "Transportpaket #1")
        self.assertIn("Gerichtet", self.page.locator("#particle-details").inner_text())
        self.assertIn("0,75 s", self.page.locator("#particle-details").inner_text())
        self.assertEqual(self.page.locator("#simulation-amounts tr").count(), 3)
        self.assertIn("Tick 4", self.page.locator("#simulation-info-summary").inner_text())
        self.page.set_viewport_size({"width":390, "height":844})
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.assertEqual(len(self.requests), requests)

    def test_native_field_hand_reference_imports_and_only_changes_the_observer(self):
        self.page.locator("#import-file").set_input_files(str(ROOT/"tests/reference/field-transport-hand.json"))
        self.page.wait_for_selector("#field-toolbar:not([hidden])")
        self.page.locator("#next").click()
        self.page.locator("#field-panel > summary").click()
        self.page.wait_for_selector("#field-domain-values tr")
        self.assertEqual(self.page.locator("#balance-status").inner_text(),"Ausgeglichen")
        self.assertIn("0,75",self.page.locator("#field-domain-values").inner_text())
        self.assertIn("0,25",self.page.locator("#field-domain-values").inner_text())
        requests=len(self.requests)
        self.page.locator("#field-species").select_option("1");self.page.locator("#field-auto").check()
        self.page.set_viewport_size({"width":390,"height":844})
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth>innerWidth"))
        self.assertEqual(len(self.requests),requests)

    def test_play_pause_step_and_seek_only_read_the_export(self):
        request_count = len(self.requests)
        self.page.locator("#next").click()
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "0,25")
        self.page.locator("#previous").click()
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "0,00")
        self.page.locator("#speed").select_option("4")
        self.page.locator("#play").click()
        self.page.wait_for_function("Number(document.getElementById('timeline').value) >= 3")
        self.page.locator("#play").click()
        self.assertEqual(self.page.locator("#play").get_attribute("aria-pressed"), "false")
        self.page.locator("#restart").click()
        self.assertEqual(self.page.locator("#timeline").input_value(), "0")
        self.assertEqual(len(self.requests), request_count)

    def test_playback_stops_at_the_last_exported_boundary(self):
        self.seek(239)
        self.page.locator("#speed").select_option("4")
        self.page.locator("#play").click()
        self.page.wait_for_function("document.getElementById('timeline').value === '240' && document.getElementById('play').getAttribute('aria-pressed') === 'false'")
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "60,00")

    def test_invalid_import_preserves_the_visible_run(self):
        self.seek(38)
        self.page.locator("#import-file").set_input_files({"name": "invalid.json", "mimeType": "application/json", "buffer": b'{"format":"unknown"}'})
        self.page.wait_for_selector("#error:not([hidden])")
        self.assertEqual(self.page.locator("#timeline").input_value(), "38")
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "9,50")

    def test_a_different_native_recording_can_be_imported(self):
        sample = json.loads((ROOT / "src/viewer/sample-run.json").read_text(encoding="utf-8"))
        sample["frames"] = sample["frames"][:10]
        sample["model"]["name"] = "<script>literal model name</script>"
        self.page.locator("#import-file").set_input_files({"name": "short.json", "mimeType": "application/json", "buffer": json.dumps(sample).encode()})
        self.page.wait_for_function("document.getElementById('timeline').max === '9'")
        self.page.locator("#run-details > summary").click()
        self.assertIn("<script>literal model name</script>", self.page.locator("#manifest").inner_text())
        self.assertEqual(self.page.locator("#manifest script").count(), 0)
        self.seek(9)
        self.assertEqual(self.page.locator("#sim-time").inner_text(), "2,25")

    def test_mobile_layout_keeps_all_controls_inside_the_viewport(self):
        self.page.set_viewport_size({"width": 390, "height": 844})
        self.seek(38)
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.assertTrue(self.page.locator("#play").is_visible())
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "native-viewer-mobile.png"), full_page=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--browser")
    parser.add_argument("--single-process", action="store_true", help="Use a single browser process in constrained test environments")
    parser.add_argument("--screenshots", type=Path)
    OPTIONS, remaining = parser.parse_known_args()
    unittest.main(argv=[__file__, *remaining])
