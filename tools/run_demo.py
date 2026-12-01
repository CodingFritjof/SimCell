"""Build the authoritative native core, export a run, and serve a local observer."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import shutil
import subprocess
import sys
import webbrowser

ROOT = Path(__file__).resolve().parents[1]


def revision():
    try:
        result = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True, check=True)
        dirty = subprocess.run(["git", "status", "--porcelain"], cwd=ROOT, capture_output=True, text=True, check=True)
        return result.stdout.strip() + ("+dirty" if dirty.stdout.strip() else "")
    except (OSError, subprocess.CalledProcessError):
        return "unversioned"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cmake", default=shutil.which("cmake"))
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/native")
    parser.add_argument("--configuration", choices=["Debug", "Release"], default="Release")
    parser.add_argument("--model", type=Path, default=ROOT / "examples/feedback.json")
    parser.add_argument("--ticks", type=int, default=240)
    parser.add_argument("--sample-every", type=int, default=1)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--revision", default=None)
    parser.add_argument("--port", type=int, default=8080)
    parser.add_argument("--no-open", action="store_true")
    parser.add_argument("--skip-build", action="store_true")
    parser.add_argument("--export-only", action="store_true")
    args = parser.parse_args()
    build = args.build_dir.resolve()
    if not args.skip_build:
        if not args.cmake:
            parser.error("CMake >= 3.24 fehlt. Installiere CMake und einen C++20-Compiler oder verwende --cmake PFAD.")
        subprocess.run([args.cmake, "-S", str(ROOT), "-B", str(build),
            f"-DCMAKE_BUILD_TYPE={args.configuration}", f"-DSIMCELL_REVISION={args.revision or revision()}"], check=True)
        subprocess.run([args.cmake, "--build", str(build), "--config", args.configuration, "--parallel", "2"], check=True)
    candidates = [build / "simcell", build / "simcell.exe", build / args.configuration / "simcell.exe", build / args.configuration / "simcell"]
    engine = next((path for path in candidates if path.is_file()), None)
    if engine is None:
        parser.error("Keine native simcell-Executable im Build-Verzeichnis gefunden.")
    destination = ROOT / "build/demo"
    destination.mkdir(parents=True, exist_ok=True)
    for name in ["index.html", "styles.css", "viewer.mjs", "run-data.mjs"]:
        shutil.copy2(ROOT / "src/viewer" / name, destination / name)
    subprocess.run([str(engine), "--model", str(args.model.resolve()), "--ticks", str(args.ticks),
        "--sample-every", str(args.sample_every), "--seed", str(args.seed),
        "--output", str(destination / "sample-run.json"), "--checkpoint", str(destination / "checkpoint.json")], check=True)
    if args.export_only:
        print(f"Anzeige und native Ergebnisse: {destination}")
        return
    handler = partial(SimpleHTTPRequestHandler, directory=str(destination))
    with ThreadingHTTPServer(("127.0.0.1", args.port), handler) as server:
        url = f"http://127.0.0.1:{server.server_address[1]}"
        print(f"\nSimCell-Anzeige: {url}\nDer Kernlauf ist abgeschlossen. Strg+C beendet die lokale Anzeige.", flush=True)
        if not args.no_open:
            webbrowser.open(url)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == "__main__":
    try:
        main()
    except (OSError, subprocess.CalledProcessError) as failure:
        print(f"SimCell-Demo: {failure}", file=sys.stderr)
        sys.exit(2)
