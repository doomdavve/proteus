"""Write a standalone Saltvik replay comparison for two runs of equal duration."""

import argparse
import json
from pathlib import Path


def require(condition):
    if not condition:
        raise ValueError("invalid or incomplete Saltvik trace")


def integer(value, low=0, high=2**32 - 1):
    return type(value) is int and low <= value <= high


def check_clock(row):
    hour, rest = divmod((row["tick"] + 54000) % 108000, 4500)
    light = (18 - hour) * 4500 - rest if 6 <= hour < 18 else 0
    require(row["local"] == f"{hour:02}:{rest * 60 // 4500:02}" and row["daylight_ticks"] == light)


def read_trace(path):
    with path.open(encoding="utf-8") as stream:
        config, *events, summary = map(json.loads, stream)
    require(config["type"] == "config" and config["world"] == "lofoten"
            and config["hz"] == 120 and integer(config["seed"])
            and integer(config["seconds"], 0, 86400)
            and config["end_tick"] == 120 * config["seconds"])
    for key in ("ground", "hold", "landing", "rack"):
        require(integer(config[key], 1, 3 if key == "hold" else 12))

    initial = dict(ground=config["ground"], hold=0, landing=0, carried=0,
                   drying=0, dry=0, renewed=0, collected=0)
    initial.update(near=config["ground"] // 2, far=(config["ground"] + 1) // 2)
    stock = initial
    slots = skipped = trips = 0
    active = "none"
    intent = None
    tick = 0
    totals = dict.fromkeys("haul land carry collect hang dry renew".split(), 0)
    for index, event in enumerate(events, 1):
        require(event["type"] == "event" and event["id"] == index
                and integer(event["tick"], tick, config["end_tick"])
                and event["actor"] in ("fisher", "dockworker", "nature")
                and event["before"] == stock and integer(event["quantity"]))
        tick, stock = event["tick"], event["after"]
        require(stock.keys() == initial.keys() and all(map(integer, stock.values())))
        require(stock["near"] + stock["far"] == stock["ground"]
                and stock["near"] <= initial["near"] and stock["far"] <= initial["far"])
        check_clock(event)
        action = event["action"]
        if action in totals:
            totals[action] += event["quantity"]
        else:
            require(event["quantity"] == 0 and stock == event["before"])
        options = event["options"]
        require(isinstance(options, list))
        for option in options:
            require(integer(option["quantity"]) and integer(option["score"])
                    and option["reason"] in ("eligible", "ground_empty", "hold_full",
                                             "hold_empty", "landing_full", "landing_empty",
                                             "rack_full", "none_dry", "resting", "too_late",
                                             "unload_first", "cast_limit"))
        actions = [o["action"] for o in options]
        if options:
            best = max((o for o in options if o["reason"] == "eligible"),
                       key=lambda o: o["score"])
            require(all(best[k] == event[k] for k in ("action", "quantity")))
        else:
            require(event["action"] in ("hang", "dry", "renew"))
        # Align the active intent with each individual event, including a same-tick handoff.
        if event["actor"] == "fisher":
            if actions == ["depart_far", "depart_near", "wait"]:
                require(active == "none" and tick == 5760 + slots * 14400 and slots < 120)
                slots += 1
                if action == "wait":
                    skipped += 1
                else:
                    active = action.split("_")[1]
                    intent = "trip"
            elif actions == ["return", "cast"]:
                require(active != "none")
                intent = action
            elif actions == ["haul", "wait"]:
                require(active != "none")
            else:
                require(actions == ["land", "wait"])
            require(event["ground"] == active)
            if actions[0] == "land" and active != "none":
                trips += 1
                active, intent = "none", None
        else:
            require(event["ground"] == "none"
                    and (not actions or (event["actor"] == "dockworker"
                                         and actions == ["carry", "collect", "wait"])))
        event["fishing"] = dict(slots=slots, skipped=skipped, trips=trips, ground=active,
                                intent=intent)
    check_clock(summary)
    status = intent or ("finished" if slots == 120 and not stock["hold"] else
                        "resting" if not summary["daylight_ticks"] else
                        "unload" if stock["hold"] else "moored")
    require(summary["type"] == "summary" and summary["tick"] == config["end_tick"]
            and summary["events"] == len(events) and summary["stock"] == stock
            and summary["slots"] == slots and summary["skipped"] == skipped
            and summary["trips"] == trips and summary["active_ground"] == active
            and summary["status"] == status and summary["fish"] == totals
            and summary["decisions"] == sum(bool(e["options"]) for e in events)
            and summary["waits"] == sum(e["action"] == "wait" for e in events))
    return dict(config=config, events=events, initial=initial, caught=totals["haul"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs=2, type=Path)
    parser.add_argument("-o", "--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        runs = [read_trace(path) for path in args.traces]
        if runs[0]["config"]["seconds"] != runs[1]["config"]["seconds"]:
            parser.error("traces must have the same duration")
        if args.output.exists() and any(args.output.samefile(p) for p in args.traces):
            parser.error("output would overwrite an input trace")
        template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
        data = json.dumps(runs, allow_nan=False, sort_keys=True, separators=(",", ":")).replace("<", r"\u003c")
        args.output.write_text(template.replace("/*RUNS*/", data), encoding="utf-8")
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
