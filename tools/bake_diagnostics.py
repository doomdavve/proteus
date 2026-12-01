"""Diagnostics of one archipelago bake: stage timings, atlas attempts, dressing retries.

Everything here is for people. It enters manifest.json["diagnostics"] and the failure record only,
never a header, scenery.bin, hash or any other input of the game. The clocks are injected so a
test needs no real time.
"""
from contextlib import contextmanager
import json
import time

VERSION = 1
STAGES = ('atlas', 'navigation', 'dressing', 'meshing', 'sites', 'voyages', 'pack')
TIMING_NOTE = ("wall_s is elapsed time and cpu_s this process's CPU time; children_cpu_s is the CPU "
               "time of worker processes (the voyage planner's forked pool) that finished during "
               "the stage, so cpu_s alone excludes workers. A stage that runs again (dressing "
               "retries) adds up; a nested stage's time is not also counted in its parent. pack "
               "ends before manifest.json is written.")


def children_cpu():
    """CPU seconds of reaped child processes (0 where the platform has no getrusage)."""
    try:
        import resource
        usage = resource.getrusage(resource.RUSAGE_CHILDREN)
        return usage.ru_utime + usage.ru_stime
    except (ImportError, OSError):
        return 0.0


class BakeFailure(Exception):
    """A bake that cannot produce a world; the message is the one-line reason."""


class Diagnostics:
    def __init__(self, seed, recipe, geography=False, clock=time.perf_counter,
                 cpu=time.process_time, children=children_cpu):
        self.seed, self.recipe, self.geography = seed, recipe, geography
        self.clock, self.cpu, self.children = clock, cpu, children
        self.times = {}                  # stage -> [wall, cpu, children, runs]
        self.stack = []                  # open stages, innermost last
        self.mark = None
        self.attempts = []
        self.rebuilds = []
        self.failed_stage = None
        self.drops = []

    def _now(self):
        return (self.clock(), self.cpu(), self.children())

    def _charge(self):
        """Attribute the time since the last mark to the innermost open stage."""
        now = self._now()
        if self.stack and self.mark:
            row = self.times[self.stack[-1]]
            for i in range(3):
                row[i] += now[i] - self.mark[i]
        self.mark = now

    @contextmanager
    def stage(self, name):
        self._charge()
        row = self.times.setdefault(name, [0.0, 0.0, 0.0, 0])
        row[3] += 1
        self.stack.append(name)
        try:
            yield
        except BaseException:
            if self.failed_stage is None:
                self.failed_stage = name
            raise
        finally:
            self._charge()
            self.stack.pop()

    def attempt(self, index, accepted, reasons):
        """One coast-atlas candidate and why it was rejected."""
        self.attempts.append({"candidate": index, "accepted": bool(accepted),
                              "reasons": list(reasons)})

    def rebuild(self, number, outcome, detail=None):
        """One dressing attempt; the last one before the world was written has outcome 'kept'."""
        row = {"attempt": number, "outcome": outcome}
        if detail:
            row["detail"] = detail
        self.rebuilds.append(row)

    def stages(self):
        out = {}
        for name in STAGES + tuple(n for n in self.times if n not in STAGES):
            if name in self.times:
                wall, cpu, kids, runs = self.times[name]
                out[name] = {"runs": runs, "wall_s": round(wall, 3), "cpu_s": round(cpu, 3),
                             "children_cpu_s": round(kids, 3)}
        return out

    def block(self, dropped_sites=(), voyage_drops=(), result=None):
        """The versioned manifest block."""
        self._charge()
        return {"version": VERSION, "seed": self.seed, "recipe": self.recipe,
                "geography_only": self.geography,
                "atlas_attempts": self.attempts,
                "stages": self.stages(), "timing_note": TIMING_NOTE,
                "dressing_attempts": self.rebuilds,
                "dropped_sites": list(dropped_sites),
                "voyage_drops": list(voyage_drops),
                "result": result or {"status": "ok"}}

    def failure_record(self, reason):
        """What the bake leaves when it fails instead of a bake directory."""
        self._charge()
        return {"version": VERSION, "status": "failed", "seed": self.seed, "recipe": self.recipe,
                "geography_only": self.geography,
                "stage": self.failed_stage or (self.stack[-1] if self.stack else None),
                "reason": reason, "atlas_attempts": self.attempts,
                "dressing_attempts": self.rebuilds, "stages": self.stages(),
                "timing_note": TIMING_NOTE}


def one_line(text):
    return ' '.join(str(text).split())


def failure_message(record):
    """The single line the tool exits with."""
    return one_line(f"bake failed: seed {record['seed']}, stage {record['stage'] or 'start'}: "
                    f"{record['reason']} (see the failure record)")


def write_failure(path, record):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(record, indent=2) + '\n', newline='\n')
