"""Loopback HTTP adapter for the native control protocol. No simulation logic."""
from collections import deque
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import subprocess
import threading
import time
import uuid
from urllib.parse import urlsplit
from example_catalog import ExampleCatalog


class NativeError(RuntimeError):
    pass


def unique_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate JSON key: {key}")
        result[key] = value
    return result


def invalid_constant(value):
    raise ValueError(f"nonfinite JSON constant: {value}")


class NativeBridge:
    def __init__(self, engine, model, seed=42, history_ticks=4096, checkpoint_every=128, history_mb=64):
        self._condition = threading.Condition()
        self._send_lock = threading.Lock()
        self._ready = threading.Event()
        self._latest = {}
        self._replies = {}
        self._next_id = 1
        self._waiting_id = None
        self.instance_id = uuid.uuid4().hex
        self.model_path = Path(model).resolve()
        self._failure = None
        self._closing = False
        self._errors = deque(maxlen=20)
        self.process = subprocess.Popen([str(Path(engine).resolve()), "--model", str(Path(model).resolve()),
            "--seed", str(seed), "--serve", "--history-ticks", str(history_ticks),
            "--checkpoint-every", str(checkpoint_every), "--history-mb", str(history_mb)],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
            text=True, encoding="utf-8", bufsize=1)
        self._reader = threading.Thread(target=self._read, daemon=True)
        self._stderr = threading.Thread(target=self._read_errors, daemon=True)
        self._reader.start()
        self._stderr.start()
        if not self._ready.wait(15) or self._failure:
            details = self._failure or "native startup timed out"
            self.close()
            raise NativeError(details + ": " + " ".join(self._errors))
        self.initial_model_hash = self.snapshot()["manifest"]["model_hash"]

    def _read_errors(self):
        for line in self.process.stderr:
            self._errors.append(line.strip()[:500])

    def _read(self):
        try:
            for line in self.process.stdout:
                event = json.loads(line)
                with self._condition:
                    if event.get("serial", -1) >= self._latest.get("serial", -1) and "state" in event:
                        for key in ["format", "model", "manifest", "state", "session", "serial"]:
                            if key in event:
                                self._latest[key] = event[key]
                        self._ready.set()
                    if event.get("type") == "reply" and event.get("id") == self._waiting_id:
                        self._replies[event["id"]] = event
                    self._condition.notify_all()
        except (ValueError, KeyError) as failure:
            self._failure = f"invalid native protocol: {failure}"
        finally:
            with self._condition:
                if not self._closing:
                    self._failure = self._failure or "native process disconnected"
                self._ready.set()
                self._condition.notify_all()

    def snapshot(self):
        with self._condition:
            if self._failure:
                raise NativeError(self._failure)
            # Event values are never modified after publication. Copy the outer mapping.
            return {**self._latest, "instance_id": self.instance_id}

    def request(self, command, timeout=10):
        if not isinstance(command, dict) or "id" in command:
            raise ValueError("command must be an object without a client-assigned id")
        with self._send_lock:
            with self._condition:
                if self._failure:
                    raise NativeError(self._failure)
                identifier = self._next_id
                self._next_id += 1
                self._waiting_id = identifier
                self._replies.clear()
            data = json.dumps({**command, "id": identifier}, ensure_ascii=False, allow_nan=False, separators=(",", ":"))
            if len(data.encode("utf-8")) > 2 * 1024 * 1024:
                raise ValueError("command exceeds 2 MiB")
            try:
                self.process.stdin.write(data + "\n")
                self.process.stdin.flush()
            except (BrokenPipeError, OSError) as failure:
                raise NativeError("native control channel is closed") from failure
            deadline = time.monotonic() + timeout
            with self._condition:
                while identifier not in self._replies:
                    if self._failure:
                        raise NativeError(self._failure)
                    remaining = deadline - time.monotonic()
                    if remaining <= 0:
                        raise TimeoutError("native command timed out; inspect status before retrying")
                    self._condition.wait(remaining)
                return {**self._replies.pop(identifier), "instance_id": self.instance_id}

    def close(self):
        if self._closing:
            return
        self._closing = True
        try:
            if self.process.poll() is None:
                try:
                    self.request({"op": "shutdown"}, timeout=3)
                except (NativeError, TimeoutError, OSError, ValueError):
                    pass
                self.process.stdin.close()
                try:
                    self.process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    self.process.terminate()
                    try:
                        self.process.wait(timeout=2)
                    except subprocess.TimeoutExpired:
                        self.process.kill()
                        self.process.wait(timeout=2)
        finally:
            self._reader.join(timeout=2)
            self._stderr.join(timeout=2)
            for stream in [self.process.stdin, self.process.stdout, self.process.stderr]:
                stream.close()

    def __enter__(self):
        return self

    def __exit__(self, *args):
        self.close()


class LiveHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args, bridge, examples, **kwargs):
        self.bridge = bridge
        self.examples = examples
        super().__init__(*args, **kwargs)

    def _local(self, mutation=False):
        port = self.server.server_address[1]
        if self.headers.get("Host", "").lower() not in {f"127.0.0.1:{port}", f"localhost:{port}"}:
            self._json(403, {"error": "invalid local host"})
            return False
        if mutation and self.headers.get("Origin"):
            try:
                origin = urlsplit(self.headers["Origin"])
                valid = origin.scheme == "http" and origin.hostname in {"127.0.0.1", "localhost"} and origin.port == port
            except ValueError:
                valid = False
            if not valid:
                self._json(403, {"error": "cross-origin control is not permitted"})
                return False
        return True

    def _json(self, code, payload):
        body = json.dumps(payload, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", "application/json; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        try:
            self.wfile.write(body)
        except (BrokenPipeError, ConnectionResetError):
            pass  # A disconnected browser has no influence on the native owner.

    def do_GET(self):
        if not self._local():
            return
        if urlsplit(self.path).path == "/api/state":
            try:
                self._json(200, self.bridge.snapshot())
            except NativeError as failure:
                self._json(503, {"error": str(failure)})
        elif urlsplit(self.path).path == "/api/examples":
            try:
                self._json(200, self.examples.listing(self.bridge))
            except (OSError, ValueError, KeyError) as failure:
                self._json(503, {"error": str(failure)})
        elif urlsplit(self.path).path.startswith("/api/examples/"):
            try:
                identifier = urlsplit(self.path).path.removeprefix("/api/examples/")
                self._json(200, self.examples.model(identifier))
            except KeyError:
                self._json(404, {"error": "unknown example"})
            except (OSError, ValueError) as failure:
                self._json(503, {"error": str(failure)})
        elif urlsplit(self.path).path.startswith("/api/"):
            self._json(404, {"error": "unknown endpoint"})
        else:
            super().do_GET()

    def do_POST(self):
        if not self._local(mutation=True):
            return
        if urlsplit(self.path).path != "/api/command":
            self._json(404, {"error": "unknown endpoint"})
            return
        if self.headers.get("Content-Type", "").split(";")[0].strip().lower() != "application/json":
            self._json(415, {"error": "application/json required"})
            return
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 < size <= 2 * 1024 * 1024:
                self._json(413, {"error": "command size must be 1..2097152 bytes"})
                return
            self.connection.settimeout(10)
            command = json.loads(self.rfile.read(size).decode("utf-8"), object_pairs_hook=unique_object, parse_constant=invalid_constant)
            result = self.bridge.request(command)
            self._json(200 if result.get("ok") else 400, result)
        except (ValueError, UnicodeError) as failure:
            self._json(400, {"error": str(failure)})
        except TimeoutError as failure:
            self._json(504, {"error": str(failure)})
        except NativeError as failure:
            self._json(503, {"error": str(failure)})

    def log_message(self, *args):
        pass


def make_server(bridge, directory, port=8080):
    handler = partial(LiveHandler, directory=str(directory), bridge=bridge, examples=ExampleCatalog())
    return ThreadingHTTPServer(("127.0.0.1", port), handler)
