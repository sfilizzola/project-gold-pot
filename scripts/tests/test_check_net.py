import contextlib
import io
import os
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "lib"))

from check_net import main  # noqa: E402


def line(second, text):
    return f"[2026.12.29-10.00.{second:02d}:000][  1]LogTemp: Display: SANDBOX_NET {text}"


# The host's Group 1 is seen from second 5 to 6 and again from 14.
def seen(second):
    return int(5 <= second <= 6 or second >= 14)


def rematch(own, map_sum=77):
    """The second match from the other end, and the third being arranged."""
    return [line(s, f"match={match} phase={phase} mine=1 enemy=0 map={map_sum} own=0:1:20:0:{x}:0 theirs=-")
            for s, match, phase, x in ((30, 2, "Arranging", -own), (31, 2, "Fighting", -own), (40, 3, "Arranging", -own))]


def host(bps=9000, map_sum=77):
    out = []
    for s in range(1, 20):
        phase = "Arranging" if s < 4 else "Fighting"
        out.append(line(s, f"match=1 phase={phase} mine=9 enemy=9 map={map_sum} own=0:1:20:0:{1000 if s < 4 else 0}:0,1:4:12:{seen(s)}:{100 * s}:0 theirs=0:1:20:-500:0"))
        out.append(line(s, f"outBps={bps}"))
    out.append("[2026.12.29-10.00.21:000][  1]LogTemp: Display: SANDBOX_MATCH over: victory")
    return out + rematch(1000, map_sum)


def guest(map_sum=77, arranged_enemies=0, shows=seen, health=12, x=0):
    out = []
    for s in range(1, 20):
        phase = "Arranging" if s < 4 else "Fighting"
        enemy = arranged_enemies if s < 4 else 4 * shows(s)
        theirs = f"1:4:{health}:{100 * s + x}:0" if s >= 4 and shows(s) else "-"
        out.append(line(s, f"match=1 phase={phase} mine=9 enemy={enemy} map={map_sum} own=0:1:20:0:{-1000 if s < 4 else -500}:0 theirs={theirs}"))
    out.append(line(19, "refused order=reverted"))
    out.append(line(19, "refused place=reverted"))
    out.append(line(19, "led=812"))
    out.append("[2026.12.29-10.00.21:000][  1]LogTemp: Display: SANDBOX_MATCH over: defeat")
    return out + rematch(-1000, map_sum)


TOLD = [line(1, "told: The host is already in a match.")]
KICKED = [line(1, "told: Your map differs from the host's.")]


def run(*logs):
    with tempfile.TemporaryDirectory() as folder:
        paths = []
        for i, lines in enumerate(logs):
            paths.append(os.path.join(folder, f"{i}.log"))
            with open(paths[-1], "w", encoding="utf-8") as f:
                f.write("\n".join(lines))
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            code = main(["check_net.py", *paths])
        return code, out.getvalue()


