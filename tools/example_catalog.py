"""Versioned example definitions; no simulation or canonical-model hashing."""
import json
from pathlib import Path
import re

DIRECTORY = Path(__file__).resolve().parents[1] / "examples"


def model_counts(model):
    return {**{key: len(model.get(key, [])) for key in ["compartments", "places", "transitions", "routes", "modules", "rules"]},
        "initial_molecules": None if model.get("schema") == "simcell.model.v2" else sum(place.get("initial", 0) for place in model["places"]),
        "domains": len(model.get("domains", [])), "fields": len(model.get("fields", [])),
        "diffusion_routes": sum(route.get("kind") == "diffusion" for route in model.get("routes", []))}


class ExampleCatalog:
    def __init__(self, directory=DIRECTORY):
        self.directory = Path(directory).resolve()
        value = json.loads((self.directory / "catalog.json").read_text(encoding="utf-8"))
        if value.get("format") != "simcell.examples.v1":
            raise ValueError("unsupported example catalog")
        self.entries = {}
        for item in value["examples"]:
            if not re.fullmatch(r"[a-z][a-z0-9_-]{0,40}", item["id"]) or not re.fullmatch(r"[a-z0-9_-]+\.json", item["file"]):
                raise ValueError("invalid example identifier/file")
            if item["id"] in self.entries:
                raise ValueError("duplicate example identifier")
            self.entries[item["id"]] = item

    def path(self, identifier):
        if identifier not in self.entries:
            raise KeyError("unknown example")
        return self.directory / self.entries[identifier]["file"]

    def model(self, identifier):
        path = self.path(identifier)
        if path.stat().st_size > 2 * 1024 * 1024:
            raise ValueError("example exceeds 2 MiB")
        return json.loads(path.read_text(encoding="utf-8"))

    def listing(self, bridge):
        initial = next((key for key in self.entries if self.path(key).resolve() == bridge.model_path), None)
        return {"format": "simcell.examples.v1", "initial_example_id": initial,
            "initial_model_hash": bridge.initial_model_hash,
            "examples": [{**item, "counts": model_counts(self.model(key))} for key, item in self.entries.items()]}
