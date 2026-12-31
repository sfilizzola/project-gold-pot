#!/usr/bin/env python3
"""Judge a two-player match from the logs of its processes (scripts/ue net).

Usage: check_net.py [--drop] <host.log> <guest.log> <kicked.log> <late.log> [<rejoin.log>]
The last two (before an optional rejoin log) are of joiners the host put out: one whose map differed, one who came during the match.
Prints NET PASS or NET FAIL: <reasons>, and the host's traffic to the guest. Exit 0 only on pass.
"""
import math
import os
import re
import sys
from datetime import datetime

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from filter_log import CRASH_RE  # noqa: E402

AVERAGE_LIMIT = 20 * 1024
WORST_LIMIT = 40 * 1024
# How far apart in time the two machines' lines about the same moment may be.
NEAR_SECONDS = 1.5
# A guest that walked by hand got at least this far, once the host had corrected it.
LED_CM = 300
# More than this and the two machines disagree about how fast the guest's figure goes.
CORRECTIONS_A_MINUTE = 10
# How far a figure may be from the way it went on the host between two of its lines: lag and smoothing.
APART_CM = 300

STAMP_RE = re.compile(r"^\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d):(\d{3})\]")
STATE_RE = re.compile(r"SANDBOX_NET match=(\d+) phase=(\w+) mine=(\d+) enemy=(\d+) map=(\d+) own=(\S+) theirs=(\S+)")
RATE_RE = re.compile(r"SANDBOX_NET outBps=(\d+)")
LED_RE = re.compile(r"SANDBOX_NET led=(\d+)")
PAUSED_RE = re.compile(r"SANDBOX_NET paused=([01])")
DROPPED_RE = re.compile(r"ignoring server correction")
CORRECTION_RE = re.compile(r"\*\*\* Client: Error for ")


def groups(text):
    """'0:1:20:1:50:-7' -> {0: (1, 20, 1, 50, -7)}: figures, health, of its own whether the other side sees it, and x and y."""
    out = {}
    for entry in text.split(","):
        if ":" in entry:
            index, *rest = (int(part) for part in entry.split(":"))
            out[index] = tuple(rest)
    return out


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        lines = f.read().splitlines()
    states, rates, corrections = [], [], 0
    for line in lines:
        state, rate = STATE_RE.search(line), RATE_RE.search(line)
        if rate and states and states[-1]["phase"] in ("Arranging", "Fighting"):
            rates.append(int(rate.group(1)))
        if CORRECTION_RE.search(line) and states and states[-1]["phase"] == "Fighting":
            corrections += 1
        stamp = STAMP_RE.match(line)
        if state and stamp:
            at = datetime.strptime(stamp.group(1), "%Y.%m.%d-%H.%M.%S").timestamp() + int(stamp.group(2)) / 1000
            states.append({"at": at, "match": int(state.group(1)), "phase": state.group(2), "enemy": int(state.group(4)), "map": state.group(5),
                           "own": groups(state.group(6)), "theirs": groups(state.group(7))})
    return lines, states, rates, corrections


def check_sight(host, guest):
    """What the guest has of the enemy against what the host says it may see."""
    problems = set()
    lost, found, match = set(), set(), 0
    for state in guest:
        if state["match"] != match:
            match, lost = state["match"], set()
        if state["phase"] != "Fighting":
            continue
        near = [h["own"] for h in host if h["match"] == state["match"] and abs(h["at"] - state["at"]) <= NEAR_SECONDS]
        for group, (_, health, *_) in state["theirs"].items():
            told = [own[group] for own in near if group in own]
            # Health only falls, and may do so more than once between two lines. Gone from the host's next: wiped.
            least = min((own[group][1] if group in own else 0 for own in near), default=0)
            if near and not any(own[2] for own in told):
                problems.add(f"the guest has enemy Group {group}, which is unseen")
            elif told and not least <= health <= max(own[1] for own in told):
                problems.add(f"the guest's enemy Group {group} has the wrong health")
            if group in lost:
                found.add(group)
        ever = {g for s in guest if s["match"] == state["match"] and s["at"] < state["at"] for g in s["theirs"]}
        standing = {g for own in near for g, facts in own.items() if facts[0] > 0}
        lost |= {g for g in ever if g not in state["theirs"] and g in standing}
    if not found:
        problems.add("the guest never lost sight of an enemy and found it again, so that is unproven")
    return sorted(problems)


