"""Runs when the editor starts this project. Starts the loopback agent bridge, editor sessions only."""
import atexit
import unreal

try:
    _command_line = unreal.SystemLibrary.get_command_line()
except Exception:
    _command_line = ""

# Skip commandlets (-run=) and the standalone game launched from the editor binary (-game).
if "-run=" not in _command_line and " -game" not in _command_line:
    import agent_bridge
    agent_bridge.start()
    atexit.register(agent_bridge.stop)
