"""Loopback-only command bridge so a local agent can run Python inside this editor.

Started by init_unreal.py when the editor opens this project. It listens on 127.0.0.1 only, on a random
port, and every request must carry a random token that is written, with the port, to
Saved/AgentLogs/bridge.json (owner-readable only). Anything running as this user can read that file,
so treat the bridge as local code execution. Requests run on the editor's game thread.

Protocol: the client sends one line of JSON {"token": str, "code": str} and reads one JSON reply
{"success": bool, "output": str, "error": str}, then the connection closes.
"""
import contextlib
import hmac
import io
import json
import os
import queue
import secrets
import socket
import threading
import traceback

MAX_REQUEST_BYTES = 1_000_000
REPLY_TIMEOUT_SECONDS = 60

_keep_alive = {}


def _run_code(code):
    out = io.StringIO()
    ok = True
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        try:
            exec(compile(code, "<agent>", "exec"), {"__name__": "__agent__"})
        except BaseException:
            ok = False
            traceback.print_exc()
    return ok, out.getvalue()


def _reply(success, output="", error=""):
    return json.dumps({"success": success, "output": output, "error": error})


def handle(raw, token, run=_run_code):
    """Validate one request line and run its code. Returns the JSON reply string. Pure apart from `run`."""
    try:
        request = json.loads(raw)
        code, given = request["code"], request["token"]
        if not isinstance(code, str) or not isinstance(given, str):
            raise TypeError("code and token must be strings")
    except (ValueError, KeyError, TypeError):
        return _reply(False, error="bad request")
    if not hmac.compare_digest(given.encode(), token.encode()):
        return _reply(False, error="bad token")
    ok, output = run(code)
    return _reply(ok, output)


class _Pending:
    def __init__(self, raw):
        self.raw, self.reply, self.done = raw, None, threading.Event()


def _read_line(conn):
    data = b""
    while b"\n" not in data and len(data) <= MAX_REQUEST_BYTES:
        chunk = conn.recv(65536)
        if not chunk:
            break
        data += chunk
    return data.split(b"\n", 1)[0]


def _serve(server, pending_queue):
    while True:
        try:
            conn, _ = server.accept()
        except OSError:
            return
        threading.Thread(target=_client, args=(conn, pending_queue), daemon=True).start()


def _client(conn, pending_queue):
    with conn:
        conn.settimeout(10)
        try:
            raw = _read_line(conn)
            pending = _Pending(raw.decode("utf-8", errors="replace"))
            pending_queue.put(pending)
            if pending.done.wait(REPLY_TIMEOUT_SECONDS):
                conn.sendall(pending.reply.encode("utf-8"))
            else:
                conn.sendall(_reply(False, error="editor did not run the request in time").encode("utf-8"))
        except OSError:
            pass


def start():
    """Open the loopback server and hook the game-thread pump. Call once, from the editor."""
    import unreal

    token = secrets.token_hex(16)
    server = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("127.0.0.1", 0))
    server.listen(4)
    port = server.getsockname()[1]
    pending_queue = queue.Queue()

    def pump(_delta_seconds):
        while True:
            try:
                pending = pending_queue.get_nowait()
            except queue.Empty:
                return
            pending.reply = handle(pending.raw, token)
            pending.done.set()

    handle_ = unreal.register_slate_post_tick_callback(pump)
    threading.Thread(target=_serve, args=(server, pending_queue), daemon=True).start()

    directory = os.path.join(unreal.Paths.project_saved_dir(), "AgentLogs")
    os.makedirs(directory, exist_ok=True)
    path = os.path.join(directory, "bridge.json")
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        json.dump({"port": port, "token": token, "pid": os.getpid()}, f)
    _keep_alive.update(server=server, tick=handle_, path=path)
    unreal.log(f"agent_bridge: listening on 127.0.0.1:{port} (details in {path})")


def stop():
    server = _keep_alive.pop("server", None)
    if server:
        server.close()
    path = _keep_alive.pop("path", None)
    if path and os.path.exists(path):
        os.remove(path)
