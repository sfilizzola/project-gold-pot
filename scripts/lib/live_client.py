#!/usr/bin/env python3
"""Talk to the Unreal Editor that has THIS project open, through the engine's Python remote execution.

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
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT_DIR = os.path.realpath(os.path.join(HERE, "..", ".."))
LOG_DIR = os.path.join(PROJECT_DIR, "Saved", "AgentLogs")
ENGINE_ROOT = os.environ.get("ENGINE_ROOT", "/Users/Shared/Epic Games/UE_5.9")
REMOTE_EXEC_DIR = os.path.join(ENGINE_ROOT, "Engine", "Plugins", "Experimental", "PythonScriptPlugin", "Content", "Python")
DISCOVERY_SECONDS = 6
NO_EDITOR = 4


def find_node(nodes, project_root):
    """Return the node whose project_root is this project, or None. Other editors are ignored."""
    want = os.path.realpath(project_root)
    for node in nodes:
        root = node.get("project_root")
        if root and os.path.realpath(root) == want:
            return node
    return None


def connect():
    """Return (RemoteExecution, node) with an open command connection, or exit 4."""
    sys.path.insert(0, REMOTE_EXEC_DIR)
    import remote_execution as rx  # shipped with the engine
    session = rx.RemoteExecution()
    session.start()
    node, deadline = None, time.time() + DISCOVERY_SECONDS
    while time.time() < deadline and node is None:
        time.sleep(0.5)
        node = find_node(session.remote_nodes, PROJECT_DIR)
    if node is None:
        session.stop()
        print("no editor reachable: open this project in Unreal Editor (Python remote execution must be enabled).")
        sys.exit(NO_EDITOR)
    session.open_command_connection(node["node_id"])
    return session, node


def run_python(session, code):
    """Run a Python script in the editor. Returns (success, printed output)."""
    result = session.run_command(code, unattended=True)
    lines = [entry.get("output", "") for entry in result.get("output", [])]
    return bool(result.get("success")), "".join(lines).rstrip()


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
    session, node = connect()
    try:
        if cmd == "status":
            print(f"editor reachable: project={node.get('project_name')} user={node.get('user')} machine={node.get('machine')}")
            return 0
        if cmd == "exec":
            if args[:1] == ["-c"] and len(args) == 2:
                code = args[1]
            elif len(args) == 1 and os.path.isfile(args[0]):
                with open(args[0], encoding="utf-8") as f:
                    code = f.read()
            else:
                print("usage: exec (-c CODE | script.py)")
                return 2
            ok, out = run_python(session, code)
            print(out)
            return 0 if ok else 1
        if cmd == "dump":
            state = os.path.join(LOG_DIR, "state.json")
            if os.path.exists(state):
                os.remove(state)
            ok, out = run_python(session, PLAY_WORLD_PY + "unreal.SystemLibrary.execute_console_command(_world, 'Sandbox.Dump')")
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
            ok, out = run_python(session, PLAY_WORLD_PY + "unreal.SystemLibrary.execute_console_command(_world, 'HighResShot 1280x720')")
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
    finally:
        session.stop()


if __name__ == "__main__":
    sys.exit(main(sys.argv))
