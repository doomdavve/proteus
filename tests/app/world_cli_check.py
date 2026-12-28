#!/usr/bin/env python3
"""G5i: wake_velocity --world and --world-pack from the command line and --title-start, in a copy of
the game beside its own assets directory, and (--title) the title's repeated launches. Every run uses
the CPU renderer and needs no display."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

REGISTRY = """# The fixtures of tests/tools/world_pack_fixtures.py.
a | KIRKVIK | worlds/a.pack | THE FIRST
b | BATVIK | worlds/b.pack | THE SECOND
late | LATE | worlds/tiny.pack | REFUSED BY THE CORE
gone | GONE | worlds/none.pack | MISSING
outer | OUTER | worlds/a.pack | A BUILT-IN PLACE
"""


def worlds(directory, fixtures, registry=REGISTRY):
    (directory / "worlds").mkdir(parents=True)
    for name in ("a", "b", "tiny"):
        shutil.copy2(fixtures / f"{name}.pack", directory / "worlds")
    if registry is not None:
        (directory / "worlds/worlds.txt").write_text(registry)


class Game:
    def __init__(self, directory, game, registry=REGISTRY, fixtures=None):
        self.directory = directory
        directory.mkdir()
        self.game = directory / game.name
        # The player's own data stays out of it; MADE is where each platform looks below home.
        self.home = directory / "home"
        self.environment = {**os.environ, **dict.fromkeys(
            ("HOME", "XDG_DATA_HOME", "LOCALAPPDATA"), str(self.home))}
        shutil.copy2(game, self.game)
        worlds(directory / "assets", fixtures, registry)
        for entry in (game.parent / "assets").iterdir():
            if entry.name != "worlds":
                (directory / "assets" / entry.name).symlink_to(entry)

    def run(self, *arguments, code=0, find=(), without=()):
        result = subprocess.run([self.game, "--no-audio", *map(str, arguments)], timeout=60,
                                cwd=self.directory, capture_output=True, text=True,
                                env=self.environment)
        text = result.stdout + result.stderr
        assert result.returncode == code, (arguments, result.returncode, text)
        for part in find:
            assert part in text, (arguments, part, text)
        for part in without:
            assert part not in text, (arguments, part, text)
        return text

    def shot(self, *arguments, name="shot.png", time="0.25", **expected):
        self.run(*arguments, "--renderer", "cpu", "--time", time, "--screenshot", name, **expected)
        return (self.directory / name).read_bytes()


def command_line(game):
    identity = "Generated world a: seed 24, recipe"
    first = game.shot("--world", "a", find=(identity, "Local session: generation 1"),
                      without=("Plugin ", "Skerry"))
    pack = game.directory / "assets/worlds/a.pack"
    assert game.shot("--world-pack", pack, find=("Generated world pack: seed 24",)) == first
    assert game.shot("--title-start", "a", "--lighting-hour", "12") != b""
    assert game.shot("--world", "b", find=("Generated world b: seed 25",)) != first
    # Named starts, in both, matched ignoring case; the fixture's is FAR.
    far = game.shot("--world", "a", "--start", "FAR")
    assert far != first and game.shot("--world-pack", pack, "--start", "far") == far
    assert game.shot("--world", "a", "--start", "90,40,-85.9437") is not None
    game.run("--world", "a", "--start", "nowhere", code=1, find=('No start named "nowhere" in a.',))
    game.shot("--world", "a", "--clock", "600", time="1")
    game.shot("--world", "a", "--waves", "--skin", "explorer", "--demo-idle")
    # Reported at start, and not offered; the other worlds are.
    game.run("--world", "gone", code=1, find=("World gone is not offered: file: missing",))
    game.run("--world", "late", code=1, find=("LATE: life: routes",))
    game.run("--world", "outer", code=1, find=("line 6 is a built-in place", "No world called"))
    game.run("--world", "nowhere", code=1, find=('No world called "nowhere".',))
    game.run("--title-start", "gone", code=1, find=("unknown place gone",))
    game.run("--title-start", "late", code=1, find=("LATE: life: routes",))
    game.run("--world-pack", "none.pack", code=1, find=("WORLD PACK: file: missing",))
    game.run("--world-pack", game.directory, code=1, find=("file: ",))
    game.run("--world-pack", game.directory / "assets/worlds/worlds.txt", code=1,
             find=("WORLD PACK: format: ",))
    game.run("--world", "a", "--world-pack", pack, code=1, find=("cannot take --world-pack",))
    game.run("--terrain-patch", "missing", code=1, find=("requires --world or --world-pack",))
    game.run("--world", "a", "--terrain-patch", "missing", code=1, find=("terrain_patch",),
             without=("Generated world",))
    game.run("--terrain-patch", "missing", "--world-pack", pack, "--host", "free",
             code=1, find=("cannot host or join",), without=("Loading",))
    for option in ("--world", "--world-pack", "--terrain-patch"):
        game.run(option, code=1, find=("Usage:",))
    game.run("--world", "a", "--time", "901", "--screenshot", "x.png", code=1)
    game.run("--serve", "--world", "a", code=2, without=("Generated",))


def made_worlds(game):
    """WB7: worlds in the player's folder, which each platform keeps at its own place below home."""
    for data in ("Library/Application Support/Proteus", "proteus", "Proteus"):
        folder = game.home / data / "worlds"
        folder.mkdir(parents=True, exist_ok=True)
        shutil.copy2(game.directory / "assets/worlds/a.pack", folder / "stora-vik.pack")
        (folder / "broken.pack").write_bytes(b"?")
    made = game.shot("--world", "made/stora-vik",
                     find=("Generated world made/stora-vik: seed 24",))
    assert made == game.shot("--world", "a")
    game.shot("--title-start", "made/stora-vik", find=("Generated world made/stora-vik",))
    game.run("--world", "made/broken", code=1, find=("BROKEN: file: size",))
    game.run("--world", "made/../a", code=1, find=("No world called",))
    game.run("--title-start", "made/gone", code=1, find=("unknown place made/gone",))


