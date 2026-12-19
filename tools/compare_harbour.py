"""Write a standalone Saltvik replay comparison for two runs with the same seed."""

import argparse
import json
from pathlib import Path


def require(condition):
    if not condition:
        raise ValueError("invalid or incomplete Saltvik trace")


def integer(value, low=0, high=2**32 - 1):
    return type(value) is int and low <= value <= high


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
    stock = initial
    tick = 0
    totals = dict.fromkeys("haul land carry collect hang dry renew".split(), 0)
    for index, event in enumerate(events, 1):
        require(event["type"] == "event" and event["id"] == index
                and integer(event["tick"], tick, config["end_tick"])
                and event["actor"] in ("fisher", "dockworker", "nature")
                and event["before"] == stock and integer(event["quantity"]))
        tick, stock = event["tick"], event["after"]
        require(stock.keys() == initial.keys() and all(map(integer, stock.values())))
        if event["action"] != "wait":
            totals[event["action"]] += event["quantity"]
        options = event["options"]
        require(isinstance(options, list))
        for option in options:
            require(option["action"] in ("haul", "land", "carry", "collect", "wait")
                    and integer(option["quantity"]) and integer(option["score"])
                    and option["reason"] in ("eligible", "ground_empty", "hold_full",
                                             "hold_empty", "landing_full", "landing_empty",
                                             "rack_full", "none_dry"))
        if options:
            best = max((o for o in options if o["reason"] == "eligible"),
                       key=lambda o: o["score"])
            require(all(best[k] == event[k] for k in ("action", "quantity")))
        else:
            require(event["action"] in ("hang", "dry", "renew"))
    require(summary["type"] == "summary" and summary["tick"] == config["end_tick"]
            and summary["events"] == len(events) and summary["stock"] == stock
            and summary["fish"] == totals)
    return dict(config=config, events=events, initial=initial, caught=totals["haul"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("traces", nargs=2, type=Path)
    parser.add_argument("-o", "--output", required=True, type=Path)
    args = parser.parse_args()
    try:
        runs = [read_trace(path) for path in args.traces]
        for key in ("seed", "seconds"):
            if runs[0]["config"][key] != runs[1]["config"][key]:
                parser.error(f"traces must have the same {key}")
        if args.output.exists() and any(args.output.samefile(p) for p in args.traces):
            parser.error("output would overwrite an input trace")
        template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
        data = json.dumps(runs, allow_nan=False, sort_keys=True, separators=(",", ":")).replace("<", r"\u003c")
        args.output.write_text(template.replace("/*RUNS*/", data), encoding="utf-8")
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