def distance(p, a, b):
    """From point p to the line from a to b."""
    dx, dy = b[0] - a[0], b[1] - a[1]
    length = dx * dx + dy * dy
    t = max(0, min(1, ((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / length)) if length else 0
    return math.dist(p, (a[0] + t * dx, a[1] + t * dy))


def check_places(host, guest):
    """Where the guest has every Group against where the host has it. Prints the worst."""
    worst, where = 0, ""
    for state in guest:
        if state["phase"] != "Fighting":
            continue
        near = [h for h in host if h["phase"] == "Fighting" and h["match"] == state["match"] and abs(h["at"] - state["at"]) <= NEAR_SECONDS]
        for mine, theirs in (("own", "theirs"), ("theirs", "own")):
            for group, facts in state[mine].items():
                way = [h[theirs][group][-2:] for h in near if group in h[theirs]]
                if len(way) < 2:
                    continue
                apart = min(distance(facts[-2:], a, b) for a, b in zip(way, way[1:]))
                if apart > worst:
                    worst, where = apart, f"{mine} Group {group}"
    print(f"  farthest apart on the two machines: {worst:.0f} cm")
    return [f"the guest has {where} {worst:.0f} cm from where the host does"] if worst > APART_CM else []


def check_rematch(name, states):
    """After the first match one from the other ends, and then a new map is agreed on."""
    def end(match):
        """The side of the map this machine's Commander is arranged on."""
        return next((math.copysign(1, s["own"][0][-2]) for s in reversed(states)
                     if s["match"] == match and s["phase"] == "Arranging" and 0 in s["own"]), None)
    problems = []
    if not any(s["match"] == 2 and s["phase"] == "Fighting" for s in states):
        problems.append(f"{name} never fought the rematch")
    elif end(1) is None or end(1) == end(2):
        problems.append(f"{name} did not change ends for the rematch")
    if not any(s["match"] == 3 and s["phase"] == "Arranging" for s in states):
        problems.append(f"{name} never came to the match on a new map")
    return problems


def check_drop(host, back):
    """The host paused when the guest dropped, kept every figure, and resumed when the second guest came back."""
    problems = []
    last, before, resumed, after = None, None, False, None
    for line in host[0]:
        if m := STATE_RE.search(line):
            counts = (int(m.group(3)), int(m.group(4)))
            if resumed and after is None:
                after = counts
            last = counts
        elif p := PAUSED_RE.search(line):
            if p.group(1) == "1" and before is None:
                before = last
            elif p.group(1) == "0" and before is not None:
                resumed = True
    if before is None or not resumed:
        problems.append("the host did not pause and resume when the guest dropped")
    elif after is not None and after != before:
        problems.append(f"the host did not keep every figure while paused: before {before}, after {after}")
    if not any(s["match"] == 1 and s["phase"] == "Fighting" for s in back[1]):
        problems.append("the returning guest did not rejoin Match 1")
    if not any("SANDBOX_MATCH over" in line for line in back[0]):
        problems.append("the returning guest did not finish the match")
    return problems


def main(argv):
    args = argv[1:]
    drop = bool(args) and args[0] == "--drop"
    if drop:
        args = args[1:]
    if len(args) != (5 if drop else 4):
        print("usage: check_net.py [--drop] <host.log> <guest.log> <kicked.log> <late.log> [<rejoin.log>]", file=sys.stderr)
        return 2
    try:
        logs = [read(path) for path in args]
    except OSError as e:
        print(f"NET FAIL: cannot read a log: {e}")
        return 1
    host, first, kicked, late = logs[:4]
    back = logs[4] if drop else None
    guest = (first[0] + back[0], first[1] + back[1], first[2] + back[2], first[3] + back[3]) if drop else first
    problems = []
    if drop:
        problems += check_drop(host, back)
    for name, (lines, states, *_) in (("host", host), ("guest", guest)):
        if not any(s["phase"] == "Fighting" for s in states):
            problems.append(f"{name} never reached Fighting")
        if not any("SANDBOX_MATCH over" in line for line in lines):
            problems.append(f"{name} has no result")
    for name, (lines, *_) in (("host", host), ("guest", guest), ("kicked", kicked), ("late", late)):
        if any(CRASH_RE.search(line) for line in lines):
            problems.append(f"{name} has a crash")
    maps = [{s["map"] for s in states if s["phase"] in ("Arranging", "Fighting")} for _, states, *_ in (host, guest)]
    if maps[0] != maps[1] or len(maps[0]) != 1:
        problems.append(f"maps differ: host {sorted(maps[0])}, guest {sorted(maps[1])}")
    arranging = [s for s in guest[1] if s["phase"] == "Arranging"]
    if not arranging:
        problems.append("guest was never seen arranging")
    if any(s["enemy"] for s in arranging):
        problems.append("guest has enemy figures while arranging")
    problems += check_rematch("host", host[1]) + check_rematch("guest", guest[1])
    problems += check_sight(host[1], guest[1])
    problems += check_places(host[1], guest[1])
    if any(DROPPED_RE.search(line) for line in guest[0]):
        problems.append("the guest dropped the host's corrections")
    for what in ("order", "place"):
        if not any(f"SANDBOX_NET refused {what}=reverted" in line for line in guest[0]):
            problems.append(f"a refused {what} was not reverted on the guest")
    if not any(int(led.group(1)) >= LED_CM for led in map(LED_RE.search, guest[0]) if led):
        problems.append("the guest did not lead its figure anywhere")
    if not any("SANDBOX_NET told: Your map differs" in line for line in kicked[0]):
        problems.append("a kicked guest was not told why")
    if not any("SANDBOX_NET told: The host is already in a match" in line for line in late[0]):
        problems.append("a joiner turned away was not told why")

    fought = [[s["at"] for s in guest[1] if s["phase"] == "Fighting" and s["match"] == match] for match in (1, 2)]
    seconds = sum(at[-1] - at[0] for at in fought if at)
    if seconds:
        a_minute = guest[3] * 60 / seconds
        print(f"  the guest's own figure: {a_minute:.1f} corrections a minute")
        if a_minute > CORRECTIONS_A_MINUTE:
            problems.append(f"the guest's figure is pulled back {a_minute:.0f} times a minute")

    rates = host[2]
    if rates:
        average, worst = sum(rates) / len(rates), max(rates)
        print(f"  host to guest, bytes/s over {len(rates)} s: average {average:.0f}, worst {worst}")
        if average > AVERAGE_LIMIT:
            problems.append(f"average {average:.0f} bytes/s is over {AVERAGE_LIMIT}")
        if worst > WORST_LIMIT:
            problems.append(f"worst second {worst} bytes is over {WORST_LIMIT}")
    else:
        problems.append("no traffic was measured")
    for problem in problems:
        print(f"  {problem}")
    print("NET PASS" if not problems else f"NET FAIL: {len(problems)} problems")
    return 0 if not problems else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv))
