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
assert summary["events"] == len(events) > 32
assert (summary["slots"], summary["trips"], summary["skipped"]) == (8, 3, 4)
assert summary["status"] == "trip" and summary["active_ground"] == "near"
assert summary["local"] == "12:00" and summary["daylight_ticks"] == 27000
assert summary["decisions"] == sum(bool(e["options"]) for e in events)
assert summary["waits"] == sum(e["action"] == "wait" for e in events)
for action, total in summary["fish"].items():
    assert total == sum(e["quantity"] for e in events if e["action"] == action)
slots = [e for e in events if e["options"] and e["options"][0]["action"] == "depart_far"]
assert [e["action"] for e in slots] == ["depart_far", "depart_near"] + ["wait"] * 4 + [
    "depart_far", "depart_near"]
assert slots[0]["tick"] == 5760 and [o["score"] for o in slots[0]["options"]] == [13, 12, 1]
assert slots[1]["ground"] == "near" and slots[1]["options"][0]["reason"] == "too_late"
assert all(o["reason"] == "resting" for e in slots[2:6] for o in e["options"][:2])
assert events[1]["tick"] == events[2]["tick"] == 9665 and events[1]["quantity"] == 3
assert events[2]["action"] == "return" and events[2]["options"][1]["reason"] == "hold_full"
late = next(e for e in events if e["action"] == "return" and e["ground"] == "near")
assert late["options"][1]["reason"] == "too_late" and late["daylight_ticks"] == 4590
assert events[-1]["after"] == summary["stock"]
for i, event in enumerate(events):
    assert event["type"] == "event" and event["id"] == i + 1
    stock = event["after"]
    assert stock["near"] + stock["far"] == stock["ground"]
    if i:
        assert events[i - 1]["tick"] <= event["tick"] <= summary["tick"]
        assert events[i - 1]["after"] == event["before"]
    if event["options"]:
        best = max((o for o in event["options"] if o["reason"] == "eligible"),
                   key=lambda o: o["score"])
        assert all(best[k] == event[k] for k in ("action", "quantity"))

seed = run(*trace, "--harbour-seed", "1")
_, *extra, seed_summary = map(json.loads, seed.splitlines())
assert extra[1]["quantity"] == 2 and extra[2]["action"] == "cast"
assert [o["score"] for o in extra[2]["options"]] == [2, 3]
assert extra[4]["tick"] == 10025 and extra[4]["options"][1]["reason"] == "cast_limit"
assert seed_summary["fish"]["haul"] == 8
rack = run(*trace, "--harbour-rack", "1")
_, *tight, tight_summary = map(json.loads, rack.splitlines())
assert tight_summary["skipped"] == 5 and tight_summary["status"] == "moored"
blocked = next(e for e in tight if e["action"] == "wait"
               and any(o["reason"] == "rack_full" for o in e["options"]))
collect = next(e for e in tight if e["action"] == "collect" and e["tick"] > blocked["tick"])
assert any(e["action"] == "carry" and e["tick"] > collect["tick"] for e in tight)

for bad in ("-1", "+1", "1.5", " 1", "86401", "", "2x"):
    run(*world, "--harbour-trace", bad, fail=True)
for args in (("--harbour-rack", "0"), ("--harbour-ground", "13"), ("--harbour-hold", "4"),
             ("--harbour-landing", "0"), ("--harbour-seed", "4294967296"), ("--demo",),
             ("--harbour-rack",), ("--harbour-trace", "100"), ("--clock", "225")):
    run(*trace, *args, fail=True)
run(*world, "--harbour-seed", "1", fail=True)
run("--harbour-trace", "1", fail=True)
run("--world", "other", "--harbour-trace", "1", fail=True)


# Read the actual view attached to a scripted CPU frame. A late start and a
# scripted drive together exercise the clock offset and the capped history.
def inspect(clock, time, *options, launch=world):
    with tempfile.TemporaryDirectory() as folder:
        log = run(*launch, "--harbour-inspect", "--clock", clock, "--time", time,
                  "--renderer", "cpu", "--screenshot", str(Path(folder) / "view.png"),
                  "--verbose", *options, diagnostics=True)
    prefix = b"Saltvik: "
    return [json.loads(line[len(prefix):]) for line in log.splitlines() if line.startswith(prefix)]