class CheckNetTests(unittest.TestCase):
    def fails(self, reason, *logs):
        code, out = run(*logs)
        self.assertEqual(code, 1, out)
        self.assertIn(reason, out)

    def test_a_whole_match_passes_and_says_the_traffic(self):
        code, out = run(host(), guest(), KICKED, TOLD)
        self.assertEqual(code, 0, out)
        self.assertIn("NET PASS", out)
        self.assertIn("average 9000", out)

    def test_guest_never_fights(self):
        self.fails("guest never reached Fighting", host(), [l for l in guest() if "Fighting" not in l], KICKED, TOLD)

    def test_maps_differ(self):
        self.fails("maps differ", host(), guest(map_sum=78), KICKED, TOLD)

    def test_an_enemy_while_arranging(self):
        self.fails("while arranging", host(), guest(arranged_enemies=1), KICKED, TOLD)

    def test_no_result(self):
        self.fails("host has no result", [l for l in host() if "over" not in l], guest(), KICKED, TOLD)

    def test_a_crash(self):
        self.fails("crash", host(), guest() + ["Fatal error: boom"], KICKED, TOLD)

    def test_traffic(self):
        self.fails("average", host(bps=20481), guest(), KICKED, TOLD)
        self.fails("worst", host()[:-1] + [line(20, "match=1 phase=Fighting mine=9 enemy=9 map=77 own=- theirs=-"), line(20, "outBps=40961")] + host()[-1:],
                   guest(), KICKED, TOLD)
        self.fails("no traffic", [l for l in host() if "outBps" not in l], guest(), KICKED, TOLD)

    def test_an_unseen_enemy_on_the_guest(self):
        self.fails("unseen", host(), guest(shows=lambda s: 1), KICKED, TOLD)

    def test_nobody_was_lost_and_found(self):
        self.fails("never lost sight", host(), guest(shows=lambda s: int(s in (5, 6))), KICKED, TOLD)

    def test_it_comes_back_with_the_wrong_health(self):
        self.fails("health", host(), guest(health=11), KICKED, TOLD)

    def test_health_between_two_lines_of_the_host(self):
        falling = [l.replace("1:4:12:", f"1:4:{40 - 2 * i // 2}:") for i, l in enumerate(host())]
        told = [int(l.split("1:4:")[1].split(":")[0]) for l in falling if "1:4:" in l]
        between = [l.replace("theirs=1:4:12:", f"theirs=1:4:{told[min(i, len(told) - 1)] + 1}:") for i, l in enumerate(guest())]
        code, out = run(falling, between, KICKED, TOLD)
        self.assertEqual(code, 0, out)

    def test_a_refusal_that_stands(self):
        self.fails("refused order", host(), [l for l in guest() if "order=" not in l], KICKED, TOLD)

    def test_the_guest_cannot_walk(self):
        self.fails("lead its figure", host(), [l.replace("led=812", "led=20") for l in guest()], KICKED, TOLD)

    def test_corrections_are_counted_while_fighting(self):
        def corrected(second, times):
            return [f"[2026.12.29-10.00.{second:02d}:500][  1]LogNetPlayerMovement: Warning: *** Client: Error for Figure_1 at Time=1.000 is 9.000"] * times
        logs = guest()
        # One before the fight does not count; two in its 15 s are 8 a minute.
        code, out = run(host(), logs[:2] + corrected(2, 1) + logs[2:12] + corrected(12, 2) + logs[12:], KICKED, TOLD)
        self.assertEqual(code, 0, out)
        self.assertIn("8.0 corrections a minute", out)
        self.fails("pulled back", host(), logs[:12] + corrected(12, 5) + logs[12:], KICKED, TOLD)

    def test_a_group_is_elsewhere_on_the_guest(self):
        code, out = run(host(), guest(x=250), KICKED, TOLD)
        self.assertEqual(code, 0, out)
        self.fails("from where the host does", host(), guest(x=1000), KICKED, TOLD)

    def test_corrections_that_are_dropped(self):
        dropped = "[2026.12.29-10.00.12:500][  1]LogNetPlayerMovement: Warning: ClientAdjustPosition_Implementation could not resolve the new relative movement base actor, ignoring server correction!"
        self.fails("dropped", host(), guest()[:12] + [dropped] + guest()[12:], KICKED, TOLD)

    def test_the_rematch(self):
        self.fails("guest never fought the rematch", host(), [l for l in guest() if "match=2 phase=Fighting" not in l], KICKED, TOLD)
        self.fails("host did not change ends", host()[:-3] + rematch(-1000), guest(), KICKED, TOLD)
        self.fails("host never came to the match on a new map", host()[:-1], guest(), KICKED, TOLD)

    def test_a_guest_put_out_is_told_why(self):
        self.fails("kicked", host(), guest(), [], TOLD)
        self.fails("turned away", host(), guest(), KICKED, [])

    def test_drop_and_rejoin(self):
        h = host()
        h = h[:6] + [line(6, "paused=1"), line(8, "paused=0")] + h[6:]
        g = guest()
        first, back = g[:6], g[6:]
        with tempfile.TemporaryDirectory() as folder:
            paths = []
            for i, lines in enumerate((h, first, KICKED, TOLD, back)):
                paths.append(os.path.join(folder, f"{i}.log"))
                with open(paths[-1], "w", encoding="utf-8") as f:
                    f.write("\n".join(lines))
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = main(["check_net.py", "--drop", *paths])
            self.assertEqual(code, 0, out.getvalue())
            self.assertIn("NET PASS", out.getvalue())

    def test_drop_requires_pause_resume_and_kept_figures(self):
        h_no_pause = host()
        g = guest()
        first, back = g[:6], g[6:]
        with tempfile.TemporaryDirectory() as folder:
            paths = []
            for i, lines in enumerate((h_no_pause, first, KICKED, TOLD, back)):
                paths.append(os.path.join(folder, f"{i}.log"))
                with open(paths[-1], "w", encoding="utf-8") as f:
                    f.write("\n".join(lines))
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = main(["check_net.py", "--drop", *paths])
            self.assertEqual(code, 1, out.getvalue())
            self.assertIn("pause", out.getvalue())

        # Host lost a figure while paused.
        h_lost = host()
        h_lost = h_lost[:6] + [line(6, "paused=1"), line(8, "paused=0")] + [h_lost[6].replace("enemy=9", "enemy=8")] + h_lost[7:]
        with tempfile.TemporaryDirectory() as folder:
            paths = []
            for i, lines in enumerate((h_lost, first, KICKED, TOLD, back)):
                paths.append(os.path.join(folder, f"{i}.log"))
                with open(paths[-1], "w", encoding="utf-8") as f:
                    f.write("\n".join(lines))
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                code = main(["check_net.py", "--drop", *paths])
            self.assertEqual(code, 1, out.getvalue())
            self.assertIn("figure", out.getvalue())


if __name__ == "__main__":
    unittest.main()