def refusals(game):
    for option, value in (("--world", "a"), ("--world-pack", "assets/worlds/a.pack")):
        for modes, text in (
                (("--location", "archipelago"), "cannot be combined with --location"),
                (("--location", "outer"), "cannot be combined with --location"),
                (("--host", "free"), "cannot host or join"), (("--host", "race"), "cannot host"),
                (("--connect", "127.0.0.1:24680"), "cannot host or join"),
                (("--port", "24680"), "cannot host or join"),
                (("--course",), "no course, replay or ghost"),
                (("--replay", "x.run"), "no course, replay or ghost"),
                (("--ghost", "x.run"), "no course, replay or ghost"),
                (("--save-run", "x.run"), "records no runs"),
                (("--data-dir", "x"), "records no runs"),
                (("--plugin", "x"), "runs no plugin"), (("--plugin-bridge", "x"), "runs no plugin"),
                (("--package", "proteus.archipelago-free"), "no bundled package"),
                (("--package", "proteus.outer-work"), "no bundled package"),
                (("--save", "x.sav"), "no working harbour"), (("--new",), "no working harbour"),
                (("--save-now",), "no working harbour")):
            for arguments in ((option, value, *modes), (*modes, option, value)):
                game.run(*arguments, code=1, find=(text,), without=("Loading", "Generated"))
        game.run(option, value, "--name", "x", code=1, find=("--name and --token require",))


def without_registry(game):
    for registry in (None, "", "# none\n", "x" * 9000):
        path = game.directory / "assets/worlds/worlds.txt"
        path.unlink(missing_ok=True)
        if registry is not None:
            path.write_text(registry)
        found = ("is too long",) if registry and len(registry) > 100 else ()
        game.shot("--title-start", "basin", find=(*found, "Plugin proteus.basin-free"))
        game.run("--world", "a", code=1, find=('No world called "a".',))
        game.shot("--world-pack", "assets/worlds/a.pack")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--fixtures", type=Path, required=True)
    parser.add_argument("--title", type=Path, help="validate_wake_world_title, run instead")
    args = parser.parse_args()
    fixtures, game = args.fixtures.resolve(), args.game.resolve()
    with tempfile.TemporaryDirectory(prefix="wake-worlds-") as temporary:
        directory = Path(temporary)
        if args.title:
            worlds(directory / "worlds", fixtures)
            subprocess.run([args.title.resolve(), directory / "worlds"], check=True, timeout=200)
        else:
            first = Game(directory / "first", game, fixtures=fixtures)
            command_line(first)
            made_worlds(first)
            refusals(Game(directory / "second", game, fixtures=fixtures))
            without_registry(Game(directory / "third", game, fixtures=fixtures))
            # The registry ID alone cannot enable Saltvik tools.
            wrong = Game(directory / "wrong", game, "lofoten | LOFOTEN | worlds/a.pack | OTHER\n",
                         fixtures)
            wrong.run("--world", "lofoten", "--harbour-trace", "900", code=1,
                      find=("requires a compatible Saltvik service",), without=('"type":"config"',))
            wrong.run("--world", "lofoten", "--harbour-inspect", code=1,
                      find=("requires a compatible Saltvik service",))
    print("world_cli=ok")


if __name__ == "__main__":
    main()
