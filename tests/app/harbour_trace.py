"""Check the registered Saltvik replay stream, including events evicted from history."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path


def run(*args, fail=False, diagnostics=False):
    result = subprocess.run([sys.argv[1], "--no-audio", *args], capture_output=True, timeout=60)
    assert result.returncode == int(fail), (args, result.stderr)
    if fail:
        assert not result.stdout and result.stderr, args
    return result.stderr if diagnostics else result.stdout


world = ("--world", "lofoten")
trace = (*world, "--harbour-trace", "900")
data = run(*trace)
assert data == run(*trace)
config, *events, summary = map(json.loads, data.splitlines())
assert config == dict(type="config", world="lofoten", hz=120, seconds=900, end_tick=108000,
                      seed=2, ground=7, hold=3, landing=4, rack=4)
assert summary["type"] == "summary" and summary["tick"] == config["end_tick"]
assert summary["events"] == len(events) > 32 and summary["trips"] == 7
assert summary["decisions"] == sum(bool(e["options"]) for e in events)
assert summary["waits"] == sum(e["action"] == "wait" for e in events)
for action, total in summary["fish"].items():
    assert total == sum(e["quantity"] for e in events if e["action"] == action)
assert events[0]["tick"] == 9665 and events[0]["quantity"] == 3
assert events[-1]["after"] == summary["stock"]
for i, event in enumerate(events):
    assert event["type"] == "event" and event["id"] == i + 1
    if i:
        assert events[i - 1]["tick"] <= event["tick"] <= summary["tick"]
        assert events[i - 1]["after"] == event["before"]
    if event["options"]:
        best = max((o for o in event["options"] if o["reason"] == "eligible"),
                   key=lambda o: o["score"])
        assert all(best[k] == event[k] for k in ("action", "quantity"))

seed = run(*trace, "--harbour-seed", "1")
assert json.loads(seed.splitlines()[1])["quantity"] == 2
_, *tight, _ = map(json.loads, run(*trace, "--harbour-rack", "1").splitlines())
blocked = next(e for e in tight if e["action"] == "wait"
               and any(o["reason"] == "rack_full" for o in e["options"]))
collect = next(e for e in tight if e["action"] == "collect" and e["tick"] > blocked["tick"])
assert any(e["action"] == "carry" and e["tick"] > collect["tick"] for e in tight)

for bad in ("-1", "+1", "1.5", " 1", "86401", "", "2x"):
    run(*world, "--harbour-trace", bad, fail=True)
for args in (("--harbour-rack", "0"), ("--harbour-ground", "13"), ("--harbour-hold", "4"),
             ("--harbour-landing", "0"), ("--harbour-seed", "4294967296"), ("--demo",),
             ("--harbour-rack",), ("--harbour-trace", "100")):
    run(*trace, *args, fail=True)
run(*world, "--harbour-seed", "1", fail=True)
run("--harbour-trace", "1", fail=True)
run("--world", "other", "--harbour-trace", "1", fail=True)


# Read the actual view attached to a scripted CPU frame. A late start and a
# scripted drive together exercise the clock offset and the capped history.
def inspect(clock, time, *options):
    with tempfile.TemporaryDirectory() as folder:
        log = run(*world, "--harbour-inspect", "--clock", clock, "--time", time,
                  "--renderer", "cpu", "--screenshot", str(Path(folder) / "view.png"),
                  "--verbose", *options, diagnostics=True)
    prefix = b"Saltvik: "
    return [json.loads(line[len(prefix):]) for line in log.splitlines() if line.startswith(prefix)]


*recent, snapshot = inspect("14:59", "1", "--time-scale", "8")
assert recent == events[-32:]
assert snapshot == dict(type="snapshot", tick=summary["tick"], trips=summary["trips"],
                        dropped=len(events) - 32, stock=summary["stock"])

# Exact fractional service tick. The last event should be the blocked decision.
*recent, snapshot = inspect(str(blocked["tick"] / 120), "0", "--harbour-rack", "1")
assert recent == [e for e in tight if e["tick"] <= blocked["tick"]]
assert snapshot["tick"] == blocked["tick"] and snapshot["stock"] == blocked["after"]
first, snapshot = inspect("81", "0", "--harbour-seed", "1")
assert first == json.loads(seed.splitlines()[1])
assert snapshot["stock"] == first["after"]

run(*trace, "--harbour-inspect", fail=True)
run("--harbour-inspect", fail=True)
run("--world", "other", "--harbour-inspect", fail=True)
