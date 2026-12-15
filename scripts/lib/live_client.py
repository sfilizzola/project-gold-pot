#!/usr/bin/env python3
"""Talk to the Unreal Editor that has THIS project open, through Content/Python/agent_bridge.py (loopback only).

Usage:
  live_client.py status
  live_client.py exec (-c CODE | script.py)
  live_client.py dump
  live_client.py shot [out.png]
Exit codes: 0 ok, 1 command failed, 4 no editor for this project is reachable.
Never saves, closes or opens anything: it only runs what it is given.
"""
import glob
import json
import os
import shutil
import socket
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.realpath(os.path.join(HERE, "..", ".."))
LOG_DIR = os.path.join(PROJECT_DIR, "Saved", "AgentLogs")
BRIDGE_PATH = os.path.join(LOG_DIR, "bridge.json")
NO_EDITOR = 4
REPLY_TIMEOUT_SECONDS = 70


def _pid_alive(pid):
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def read_bridge(path=BRIDGE_PATH):
    """Return {"port", "token", "pid"} for a live editor of this project, or None (missing, malformed or stale)."""
    try:
        with open(path, encoding="utf-8") as f:
            info = json.load(f)
        port, token, pid = int(info["port"]), str(info["token"]), int(info["pid"])
    except (OSError, ValueError, KeyError, TypeError):
        return None
    return {"port": port, "token": token, "pid": pid} if _pid_alive(pid) else None


def no_editor():
    print("no editor reachable: open this project in Unreal Editor (the agent bridge starts with the editor).")
    return NO_EDITOR


def run_python(bridge, code):
    """Run Python in the editor. Returns (success, output). Raises ConnectionError if it cannot be reached."""
    try:
        with socket.create_connection(("127.0.0.1", bridge["port"]), timeout=5) as conn:
            conn.settimeout(REPLY_TIMEOUT_SECONDS)
            conn.sendall((json.dumps({"token": bridge["token"], "code": code}) + "\n").encode("utf-8"))
            data = b""
            while True:
                chunk = conn.recv(65536)
                if not chunk:
                    break
                data += chunk
    except (OSError, socket.timeout) as e:
        raise ConnectionError(str(e))
    reply = json.loads(data.decode("utf-8"))
    text = reply.get("output", "").rstrip()
    if reply.get("error"):
        text = (text + "\n" if text else "") + "bridge error: " + reply["error"]
    return bool(reply.get("success")), text


PLAY_WORLD_PY = """
import unreal
_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
_world = _sub.get_game_world() or _sub.get_editor_world()
"""


def newest_png_since(start, roots):
    best = None
    for root in roots:
        for path in glob.glob(os.path.join(root, "**", "*.png"), recursive=True):
            if os.path.getmtime(path) >= start and os.path.getsize(path) > 0:
                if best is None or os.path.getmtime(path) > os.path.getmtime(best):
                    best = path
    return best


def main(argv):
    if len(argv) < 2 or argv[1] not in ("status", "exec", "dump", "shot"):
        print(__doc__)
        return 2
    cmd, args = argv[1], argv[2:]
    bridge = read_bridge()
    if bridge is None:
        return no_editor()
    try:
        if cmd == "status":
            ok, out = run_python(bridge, "import unreal; print(unreal.SystemLibrary.get_engine_version())")
            print(f"editor reachable: pid={bridge['pid']} engine={out}" if ok else f"editor did not answer: {out}")
            return 0 if ok else 1
        if cmd == "exec":
            if args[:1] == ["-c"] and len(args) == 2:
                code = args[1]
            elif len(args) == 1 and os.path.isfile(args[0]):
                with open(args[0], encoding="utf-8") as f:
                    code = f.read()
            else:
                print("usage: exec (-c CODE | script.py)")
                return 2
            ok, out = run_python(bridge, code)
            print(out)
            return 0 if ok else 1
        if cmd == "dump":
            state = os.path.join(LOG_DIR, "state.json")
            if os.path.exists(state):
                os.remove(state)
            ok, out = run_python(bridge, PLAY_WORLD_PY + "unreal.SystemLibrary.execute_console_command(_world, 'Sandbox.Dump')")
            for _ in range(20):
                if os.path.exists(state) and os.path.getsize(state) > 0:
                    break
                time.sleep(0.25)
            if not os.path.exists(state):
                print("dump failed: Sandbox.Dump wrote no state (is a Play session running?)\n" + out)
                return 1
            with open(state, encoding="utf-8") as f:
                print(json.dumps(json.load(f), indent=2))
            return 0
        if cmd == "shot":
            out_path = args[0] if args else os.path.join(LOG_DIR, "live_shot.png")
            start = time.time()
            ok, out = run_python(bridge, PLAY_WORLD_PY + "unreal.SystemLibrary.execute_console_command(_world, 'HighResShot 1280x720')")
            found = None
            for _ in range(40):
                found = newest_png_since(start, [os.path.join(PROJECT_DIR, "Saved", "Screenshots")])
                if found:
                    break
                time.sleep(0.25)
            if not found:
                print("shot failed: no screenshot appeared\n" + out)
                return 1
            time.sleep(0.5)
            os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
            shutil.copy(found, out_path)
            print(f"saved {out_path}")
            return 0
    except ConnectionError:
        return no_editor()


if __name__ == "__main__":
    sys.exit(main(sys.argv))
