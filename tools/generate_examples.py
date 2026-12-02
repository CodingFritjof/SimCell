"""Generate bounded synthetic workload definitions; the native core performs all simulation."""
import argparse
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def network(complex_model=False):
    n = 16 if complex_model else 8
    species = ["precursor", "signal", "inhibitor", "waste"] + (["protein", "energy"] if complex_model else [])
    symbols = ["open", "closed", "resting", "responding"] + (["scaffold", "bud"] if complex_model else [])
    model = {"schema": "simcell.model.v1", "name": "Komplex · gekoppeltes Belastungsnetz" if complex_model else "Mittel · gekoppeltes Signalnetz",
        "units": {"time": "s", "length": "um", "amount": "molecule"}, "tick_seconds": 0.1,
        "rewrite_interval": 1, "space": {"min": [-32, -32, -12], "max": [32, 32, 12]},
        "limits": {"modules": 5000 if complex_model else 1000, "particles": 20000 if complex_model else 3000},
        "species": species, "symbols": symbols, "compartments": [], "places": [], "routes": [], "transitions": [], "modules": [], "rules": []}
    def node(i):
        return f"N{i % n + 1:02}"
    def arc(place, weight=1, route=None):
        return {"place": place, "weight": weight, **({"route": route} if route else {})}
    def rule(identifier, symbol, successors, **fields):
        model["rules"].append({"id": identifier, "compartment": identifier.split('.')[0], "symbol": symbol, "successors": successors, **fields})
    def transition(identifier, source, target, weight=1, delay=1, period=1, route=None, **fields):
        model["transitions"].append({"id": identifier, "compartment": identifier.split('.')[0], "delay_ticks": delay, "period_ticks": period,
            "inputs": [arc(source, weight)], "outputs": [arc(target, weight, route)], **fields})
    for i in range(n):
        cell = node(i)
        if complex_model:
            x, y = ((i % 4) - 1.5) * 12, (1.5 - i // 4) * 12
        else:
            x, y = round(12 * math.cos(2 * math.pi * i / n), 3), round(12 * math.sin(2 * math.pi * i / n), 3)
            x, y = (0 if abs(x) < 1e-9 else x), (0 if abs(y) < 1e-9 else y)
        model["compartments"].append({"id": cell, "position": [x, y, 0], "volume_um3": 1})
        initial = {"precursor": 512 if complex_model else 96, "signal": 16 + 4*(i % 4) if complex_model else 4+i % 3,
            "inhibitor": 2*(i % 4) if complex_model else i % 3, "waste": 4 if complex_model else 0, "protein": 8, "energy": 8}
        for substance in species:
            model["places"].append({"id": f"{cell}.{substance}", "compartment": cell, "species": substance, "initial": initial[substance]})
        forward, backward, shortcut = f"{cell}.forward", f"{cell}.feedback", f"{cell}.shortcut"
        for identifier, target in [(forward, node(i+1)), (backward, node(i-1))]:
            model["routes"].append({"id": identifier, "source": cell, "target": target, "kind": "directed", "speed_um_s": 4 + i % 3})
        diffuse = i % 3 != 0 if complex_model else i % 2 == 0
        model["routes"].append({"id": shortcut, "source": cell, "target": node(i+(4 if complex_model else 2)),
            **({"kind": "diffusion", "diffusion_um2_s": 1.2 + 0.3*(i % 4), "capture_radius_um": 1.5}
               if diffuse else {"kind": "directed", "speed_um_s": 3})})
        burst = 4 if complex_model else 1
        threshold = 24 if complex_model else 8
        transition(f"{cell}.emit", f"{cell}.precursor", f"{node(i+1)}.signal", burst, period=1 if complex_model else 2,
            route=forward, requires_symbol="open", inhibitors=[arc(f"{cell}.inhibitor", threshold+4)], priority=5)
        transition(f"{cell}.respond", f"{cell}.signal", f"{node(i-1)}.inhibitor", 2 if complex_model else 1,
            delay=2+i % 3, period=1+i % 2, route=backward, requires_symbol="responding", priority=2)
        transition(f"{cell}.decay", f"{cell}.inhibitor", f"{cell}.waste", period=3+i % 3, priority=0)
        transition(f"{cell}.recycle", f"{cell}.waste", f"{cell}.precursor", delay=2, priority=1)
        transition(f"{cell}.salvage", f"{cell}.signal", f"{cell}.precursor", period=9, priority=8)
        transition(f"{cell}.relay", f"{cell}.signal", f"{node(i+(4 if complex_model else 2))}.signal", burst,
            period=3+i % 3, route=shortcut, reads=[arc(f"{cell}.signal", 8 if complex_model else 6)], priority=4)
        for symbol in ["open", "resting"] + (["scaffold"] if complex_model else []):
            model["modules"].append({"id": len(model["modules"])+1, "compartment": cell, "symbol": symbol, "value": 0, "age": 0})
        rule(f"{cell}.close", "open", [{"symbol": "closed", "age": 0}], reads=[arc(f"{cell}.inhibitor", threshold)])
        rule(f"{cell}.reopen", "closed", [{"symbol": "open", "age": 0}], inhibitors=[arc(f"{cell}.inhibitor", 8 if complex_model else 3)])
        rule(f"{cell}.activate", "resting", [{"symbol": "responding", "age": 0}], reads=[arc(f"{cell}.signal", 4 if complex_model else 3)])
        rule(f"{cell}.rest", "responding", [{"symbol": "resting", "age": 0}], inhibitors=[arc(f"{cell}.signal", 2)])
        if complex_model:
            transition(f"{cell}.inhibitor_export", f"{cell}.inhibitor", f"{node(i+4)}.inhibitor", 2,
                period=3, route=shortcut, reads=[arc(f"{cell}.inhibitor", 16)], priority=-1)
            transition(f"{cell}.protein_synthesis", f"{cell}.signal", f"{cell}.protein", 2, delay=4,
                period=2, requires_symbol="responding", priority=3)
            transition(f"{cell}.protein_export", f"{cell}.protein", f"{node(i+1)}.protein", 2, period=3, route=forward, priority=4)
            transition(f"{cell}.protein_decay", f"{cell}.protein", f"{cell}.waste", period=5, priority=0)
            transition(f"{cell}.energy_activation", f"{cell}.precursor", f"{cell}.energy", delay=2,
                reads=[arc(f"{cell}.protein", 2)], requires_symbol="bud", priority=6)
            transition(f"{cell}.energy_recovery", f"{cell}.energy", f"{cell}.precursor", delay=3, priority=1)
            rule(f"{cell}.grow", "scaffold", [{"symbol": "scaffold", "value_delta": 1}, {"symbol": "bud", "value": 0, "age": 0}],
                max_value=2, reads=[arc(f"{cell}.protein", 4)])
            rule(f"{cell}.growth_reset", "scaffold", [{"symbol": "scaffold", "value": 0, "age": 0}],
                min_value=1, inhibitors=[arc(f"{cell}.protein", 4)])
            rule(f"{cell}.bud_age", "bud", [{"symbol": "bud", "age_delta": 1}], max_age=2, priority=10)
            rule(f"{cell}.bud_remove", "bud", [], min_age=3, priority=0)
    return model


def generated_files():
    catalog = {"format": "simcell.examples.v1", "examples": [
        {"id": "simple", "name": "Einfach · Regelkreis", "file": "feedback.json", "description": "Drei Kompartimente mit gerichteter negativer Rückkopplung."},
        {"id": "medium", "name": "Mittel · Signalnetz", "file": "medium.json", "description": "Acht gekoppelte Kompartimente, endliche Ressourcen und gemischter Transport."},
        {"id": "complex", "name": "Komplex · Belastungsnetz", "file": "complex.json", "description": "16 Kompartimente mit Diffusion, Protein-/Energiezyklus und L-Modul-Geburt/Löschung."}]}
    catalog["examples"] += [
        {"id":"shared", "name":"Konzentration · gemeinsamer Raum", "file":"shared.json", "description":"Zwei Produzenten, unabhängiger Sensor und aktiver Membranexport in gemeinsamen Stoffräumen."},
        {"id":"spatial", "name":"Konzentration · räumlicher Gradient", "file":"spatial.json", "description":"Lokale Konzentrationssensoren, Felddiffusion und selektive Membran; ein Marker bleibt innen."},
        {"id":"secretory", "name":"Konzentration · ER / Golgi / Sekretion", "file":"secretory.json", "description":"Vereinfachtes Funktionsmodell: Glukosereiz, ER, Golgi, Granula und Exocytose; biologisch nicht kalibriert."}]
    return {"catalog.json": catalog, "medium.json": network(), "complex.json": network(True)}


def main():
    parser = argparse.ArgumentParser(description=__doc__); parser.add_argument("--check", action="store_true"); args = parser.parse_args()
    for name, value in generated_files().items():
        path = ROOT / "examples" / name; content = json.dumps(value, ensure_ascii=False, indent=2) + "\n"
        if args.check:
            if not path.exists() or path.read_text(encoding="utf-8") != content:raise SystemExit(f"outdated example: {path}")
        else:
            path.write_text(content, encoding="utf-8")
        print(name)


if __name__ == "__main__":
    main()
