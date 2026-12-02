"""Generate native v2 field models; this module never advances a simulation."""
import argparse
import json
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]


def site(name, domain, position):
    return {"id": name, "domain": domain, "position": position, "volume_um3": 1}


def field_arc(domain, species, weight=1, membrane=None):
    return {"domain": domain, "species": species, "weight": weight, **({"membrane": membrane} if membrane else {})}


def local_arc(place, weight=1, route=None):
    return {"place": place, "weight": weight, **({"route": route} if route else {})}


def transition(name, compartment, **values):
    return {"id": name, "compartment": compartment, "delay_ticks": 1, "period_ticks": 1, **values}


def shell(name, spatial=False):
    lo, hi = [-12, -8, -1], [12, 8, 1]
    return {"schema": "simcell.model.v2", "name": name,
        "units": {"time": "s", "length": "um", "amount": "molecule", "concentration": "molecule/um3"},
        "tick_seconds": 0.1, "rewrite_interval": 1, "space": {"min": lo, "max": hi},
        "limits": {"modules": 1000, "particles": 10000}, "field_grid": {"shape": [24, 16, 1]},
        "species": ["protein"], "symbols": ["open", "closed"],
        "fields": [{"species": "protein", "diffusion_um2_s": 4, "display_max": 2}],
        "domains": [{"id": "outside", "mode": "mixed", "min": lo, "max": hi, "initial": []},
            {"id": "cytosol", "parent": "outside", "mode": "spatial" if spatial else "mixed", "min": [-8,-5,-1], "max": [8,5,1], "initial": []}],
        "membranes": [{"id": "cell_surface", "inside": "cytosol", "outside": "outside", "permeability": [{"species": "protein", "um_s": 0.015 if spatial else 0}]}],
        "compartments": [], "places": [], "routes": [], "modules": [], "rules": [], "transitions": []}


def regulation(spatial=False):
    m = shell("Feld · räumlicher Gradient" if spatial else "Feld · gemeinsamer Produktions-/Exportregler", spatial)
    m["compartments"] = [site("P1", "cytosol", [-5.5, 0.5, 0]), site("P2", "cytosol", [-2.5, 2.5, 0]),
        site("S", "cytosol", [3.5, 0.5, 0]), site("E", "cytosol", [7.5, 0.5, 0]), site("O", "outside", [10.5, .5, 0])]
    for i, name in enumerate(["P1", "P2", "S"]):
        m["modules"].append({"id": i+1, "compartment": name, "symbol": "open", "value": 0, "age": 0})
        for rule_name, symbol, successor, bound, amount in [("close", "open", "closed", "min", 1.2), ("open", "closed", "open", "max", .6)]:
            m["rules"].append({"id": f"{name}.{rule_name}", "compartment": name, "symbol": symbol,
                "concentrations": [{"domain": "cytosol", "species": "protein", bound: amount}],
                "successors": [{"symbol": successor, "age": 0}]})
    for name in ["P1", "P2"]:
        m["transitions"].append(transition(name+".produce", name, period_ticks=3 if spatial else 2,
            requires_symbol="open", field_outputs=[field_arc("cytosol", "protein", 6 if spatial else 12)]))
    m["transitions"].append(transition("E.export", "E", period_ticks=2,
        field_inputs=[field_arc("cytosol", "protein", 1 if spatial else 8)], field_outputs=[field_arc("outside", "protein", 1 if spatial else 8, "cell_surface")]))
    if spatial:
        m["species"].append("tracer"); m["fields"].append({"species": "tracer", "diffusion_um2_s": 1, "display_max": 1})
        m["field_seeds"] = [{"domain": "cytosol", "species": "tracer", "position": [-5.5,.5,0], "amount": 40},
            {"domain": "cytosol", "species": "protein", "position": [-5.5,.5,0], "amount": 12}]
    return m