def check_view(stream, tick, status, ground="none", *options, launch=world):
    *recent, view = inspect(str(tick / 120), "0", *options, launch=launch)
    prefix = [e for e in stream if e["tick"] <= tick]
    assert recent == prefix[-32:] and view["tick"] == tick, (tick, view)
    assert view["stock"] == (prefix[-1]["after"] if prefix else stream[0]["before"])
    assert view["status"] == status and view["active_ground"] == ground, (tick, view)
    return view


*recent, snapshot = inspect("14:59", "1", "--time-scale", "8")
assert recent == events[-32:]
assert snapshot["type"] == "snapshot" and snapshot["dropped"] == len(events) - 32
for key in snapshot.keys() - {"type", "dropped"}:
    assert snapshot[key] == summary[key], key

check_view(events, 0, "moored")
check_view(events, 5760, "trip", "far", launch=("--title-start", "lofoten"))
check_view(events, 9665, "return", "far")
check_view(extra, 9665, "cast", "far", "--harbour-seed", "1")
check_view(extra, 10025, "return", "far", "--harbour-seed", "1")
check_view(tight, blocked["tick"], "trip", "near", "--harbour-rack", "1")
check_view(events, late["tick"], "return", "near")
check_view(events, 26946, "moored")
# The clock crosses both boundaries between decisions. A fixed sky changes neither.
dusk = check_view(events, 27000, "resting", "none", "--lighting-hour", "12")
assert dusk["local"] == "18:00" and dusk["daylight_ticks"] == 0 and dusk["skipped"] == 0
assert check_view(events, 34560, "resting")["skipped"] == 1
dawn = check_view(events, 81000, "moored", "none", "--lighting-hour", "23")
assert dawn["local"] == "06:00" and dawn["daylight_ticks"] == 54000 and dawn["skipped"] == 4
check_view(events, 92160, "trip", "far")
for second, phase, lit in [(225, "walk home", False), (249, "indoors", True),
                           (279, "indoors", False), (651, "walk back", False),
                           (675, "aboard", False)]:
    live = check_view(events, second * 120, "moored" if phase == "aboard" else "resting")
    replay = json.loads(run(*world, "--harbour-trace", str(second)).splitlines()[-1])
    for state in (live, replay):
        assert (state["routine"], state["window_lit"]) == (phase, lit)

run(*trace, "--harbour-inspect", fail=True)
run("--harbour-inspect", fail=True)
run("--world", "other", "--harbour-inspect", fail=True)


def compare(second, fail=False):
    script = Path(__file__).resolve().parents[2] / "tools" / "compare_harbour.py"
    with tempfile.TemporaryDirectory() as folder:
        first, other, output = (Path(folder) / name for name in ("a.jsonl", "b.jsonl", "out.html"))
        first.write_bytes(data)
        other.write_bytes(second)
        result = subprocess.run([sys.executable, script, first, other, "-o", output],
                                capture_output=True, timeout=30)
        if fail:
            assert result.returncode == 2 and not output.exists(), result.stderr
            return
        assert result.returncode == 0, result.stderr
        html = output.read_text(encoding="utf-8")
        return json.JSONDecoder().raw_decode(html.split("const runs = ", 1)[1])[0]


a, b = compare(seed)
assert a["events"][2]["fishing"]["intent"] == "return"
assert b["events"][2]["fishing"]["intent"] == "cast"
a, b = compare(rack)
assert [r["events"][-1]["fishing"]["skipped"] for r in (a, b)] == [4, 5]
compare(run(*world, "--harbour-trace", "225"), fail=True)
compare(data.rsplit(b"\n", 2)[0], fail=True)
for old, new in ((b'"ground":"far"', b'"ground":"near"'), (b'"skipped":4', b'"skipped":3'),
                 (b'"too_late"', b'"bogus"'), (b'"score":13', b'"score":1'),
                 (b'"daylight_ticks":21240', b'"daylight_ticks":0')):
    assert old in data
    compare(data.replace(old, new, 1), fail=True)
