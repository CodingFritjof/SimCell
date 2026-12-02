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

    def example(self, identifier, compartments):
        self.page.wait_for_selector("#example-model:not([disabled])")
        self.page.locator("#example-model").select_option(identifier)
        self.page.wait_for_function("n => document.querySelectorAll('.compartment-row').length === n && !document.getElementById('example-model').disabled", arg=compartments)
        self.assertEqual(self.page.locator("#example-model").input_value(), identifier)

    def open_compartment(self, identifier):
        self.page.get_by_role("button", name=f"Kompartiment {identifier} bearbeiten", exact=True).click()
        self.page.wait_for_selector("#compartment-dialog[open]")
        self.assertIn(self.bridge.request({"op": "status"})["session"]["status"], ["ready", "paused", "stopped"])

    def test_v2_shared_rooms_match_native_concentrations_and_display_controls_are_read_only(self):
        self.example("shared",5);self.step_native(200)
        before=self.bridge.request({"op":"status"});commands=[]
        self.page.on("request",lambda r:commands.append(r.url) if r.method=="POST" else None)
        self.page.locator("#field-panel > summary").click()
        self.page.wait_for_selector("#field-domain-values tr")
        self.assertEqual(self.page.locator("#field-domain-values tr").count(),2)
        layout=before["manifest"]["field_layout"]
        for i,d in enumerate(layout["domains"]):
            expected=sum(before["state"]["field_state"]["amounts"][0][n] for n in d["nodes"])/1e6/d["volume_um3"]
            actual=self.page.locator("#field-domain-values tr").nth(i).locator("td").nth(2).inner_text()
            self.assertAlmostEqual(float(actual.replace('.','').replace(',','.')),expected,delta=1e-4)
        self.assertEqual(self.page.locator("#balance-status").inner_text(),"Ausgeglichen")
        self.assertIn("Konzentration",self.page.locator("#history-title").inner_text())
        self.page.locator("#field-history").select_option("export")
        self.assertIn("Nettoexport",self.page.locator("#history-title").inner_text())
        net=before["state"]["field_state"]["membrane_net"][0][0]/1e6
        actual=self.page.locator("#field-membranes tr").first.locator("td").nth(1).inner_text()
        self.assertEqual(float(actual.replace('.','').replace(',','.')),net)
        self.page.locator("#field-history").select_option("concentration")
        self.page.locator("#field-auto").check();self.page.locator("#field-visible").uncheck();self.page.locator("#field-visible").check()
        self.assertIn("automatische",self.page.locator("#field-scale-label").inner_text())
        self.assertEqual(self.bridge.request({"op":"status"})["state"],before["state"])
        self.assertEqual(commands,[])
        if OPTIONS.screenshots:self.page.screenshot(path=str(OPTIONS.screenshots/"fields-shared-desktop.png"),full_page=True)

    def test_v2_field_dose_changes_shared_concentration_without_reset(self):
        self.example("shared",5);self.step_native(20);self.open_compartment("P1")
        self.page.locator('input[data-domain="cytosol"][data-field-species="protein"]').fill("2")
        self.page.locator("#compartment-apply-dose").click()
        self.page.wait_for_function("document.getElementById('compartment-dose-result').textContent.includes('übernommen')")
        native=self.bridge.request({"op":"status"});l=native["manifest"]["field_layout"];d=next(d for d in l["domains"] if d["id"]=="cytosol")
        actual=sum(native["state"]["field_state"]["amounts"][0][n] for n in d["nodes"])/1e6/d["volume_um3"]
        self.assertEqual(actual,2);self.assertEqual(native["state"]["tick"],20)
        self.assertGreater(native["state"]["field_state"]["external_in"][0],0)
        self.page.locator("#done-compartment").click();self.page.locator("#next").click();self.wait_tick(21)
        self.assertEqual(self.page.get_by_role("button",name="Kompartiment P1 bearbeiten",exact=True).locator(".module-status").inner_text(),"gehemmt")
        self.assertEqual(self.page.locator("#example-model").input_value(),"shared")

    def test_v2_domain_geometry_modes_initial_amounts_and_membrane_parameters_reach_native_model(self):
        self.example("shared",5);self.step_native(30);self.open_compartment("P1")
        def f(key):return self.page.locator(f'[data-field="{key}"]')
        f("domains/0/initial/0/amount").fill("320")
        self.page.get_by_text("Position und Volumen",exact=True).click()
        for key,value in [("min/0","-12"),("max/0","8"),("min/1","-8"),("max/1","8")]:f("domains/0/"+key).fill(value)
        f("domains/0/mode").select_option("spatial")
        self.page.get_by_text("Aktivierung und Hemmung",exact=True).click();f("rules/0/concentrations/0/min").fill("1.5")
        self.page.get_by_text("Ausgehender Transport",exact=True).click();f("fields/0/diffusion_um2_s").fill("2");f("membranes/0/permeability/0/um_s").fill("0.03")
        self.page.locator("#compartment-apply-model").click()
        self.page.wait_for_function("document.getElementById('compartment-note').textContent.startsWith('Modell übernommen')")
        value=self.bridge.request({"op":"status"});layout=value["manifest"]["field_layout"];domain=layout["domains"][0]
        self.assertEqual(value["state"]["tick"],0);self.assertEqual(domain["volume_um3"],640);self.assertEqual(domain["mode"],"spatial")
        self.assertEqual(sum(value["state"]["field_state"]["amounts"][0][n] for n in domain["nodes"]),320000000)
        self.assertEqual(value["model"]["rules"][0]["concentrations"][0]["min"],1.5)
        self.assertEqual(value["model"]["membranes"][0]["permeability"][0]["um_s"],.03)
        self.assertIn("640",self.page.locator("#compartment-domain-note").inner_text())
        self.page.locator("#done-compartment").click();self.assertEqual(self.page.locator("#example-model").input_value(),"custom")

    def test_v2_invalid_geometry_keeps_the_complete_paused_state(self):
        self.example("shared",5);self.step_native(20);self.open_compartment("P1")
        before=self.bridge.request({"op":"status"})
        self.page.get_by_text("Position und Volumen",exact=True).click()
        self.page.locator('[data-field="domains/0/min/0"]').fill("-7.5")
        self.page.locator("#compartment-apply-model").click();self.page.wait_for_selector("#compartment-error:not([hidden])")
        self.assertIn("Gitterkanten",self.page.locator("#compartment-error").inner_text())
        self.assertEqual(self.bridge.request({"op":"status"})["state"],before["state"])

    def test_v2_spatial_slice_changes_actual_pixels_and_mobile_fits(self):
        self.example("spatial",5)
        value=self.bridge.request({"op":"status"});model=value["model"];model["field_grid"]["shape"][2]=2
        for seed in model["field_seeds"]:
            if seed["species"]=="tracer":seed["position"]=[-6.5,1.5,.5]
        self.assertTrue(self.bridge.request({"op":"model","model":model})["ok"])
        self.page.wait_for_function("document.getElementById('field-z').max==='1'")
        self.page.locator("#field-species").select_option("1")
        def pixel():
            return self.page.locator("#scene").evaluate("e=>{const b=e.getBoundingClientRect(),s=Math.min((b.width-70)/24,(b.height-70)/16);return e.getContext('2d').getImageData(Math.round(b.width/2-6.5*s),Math.round(b.height/2-1.5*s),1,1).data[0]}")
        upper=pixel()
        self.page.locator("#field-z").evaluate("e=>{e.value=0;e.dispatchEvent(new Event('change'))}")
        self.assertGreater(upper,pixel()+40)
        self.page.set_viewport_size({"width":390,"height":844})
        self.page.locator("#field-panel > summary").click()
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth>innerWidth"))
        self.assertEqual(self.bridge.request({"op":"status"})["state"]["tick"],0)
        if OPTIONS.screenshots:self.page.screenshot(path=str(OPTIONS.screenshots/"fields-spatial-mobile.png"),full_page=True)

    def test_simulation_info_reports_native_balances_and_filters_diffusion_without_commands(self):
        self.example("medium", 8); self.step_native(120)
        before = self.bridge.request({"op": "status"})
        commands = []
        self.page.on("request", lambda request: commands.append(request.url) if request.method == "POST" else None)
        self.page.locator("#show-simulation-info").click()
        self.assertIn("3D-Zielradius", self.page.locator("#diffusion-explanation").inner_text())
        self.assertEqual(self.page.locator("#simulation-amounts tr").count(), 4)
        for i, species in enumerate(before["model"]["species"]):
            state, model = before["state"], before["model"]
            free = sum(n for n, place in zip(state["marking"], model["places"]) if place["species"] == species)
            transit = sum(p["amount"] for p in state["particles"] if model["places"][p["place"]]["species"] == species)
            cells = self.page.locator("#simulation-amounts tr").nth(i).locator("td").all_text_contents()
            self.assertEqual([int(v.replace('.', '')) for v in cells], [free, state["ledger"]["reacting"][i], transit, free+state["ledger"]["reacting"][i]+transit])
        self.page.locator("#info-transport").select_option("diffusion")
        self.assertGreater(self.page.locator("#particle-list tr").count(), 0)
        self.assertLessEqual(self.page.locator("#particle-list tr").count(), 25)
        self.assertTrue(all("Diffusion" in text for text in self.page.locator("#particle-list tr").all_text_contents()))
        self.page.locator("#particle-list button").first.click()
        self.assertIn("Kein fester Termin", self.page.locator("#particle-details").inner_text())
        self.assertEqual(self.bridge.request({"op": "status"})["state"], before["state"])
        self.assertEqual(commands, [])
        self.page.set_viewport_size({"width": 390, "height": 844})
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "simulation-info-mobile.png"), full_page=True)

    def test_clicking_a_transport_point_identifies_it_and_tracks_its_native_lifetime(self):
        self.step_native(4)
        before = self.bridge.request({"op": "status"})["state"]
        canvas = self.page.locator("#scene"); box = canvas.bounding_box()
        canvas.click(position={"x": 115 + (3/7) * (box["width"] - 230), "y": box["height"] - 75})
        self.page.wait_for_function("document.getElementById('particle-title').textContent === 'Transportpaket #1'")
        self.assertIn("A → B", self.page.locator("#particle-details").inner_text())
        self.assertIn("0,75 s", self.page.locator("#particle-details").inner_text())
        self.assertEqual(self.bridge.request({"op": "status"})["state"], before)
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "simulation-info-desktop.png"), full_page=True)
        self.step_native(2)
        self.assertIn("1,25 s", self.page.locator("#particle-details").inner_text())
        self.step_native(4)
        self.page.wait_for_selector("#particle-empty:not([hidden])")
        self.assertIn("nicht unterwegs", self.page.locator("#particle-empty").inner_text())
        self.page.locator("#restart").click(); self.wait_tick(0)
        self.assertEqual(self.page.locator("#particle-title").inner_text(), "Ein Transportpaket genauer ansehen")

    def test_examples_replace_the_native_definition_and_reset_the_run(self):
        self.step_native(20)
        self.example("medium", 8)
        state = self.bridge.request({"op": "status"})
        self.assertEqual(state["state"]["tick"], 0)
        self.assertIn("48 Reaktionen", self.page.locator("#example-counts").inner_text())
        self.page.locator("#play").click()
        self.page.wait_for_function("document.getElementById('play-text').textContent === 'Pause'")
        self.example("complex", 16)
        state = self.bridge.request({"op": "status"})
        self.assertEqual(state["state"]["tick"], 0)
        self.assertNotEqual(state["session"]["status"], "running")
        self.assertEqual(len(state["model"]["transitions"]), 192)
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.step_native(120)
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "examples-complex-desktop.png"), full_page=True)
        self.page.locator("#reload-example").click(); self.wait_tick(0)
        self.assertEqual(self.page.locator("#example-model").input_value(), "complex")

    def test_compartment_dialog_pauses_and_changes_absolute_native_quantities(self):
        self.page.locator("#play").click()
        self.page.wait_for_function("Number(document.getElementById('timeline').value) >= 2")
        self.open_compartment("A")
        before = self.bridge.request({"op": "status"})
        self.page.locator('#compartment-pools input[data-place="A.inhibitor"]').fill("5")
        self.page.locator("#compartment-apply-dose").click()
        self.page.wait_for_function("document.getElementById('compartment-dose-result').textContent.includes('übernommen')")
        after = self.bridge.request({"op": "status"})
        self.assertEqual(after["state"]["tick"], before["state"]["tick"])
        self.assertEqual(after["state"]["marking"][0], 5)
        self.assertEqual(after["state"]["ledger"]["external_in"][0] - before["state"]["ledger"]["external_in"][0], 5 - before["state"]["marking"][0])
        self.assertEqual(after["session"]["status"], "paused")
        self.page.locator("#done-compartment").click()
        self.assertEqual(self.page.locator("#example-model").input_value(), "simple")
        self.page.locator("#next").click(); self.wait_tick(before["state"]["tick"] + 1)
        self.assertEqual(self.page.locator(".module-status").first.inner_text(), "gehemmt")

    def test_compartment_parameters_reset_native_state_and_mark_custom_model(self):
        self.step_native(20); self.open_compartment("A")
        def field(key):
            return self.page.locator(f'input[data-field="{key}"]')
        field("places/0/initial").fill("7")
        self.page.get_by_text("Reaktionszeiten", exact=True).click()
        field("transitions/1/delay_ticks").fill("9")
        self.page.get_by_text("Aktivierung und Hemmung", exact=True).click()
        field("rules/0/reads/0/weight").fill("4")
        self.page.get_by_text("Ausgehender Transport", exact=True).click()
        field("routes/0/speed_um_s").fill("13")
        self.page.get_by_text("Position und Volumen", exact=True).click()
        field("compartments/0/position/0").fill("-9")
        field("compartments/0/volume_um3").fill("3.2")
        self.page.locator("#compartment-apply-model").click()
        self.page.wait_for_function("document.getElementById('compartment-note').textContent.startsWith('Modell übernommen')")
        after = self.bridge.request({"op": "status"})
        self.assertEqual(after["state"]["tick"], 0)
        self.assertEqual(after["state"]["marking"][0], 7)
        self.assertEqual(after["session"]["frontier_tick"], 0)
        model = after["model"]
        self.assertEqual(model["transitions"][1]["delay_ticks"], 9)
        self.assertEqual(model["rules"][0]["reads"][0]["weight"], 4)
        self.assertEqual(model["routes"][0]["speed_um_s"], 13)
        self.assertEqual(model["compartments"][0]["position"][0], -9)
        self.assertEqual(model["compartments"][0]["volume_um3"], 3.2)
        self.page.locator("#done-compartment").click()
        self.assertEqual(self.page.locator("#example-model").input_value(), "custom")
        self.example("simple", 3)
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["marking"][0], 0)

    def test_dialog_rejects_negative_amounts_cancel_and_stale_state_do_not_overwrite(self):
        self.open_compartment("A")
        quantity = self.page.locator('#compartment-pools input[data-place="A.inhibitor"]')
        quantity.fill("-1"); self.page.locator("#compartment-apply-dose").click()
        self.assertTrue(quantity.evaluate("e => !e.validity.valid"))
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["marking"][0], 0)
        self.page.locator("#done-compartment").click()
        self.open_compartment("A"); quantity.fill("8")
        # A second native client edits after the dialog was opened.
        self.bridge.request({"op": "inputs", "inputs": [{"place": "A.inhibitor", "delta": 3}]})
        self.page.locator("#compartment-apply-dose").click()
        self.page.wait_for_selector("#compartment-error:not([hidden])")
        self.assertEqual(self.bridge.request({"op": "status"})["state"]["marking"][0], 3)
        self.page.locator("#done-compartment").click()

    def test_mobile_complex_dialog_is_usable_and_canvas_selection_opens_it(self):
        self.page.set_viewport_size({"width": 390, "height": 844})
        self.example("complex", 16)
        self.open_compartment("N16")
        self.assertFalse(self.page.evaluate("document.documentElement.scrollWidth > innerWidth"))
        self.assertFalse(self.page.locator("#compartment-dialog").evaluate("e => e.scrollWidth > e.clientWidth"))
        self.assertEqual(self.page.locator("#compartment-pools input").count(), 6)
        if OPTIONS.screenshots:
            self.page.screenshot(path=str(OPTIONS.screenshots / "examples-editor-mobile.png"), full_page=True)
        self.page.locator("#done-compartment").click()
        self.example("simple", 3)
        # Native C is centered at the top of the original triangle projection.
        canvas = self.page.locator("#scene")
        box = canvas.bounding_box()
        canvas.click(position={"x": box["width"] / 2, "y": 75})
        self.page.wait_for_selector("#compartment-dialog[open]")
        self.assertEqual(self.page.locator("#compartment-title").inner_text(), "Kompartiment C")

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