def secretory():
    m = shell("Feld · ER, Golgi, Granula und Sekretion")
    m["symbols"] = ["resting", "active"]
    m["species"] = ["glucose", "proinsulin", "insulin", "signal"]
    m["fields"] = [{"species": "glucose", "diffusion_um2_s": 1, "display_max": 1},
        {"species": "proinsulin", "diffusion_um2_s": .1, "display_max": 2},
        {"species": "insulin", "diffusion_um2_s": .2, "display_max": 4}]
    m["domains"][0]["initial"] = [{"species": "glucose", "concentration": 1}]
    m["domains"] += [
        {"id": "ER", "parent": "cytosol", "mode": "mixed", "min": [-7,-3,-1], "max": [-3,3,1], "initial": []},
        {"id": "Golgi", "parent": "cytosol", "mode": "mixed", "min": [-1,-3,-1], "max": [2,3,1], "initial": []},
        {"id": "Granula", "parent": "cytosol", "mode": "mixed", "min": [4,-2,-1], "max": [7,2,1], "initial": []}]
    m["membranes"] = [{"id": "cell_surface", "inside": "cytosol", "outside": "outside", "permeability": [{"species": "glucose", "um_s": .6}]}]
    for organelle in ["ER", "Golgi", "Granula"]:
        m["membranes"].append({"id": organelle+"_surface", "inside": organelle, "outside": "cytosol", "permeability": []})
    m["compartments"] = [site("ER", "ER", [-5,0,0]), site("G", "Golgi", [.5,0,0]), site("V", "Granula", [5.5,0,0]),
        site("S", "cytosol", [.5,4.5,0]), site("O", "outside", [10.5,0,0])]
    m["places"] = [{"id": name, "compartment": comp, "species": species, "initial": 0} for name,comp,species in
        [("G.cargo","G","proinsulin"),("V.cargo","V","insulin"),("V.trigger","V","signal"),("O.cargo","O","insulin")]]
    for name, source, target, membranes in [("er_golgi","ER","G",["ER_surface","Golgi_surface"]),
        ("golgi_granula","G","V",["Golgi_surface","Granula_surface"]),
        ("glucose_signal","S","V",["Granula_surface"]),
        ("exocytosis","V","O",["Granula_surface","cell_surface"])]:
        m["routes"].append({"id": name, "source": source, "target": target, "kind": "directed", "speed_um_s": 12, "membranes": membranes})
    m["modules"] = [{"id":1,"compartment":"S","symbol":"resting","age":0,"value":0}]
    for name,symbol,next_symbol,bound,value in [("S.activate","resting","active","min",.35),("S.rest","active","resting","max",.25)]:
        m["rules"].append({"id":name,"compartment":"S","symbol":symbol,
            "concentrations":[{"domain":"cytosol","species":"glucose",bound:value}],"successors":[{"symbol":next_symbol,"age":0}]})
    m["transitions"] = [
        transition("ER.synthesis","ER",period_ticks=3,field_outputs=[field_arc("ER","proinsulin",8)],
            concentrations=[{"domain":"ER","species":"proinsulin","max":2}]),
        transition("ER.ship","ER",delay_ticks=3,period_ticks=2,field_inputs=[field_arc("ER","proinsulin",4)],outputs=[local_arc("G.cargo",4,"er_golgi")]),
        transition("G.mature","G",delay_ticks=3,inputs=[local_arc("G.cargo",2)],field_outputs=[field_arc("Golgi","insulin",2)]),
        transition("G.ship","G",delay_ticks=2,field_inputs=[field_arc("Golgi","insulin",2)],outputs=[local_arc("V.cargo",2,"golgi_granula")]),
        transition("V.store","V",inputs=[local_arc("V.cargo",2)],field_outputs=[field_arc("Granula","insulin",2)]),
        transition("S.trigger","S",period_ticks=3,requires_symbol="active",outputs=[local_arc("V.trigger",1,"glucose_signal")]),
        transition("V.signal_decay","V",period_ticks=2,inputs=[local_arc("V.trigger")]),
        transition("V.release","V",period_ticks=2,field_inputs=[field_arc("Granula","insulin",2)],reads=[local_arc("V.trigger")],outputs=[local_arc("O.cargo",2,"exocytosis")]),
        transition("O.receive","O",inputs=[local_arc("O.cargo",2)],field_outputs=[field_arc("outside","insulin",2)]),
        transition("O.clearance","O",period_ticks=3,field_inputs=[field_arc("outside","insulin")])]
    return m


def generated():
    models = {"shared.json": regulation(), "spatial.json": regulation(True), "secretory.json": secretory()}
    for model in models.values():
        for domain in model["domains"]:
            present = {entry["species"] for entry in domain["initial"]}
            domain["initial"] += [{"species": f["species"], "amount": 0} for f in model["fields"] if f["species"] not in present]
        for membrane in model["membranes"]:
            present = {entry["species"] for entry in membrane["permeability"]}
            membrane["permeability"] += [{"species": f["species"], "um_s": 0} for f in model["fields"] if f["species"] not in present]
    return models


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("--check",action="store_true");a=p.parse_args()
    for name,model in generated().items():
        path=ROOT/"examples"/name;content=json.dumps(model,ensure_ascii=False,indent=2)+"\n"
        if a.check:
            if not path.exists() or path.read_text(encoding="utf-8")!=content:raise SystemExit("outdated model: "+name)
        else:path.write_text(content,encoding="utf-8")
        print(name)


if __name__=="__main__":main()
