# Automated app releases

The [multiplayer plan](MULTIPLAYER_PLAN.md) proposes native multiplayer before browser support;
release packages link ENet for `wake_velocity --connect` and the title's MULTIPLAYER entry
(2026-10-23/24) and include `enet-LICENSE.txt`. From 2026-10-24 both also carried `boat_server`
for LAN rooms; since 2026-10-25 the game serves rooms itself (`wake_velocity --serve`, the
title's HOST A ROOM, Windows `host.bat`), so packages carry one game executable. Since P4.7
they also carry the plugin authoring tools' `boat_plugin_worker` helper. M6 will add protocol/content
identity, native cross-platform checks and a separate Linux headless-server distribution to
release documentation.

Native packages include the required SunVox runtime and complete `sunvox-license/` notices.
Normal CMake
configuration supplies the pinned SDK; see [music setup](MUSIC.md#sunvox-build-dependency).

Every release includes upgrading the [Winterfell room](MULTIPLAYER_HOSTING.md). The `wake_velocity` role in `../davve-srv/ansible` owns
this required step: pin the published version, commit/push, then run the ordinary Ansible
wrapper.
There is still no downloadable Linux server distribution.

The earlier `v0.0.17-server-directory` UI backport is historical. v0.0.18 includes the directory,
STUN defaults and protocol-v6 weapons; its release/Pages publication and server cutover have
completed. Tag publication does not automatically upgrade the room. Complete each release with the
[routine deployment workflow](MULTIPLAYER_HOSTING.md#routine-deployments-davve-srv). The public
directory reports the deployed server's compatibility to Pages and Winterfell clients.

The **Release Wake Velocity** workflow builds and tests the Apple Silicon Mac app
and Windows x64 packages and the web package for the same version tag, then attaches the ZIPs and their
SHA-256 files to a GitHub Release. Downloads from Releases do not require navigating
Actions artifacts and are not subject to their 30-day retention policy.

**Releases carry the browser client again** (since v0.0.34). The web ZIP is a third asset, built by `web.yml`.
`pages.yml` puts it on GitHub Pages, except for tags with a prerelease suffix, and the `wake_velocity` role in
`davve-srv` publishes the same ZIP on Winterfell. The SDL3 game has not been opened on a real Windows or Linux desktop.

## Publish a version

### Release command

Use Python 3.11+ from a clean, separate source worktree at the reviewed `origin/main`
commit. A detached source worktree is supported. Prepare a separate `davve-srv` worktree
on a branch tracking `origin/main`; fetch the hosting baseline first. Keep its existing
controller vault file in place and pass its path rather than copying it.

For the next version (replace the tag and paths as appropriate), check prerequisites first:

```sh
python3 tools/cut_release.py v0.0.27 \
  --hosting-repo /path/to/clean-davve-srv-worktree \
  --vault-password-file /path/to/davve-srv/ansible/.vault_pass.txt \
  --check
```

Repeat the command without `--check` to release. The command checks clean repositories,
source/tag identity, hosting baseline ancestry, the vault file, required tools
and noninteractive SSH/sudo access before publishing anything. `--check` fetches Git
refs and checks access, but creates no tag, output directory or hosting change. Required tools:
Git, GitHub CLI authenticated for this repository, CMake, CTest, curl, SSH and Ansible.
`--ssh-host` selects the Winterfell
SSH alias. The vault path can also come from `ANSIBLE_VAULT_PASSWORD_FILE`, falling back to
`ansible/.vault_pass.txt` in the hosting worktree. Vault contents are never printed.

A full run:

1. Configures the source worktree's `build/` as Debug with GPU tests off, builds all targets
   (including the matching native bot), and runs `ctest --preset full` (not the `worldgen` lane).
2. Creates/pushes the immutable tag, waits for native publication, downloads the three
   ZIPs and verifies SHA-256, ZIP integrity and embedded version/commit.
3. Commits and pushes the hosting version pin, then fast-forwards its private remote baseline
   (`main` by default, configurable with `--hosting-branch`) before running the ordinary
   Winterfell role. Only pin changes may be ahead of that baseline; unrelated hosting work
   must be merged first. Concurrent pushes fail without force or automatic rebasing.
4. Verifies room/relay health, deployed source commit, directory protocol/physics, the hosted page's version and native joining with a consistent final state and
   zero decode errors.

Logs, checksums and `verification.json` go under
`build/releases/<tag>/` by default (`--output` overrides this). Evidence records the current
stage and failure or success, so a failed retry does not leave an earlier success record.
`--timeout` bounds publication waiting (default one hour); build, deployment and client
checks also have failure deadlines. The default output directory is ignored by Git; custom
output should also be ignored or outside the source worktree.

After a failure, inspect the stage log, resolve the issue and rerun the same command from the
same source commit/tag. Retries accept an existing tag even after `origin/main` advances,
but refuse to move a tag or deploy an unmerged source commit. An unpushed hosting pin commit
from a failed push can be retried; unrelated unpushed commits are rejected. After a concurrent
hosting baseline update, reconcile that worktree explicitly before retrying. Publication
reruns remain governed by the immutable-tag rules below.

For an already deployed release, add `--verify-only`: it rebuilds/tests the selected source,
downloads/checks the existing release and verifies the live services, without pushing
tags, changing pins or running Ansible. The source worktree must still match that tag.
This command does not merge Proteus PRs, update narrative documentation, run mobile-device
emulation, or replace human package/input/audio review. After success, update this guide,
the hosting guide and `davve-srv/docs/wake-velocity.md` with evidence and remaining limits.

Reusable-command hardening, 2026-10-28: detached source worktrees and retries after main
advances are supported; local build/full CPU tests, hosting baseline promotion, controller
preflight, verification-only mode and per-tag stage logs/evidence are implemented. Debug
configure/build and all 234 enabled CPU CTests passed on Apple Silicon/macOS, with GPU off
and 13 retired cases disabled. The expanded offline release guards passed 17 tests, including
real temporary Git history checks and virtual-clock workflow polling; the final focused
CTest rerun passed. Changed documentation file links and whitespace were checked. This
hardening has not published another release or redeployed Winterfell.
[PR #40](https://github.com/doomdavve/proteus/pull/40) passed macOS, Windows and Linux CI.
The merged `bb8e7c8` command passed live `v0.0.22 --check` using the existing controller,
Playwright environment, vault file and noninteractive SSH/sudo setup. No v0.0.22 tag or
release output directory was created, and the hosting worktree remained clean.
At that preflight check, v0.0.21 was deployed and live qualification of the revised
command remained next. Subsequent publication/deployment evidence is recorded in
[current status](#status-and-verification); physical-device, human package/input/audio
and wider network review remain separate.

Preparation evidence, 2026-10-28: v0.0.21 collects the merged mobile browser controls and adaptive
viewport work since v0.0.20. Release orchestration and offline archive/pin guards implemented;
Debug build and all 233 enabled CPU CTests passed (13 retired cases disabled, GPU tests off).
The CPU river capture was inspected. Publication and hosted cutover subsequently completed
as recorded below. The macOS CI build directory is now ignored so generated build output
does not falsely mark packaged source as modified.

### Tag or UI publication

After the release workflow changes are committed and pushed, create and push a
version tag on the commit you want to ship. For example, using a new version:

```sh
git tag -a v0.1.0 -m "Wake Velocity v0.1.0"
git push origin v0.1.0
```

Creating the tag in GitHub's **Releases → Draft a new release** page pushes it too, and so starts the same builds.
Publishing a release for a tag that exists starts nothing.

The version-tag path creates a draft after the platform and web jobs succeed, uploads all
six assets, then publishes it. A tag containing a hyphen, such as `v0.1.0-rc.1`,
creates a prerelease. Titles and notes are generated by GitHub for new releases;
existing release titles, notes, and prerelease status are preserved. If you publish
through the UI, that release is visible while its assets build.

If a build fails, fix it and release a new version. If an upload or publication
fails, rerun the failed jobs from the release workflow's Actions page. Reruns reuse
the existing release and replace assets with the same names. A new release remains
in draft if its uploads fail. Do not move an already published version tag.

### When GitHub has no Mac runner

The job then ends with "not acquired by Runner of type hosted". Rerun the failed jobs later, or build here:

1. In a clean worktree at the tag, run the steps of `macos-boat.yml`, including all tests and the check of the
   extracted app. Keep the computer on power and awake.
2. Download the Windows and web packages from the run, zip the Windows one as `release.yml` does, and check all three
   with `verify_archive` in `tools/cut_release.py`.
3. `bash tools/publish_release.sh TAG DIRECTORY`, then `gh workflow run pages.yml -f tag=TAG`.
4. Deploy and verify as below. `cut_release.py TAG` refuses, because it wants a successful release run;
   `--verify-only` works. Do not rerun the failed run afterwards: it would replace the published packages.

## Required Winterfell cutover

After native publication succeeds:

1. In `../davve-srv`, set `wake_velocity_version` in
   `ansible/host_vars/winterfell/main.yml` to the newly published tag, then commit and push.
2. From that repository run `scripts/ansible-run.sh --limit winterfell --tags wake_velocity`.
   This builds the authority before switching the room and nginx;
   players briefly disconnect during the room restart.
3. Verify the running release, active room and relay, public directory
   protocol/physics, and a matching native join. Record results and limits in this
   document, the [hosting guide](MULTIPLAYER_HOSTING.md) and `davve-srv/docs/wake-velocity.md`.

A release remains incomplete until the hosted cutover is verified or its blocker is reported.
Use the [routine role](MULTIPLAYER_HOSTING.md#routine-deployments-davve-srv), not the legacy
standalone playbook.

## Downloads and trust

| Asset | Contents |
| --- | --- |
| `wake_velocity-<version>-macos-arm64.zip` | Ad-hoc signed `Wake Velocity.app`; Apple Silicon, macOS 13+. `Contents/MacOS` also holds `boat_plugin_worker`; `Contents/Resources/authoring` holds the [plugin authoring tools](PLUGIN_API.md#packaged-authoring-tools-p47) |
| `wake_velocity-<version>-windows-x64.zip` | Portable folder containing `launch.bat`, `wake_velocity.exe`, `boat_plugin_worker.exe`, assets and the `authoring` tools |
| Matching `.zip.sha256` files | SHA-256 checksums for both archives |

Both packages copy the [registered worlds](PROCEDURAL_WORLD.md#world-registry) with
`tools/world_registry.py`, which stops the packaging when a registered pack is missing or refused,
or the build was configured with `PROTEUS_ARCHIPELAGO_BAKE_DIR`.

Here `<version>` is the full release tag, including its `v` prefix (for example,
`wake_velocity-v0.1.0-windows-x64.zip` or `wake_velocity-v0.1.0-rc.1-macos-arm64.zip`).
The Windows ZIP contains a folder with the same versioned stem. The Mac app is
`Wake Velocity.app`, with `Contents/MacOS/wake_velocity` as its executable.
Both packages record the full version in `build.txt`; the Mac bundle version uses
the numeric part of a semantic version tag. Branch/manual builds use `dev-<full-commit-sha>`
for their Actions artifact names and packages. Local Mac packaging defaults to `dev`.
Since 2026-10-25 the CMake target, source files and developer commands also use
`wake_velocity` (formerly `boat_study`), so the packaged and built executable names match.

See [Mac first-launch instructions](MACOS_BUILD.md#download-and-open) and
[Windows controls and startup](WINDOWS_BUILD.md#download-and-test). The Mac app
retains the preferred river launch settings and still may require **Open Anyway**.
Release hosting does not add Apple notarization or Windows publisher signing.

Normal branch pushes and manually dispatched platform builds continue to upload
Actions artifacts without publishing a release. The release workflow reuses those
same platform workflows at the tagged commit; it does not duplicate their build
recipes. Only its publication job receives `contents: write`, using GitHub's
provided token. No personal access token or additional secret is needed.

## v0.0.24 wire and content changes

The Rooms package moves the wire to **protocol v9 / physics 9**. Rooms run from a validated
package definition sent as data: the course, match and combat rules, and the optional authored
scene. Hello's content digest now covers engine and map content only; harbour contacts travel in
the definition since PD3. Clients and the room must upgrade together. The hosted room's command
line is unchanged (`--mode deathmatch --location river`) and now reports
`proteus.deathmatch` as its package.

The Cutover package finishes that move for v9. Every native and browser solo session, every room
and the server now start from a validated package; the compiled-content switch (`--no-plugins`)
and the compiled voyage, course, race course and rule selection are gone. The shipped values live
only in `proteus_boat_fixtures`, which validators and review tools link and production targets do
not. Existing time-trial bests keep their `course-{calm|waves}-physicsN.run` names because the
standard digest is pinned. The room-follow-up checks add moving authored-craft and resync contact;
browser room checks now refuse software rendering, run every join through one local-room helper
and map the hosted hostname away. Protocol and physics remain v9 / 9, so Cutover needed no further wire bump.

## Status and verification

### v0.0.34 — 2026-12-24

Current release: **[v0.0.34](https://github.com/doomdavve/proteus/releases/tag/v0.0.34)**, at
`cea774432d69e26f8f180e3f2f34ac9c71e3b2c3` (the merge of PR #266): the SDL3 game without raylib, and the
[browser client](BROWSER_CLIENT_PLAN.md) again. Protocol 18 / physics 9. The Winterfell room runs it.

**The Mac package was built on the user's M1 Max** (macOS 26.7.3, Xcode 26.6), because GitHub had no Mac runner in nine
attempts. It went through the steps of `macos-boat.yml`. All 695 tests passed, four of them in a second run: in the first
they timed out, while the battery ran out and the computer hibernated. The Windows and web packages are GitHub's. The three
were published by hand; downloads, deployment, directory, page version and native join were verified with the
functions of `cut_release.py`. `play_hosted.cjs` joined the room from `https://wake.davve.net/` in Chromium 156,
WebKit 27.2 and Firefox 157: about 255 snapshots in 8 s, no decode errors, 20 ms, connected directly without the relay.

GitHub Pages got v0.0.34 the same day through `pages.yml`, and passed the same run.

Limits: on an iPhone the page stays at LOADING ([BC6](BROWSER_CLIENT_PLAN.md#bc6-phones--begun-2026-12-24)).
The Mac package has run only on that Mac. The page's `build.txt` says "Uncommitted changes: True" because the build
kept Emscripten inside the checkout; the source was the tag's (fixed after the release). Not tested: a join through the
relay, a browser on another network, human play in the hosted room.

### v0.0.33 — 2026-11-30

Earlier release: **[v0.0.33](https://github.com/doomdavve/proteus/releases/tag/v0.0.33)** is
published at `6284fc652d8f92f3c322004006bce7cb66518a15` (the merge of PR #240). It collects the work
merged since v0.0.31, including the Living Archipelago generator (G0–G4, #237), the citizen ladder and
touch title, and adaptive-music plugin planning (#239). Compatibility is protocol 17 / physics 9. The
Winterfell room runs it (hosting pin `d567da7`, on `davve-srv` `origin/main`).

On Apple Silicon/macOS, **632 CPU CTests** passed through `tools/cut_release.py` (Debug, GPU tests off).
The GitHub release workflow qualified and packaged both platforms; the two ZIPs and their SHA-256 files
were downloaded and verified. The hosted and GitHub Pages browser checks passed, the directory reports
Winterfell at protocol 17 / physics 9, and the matching native bot joined `wake.davve.net:24680` with
zero decode errors (`control: commands=600 … resets=0 decode_errors=0`). Room and relay report active on
the tagged commit. Not performed: human package/input/audio review, physical devices, a relay join from
outside the LAN, a long soak. Evidence:
`/private/tmp/proteus-release-v0.0.32/build/releases/v0.0.33/` (the directory name is the worktree's).

**v0.0.32 is an orphan tag and was never published.** Its release workflow
([run](https://github.com/doomdavve/proteus/actions/runs/46379639956)) failed qualification on
macOS and Windows, so no release, Pages build or deployment exists for it and Winterfell stayed on
v0.0.31. The qualification lane runs the full suite and had not run since v0.0.31, because routine PR/main CI runs
only the `ci` label. Three problems had built up unseen: `tools/plugin_author.py` assumed `./build/`
(qualification builds in `build-mac`/`build-win`; it now honours `PROTEUS_BIN_DIR`), the POSIX-only `./wv`
workspace tests and a path-separator assertion ran on Windows, and the 128-berth scene structs (about
96 KB each) overflowed MSVC's 1 MB stack in the net validators and the game (now 8 MB on MSVC). PR #240 fixed
these and added a nightly run of both native qualification lanes (see
[the testing guide](TESTING.md#routine-ci-budget)). Both lanes passed on the branch by manual dispatch
before the merge.

Known limit: the qualification lane is slow. On macOS the full suite runs serially (`ctest` without
`--parallel`): v0.0.32's 632 tests took 944 s, and the macOS job took about 1061 s against 430–530 s for
v0.0.26–v0.0.31. The v0.0.33 release took about 36 minutes end to end, longer than the 14–25 minutes of
earlier releases. Whether all that CPU time is needed is an open investigation; use
`tools/test_timing.py` for per-test timings.

### v0.0.31 — 2026-11-14

Earlier release: **[v0.0.31](https://github.com/doomdavve/proteus/releases/tag/v0.0.31)** is
published at `f8c3fbf9a34864cfa1f76014e1b7a49157964073` (the merge of PR #200). It sets glibc's malloc
arena limit before the lockdown (`mallopt(M_ARENA_MAX, 8)`), so a later browser join no longer makes glibc
read the CPU count after the seccomp filter is installed. Compatibility remains protocol 14 / physics 9.
The Winterfell room runs it with `--lockdown kill` (hosting pin `1869475`).

On Apple Silicon/macOS, **560 CPU CTests** passed through `tools/cut_release.py`. The hosted and
GitHub Pages browser checks passed in Chrome and the matching native bot joined with zero decode errors;
room and relay report active on the tagged commit. Under `log` the deploy produced no seccomp records, and
`kill` was switched on afterwards (see the
[hardening plan](SERVER_HARDENING_PLAN.md#h5-switch-over-to-kill-v0031)). Not performed: human
input/audio, Windows execution, physical devices, the Release-build `--fortify` check, a relay join from
outside the LAN, a long soak. Evidence: `/private/tmp/proteus-release-v0.0.28/build/releases/v0.0.31/`.

### v0.0.30 — 2026-11-14

Earlier release: **[v0.0.30](https://github.com/doomdavve/proteus/releases/tag/v0.0.30)** is
published at `43666cb4637c3c730849321f5f6a575ec3d28394` (the merge of PR #199). It adds the glibc
warm-up before the lockdown (`warm_libc`: timezone, address-sort configuration, name-service probe).
Compatibility remains protocol 14 / physics 9. The Winterfell room runs it with `--lockdown log` and a
credential-file ICE server (hosting pin `c9302eb`).

On Apple Silicon/macOS, **560 CPU CTests** passed through `tools/cut_release.py`. The hosted and
GitHub Pages browser checks passed in Chrome and the matching native bot joined with zero decode errors;
room and relay report active on the tagged commit. The `log`-mode soak was **not clean**: the second
browser join after an empty room logged two `openat` calls from glibc's malloc arena sizing, fixed after
this release (see the
[hardening plan](SERVER_HARDENING_PLAN.md#second-soak-finding-the-malloc-arena-limit)). Not performed:
human input/audio, Windows execution, physical devices, the Release-build `--fortify` check, a relay join
from outside the LAN. Evidence: `/private/tmp/proteus-release-v0.0.28/build/releases/v0.0.30/`.

### v0.0.29 — 2026-11-14

Earlier release: **[v0.0.29](https://github.com/doomdavve/proteus/releases/tag/v0.0.29)** is
published at `6ca3954ff327e986a8a183a1157177932e7d2f95` (the merge of PR #198). It adds the SDP
offer filter: the server passes only numeric IP candidates from a client's offer to the WebRTC
library, so a client can no longer cause name lookups. Compatibility remains protocol 14 / physics 9.
The Winterfell room runs it with `--lockdown log`.

On Apple Silicon/macOS, Debug configure/build and **560 CPU CTests** passed through
`tools/cut_release.py` (`ctest --preset full`, GPU tests off). Both native archives passed SHA-256
(macOS `affe2ff6...`, Windows `4bedcc00...`), ZIP and version/commit checks. The first deployment
attempt succeeded. The hosted and GitHub Pages browser checks passed in Chrome and the matching
native bot joined with zero decode errors. Room and relay report active on the tagged commit;
hosting pin `a603dcd` is on the private baseline. Not performed: human input/audio, Windows
execution, physical devices, the Release-build `--fortify` check of the deployed binary. Evidence:
`/private/tmp/proteus-release-v0.0.28/build/releases/v0.0.29/` (the worktree was reused for the
second release).

### v0.0.28 — 2026-11-14

Earlier release: **[v0.0.28](https://github.com/doomdavve/proteus/releases/tag/v0.0.28)** is
published at `a0ba228cdf85316e0b8b6c4a112d4be9961cb87e` (the merge of PR #196). It collects the
server hardening work (H1-H5: connection limits, mitigation build flags, fuzz and sanitizer lanes,
and the opt-in `--lockdown` mode) and the wake-field retirement since v0.0.27. Compatibility
remains protocol 14 / physics 9. **`--lockdown` ships off**; the Winterfell unit does not pass it.

On Apple Silicon/macOS, Debug configure/build and **558 CPU CTests** passed (`ctest --preset full`,
GPU tests off) through `tools/cut_release.py`. Both native archives were downloaded and passed
SHA-256 (macOS `591a5613...`, Windows `5144bb7e...`), ZIP and version/commit checks. Release
deployment ran on the first attempt (no retries). The hosted and GitHub Pages
browser checks (`check_web_server_directory.py`, Chrome) passed, and the matching native
`boat_bot --predict` joined `wake.davve.net:24680` for five seconds with zero decode errors.
Hosting pin `e8b5ebe` is pushed to the private baseline; room and relay report active on the tagged
commit.

Not performed: human input/audio, local Windows execution, physical-device acceptance, Firefox/Safari,
and the Release-build `check_binary_hardening.py --fortify` check on the Winterfell binary
(still owed from H2). Whether the WebRTC build links under the new flags is shown only by the
deployment succeeding, not by a dedicated check. Evidence:
`/private/tmp/proteus-release-v0.0.28/build/releases/v0.0.28/` (`verification.json`, stage logs).

### v0.0.27 — 2026-11-11

Current release: **[v0.0.27](https://github.com/doomdavve/proteus/releases/tag/v0.0.27)**
is published at `47b203dbaf037c175831a952107b332d73911840`. Both the
[native release](https://github.com/doomdavve/proteus/actions/runs/43070117941) and
[Pages](https://github.com/doomdavve/proteus/actions/runs/43070117762) workflows passed;
the macOS job initially waited for a hosted runner. This collects the cloud deck/drift,
architecture and module layout, data-driven voyage and authoring changes since v0.0.26.
Compatibility remains protocol 14 / physics 9.

On Apple Silicon/macOS, Debug configure/build and all **537 enabled CPU CTests** passed
(`ctest --preset full`, GPU tests off; 13 retired wake-field cases disabled), including
full repeats during release retries. The initial build reported raylib's bundled stb_vorbis
warning. CPU basin/outer and GPU outer captures were inspected, and a 240-frame windowed
outer GPU demo completed. Both native downloads passed SHA-256, ZIP integrity and embedded
version/commit checks. The downloaded Mac app reports `Uncommitted changes: False`, passes
strict signature verification and completed a 240-frame outer GPU demo outside the repository;
its GPU capture was inspected. Human input/audio, local Windows execution, physical-device
acceptance and three-engine browser qualification were not performed for this release.

Winterfell publication and required hosted cutover are complete through hosting pin `928147b`
and deployment fixes `80dcec3` / `ae09189`. Attempt 1 found the hosting role's obsolete header
paths; attempt 2 exposed the module split's missing C++ runtime at the native WebRTC link.
The role now detects old/new header layouts and explicitly links `stdc++` for native builds.
Ansible syntax-check passed for both changes. Attempt 3 passed with `ok=45 changed=8
unreachable=0 failed=0 skipped=1`; a further full deployment repeat was not run. The immutable
source/tag was unchanged. Both services run the exact tagged source; both live browser clients
passed named joining/driving in Chrome/SwiftShader, and the matching native bot finished
consistent with zero decode errors/resyncs. See [hosting evidence](MULTIPLAYER_HOSTING.md#status-and-verification--2026-11-11).

Evidence: `/private/tmp/proteus-release-v0.0.27/build/releases/v0.0.27/`, including
`verification.json`, package checks, captures, stage logs and preserved attempt-1/attempt-2
logs/evidence; orchestration log `/private/tmp/proteus-release-v0.0.27.log`.
Next: fix optional WebRTC CMake language enablement before app subdirectories and qualify
that build in CI; continue human input/audio, hardware-browser and wider network review.

### v0.0.26 — 2026-11-09

Current release: **[v0.0.26](https://github.com/doomdavve/proteus/releases/tag/v0.0.26)**
is published at `ab01d92daeb8d31470bd1ebbba0fd11ecda1aa06`. It collects full-day lighting,
the working-harbour sandbox and P5 multiplayer plugin work since v0.0.25. Clients and rooms
must upgrade together to **protocol 14 / physics 9**.

The [native release](https://github.com/doomdavve/proteus/actions/runs/42660770443) passed on
attempt 2: the first macOS job never acquired a hosted runner and GitHub cancelled it after
capacity warnings. Retrying the failed job kept the source/tag unchanged and retained the
successful Windows job. [Pages](https://github.com/doomdavve/proteus/actions/runs/42660769793)
and [three-browser plugin qualification](https://github.com/doomdavve/proteus/actions/runs/42660840316)
(Chromium, Firefox and WebKit) passed on their first attempts. This successful qualification
does not establish that the earlier browser timing sensitivity is resolved.

The tagged source passed Debug configure/build and all **472 enabled CPU CTests** on Apple
Silicon/macOS (`ctest --preset full`, GPU tests off, 13 retired cases disabled), including the
release-command retry. The build retains raylib's bundled stb_vorbis warning. Basin and nighttime
outer CPU captures were inspected; a 240-frame windowed outer GPU demo completed. Both downloaded
archives passed SHA-256, ZIP integrity and embedded version/commit checks. The Mac app reports
`Uncommitted changes: False`, passes strict signature verification and completed a 240-frame
outer GPU demo outside the repository; its GPU frame was inspected. The first package launch
could not find a monitor; retrying with the display kept awake passed. No GPU CTest matrix,
Windows package execution, human input/audio or physical-device acceptance was performed.

Hosting pin `b61e289` is committed/pushed to the private baseline. The routine role completed
with `ok=44 changed=9 unreachable=0 failed=0`; no full deployment repeat was run. Room and relay
are active on the exact tag, both browser sites report v0.0.26 and directory compatibility is
protocol 14 / physics 9. Both sites passed named joining/driving without page errors using
Chrome/SwiftShader and follow-up Metal runs. The inspected software captures show `STALE`;
the Metal frames do not, though Pages shows `WAKES REPAIRING`. Continuous freshness/repair
behavior and the software delay's cause were not measured. The native bot shared a two-player
room, received 150 snapshots, repaired eight mismatches and finished consistent with zero decode
errors and zero resyncs (`received_ratio=0.987`, RTT 4.05 ms, 56.1 m travelled).
[Hosting verification](MULTIPLAYER_HOSTING.md#status-and-verification--2026-11-09) owns deployment
limits.

Evidence: `/private/tmp/proteus-release-v0.0.26/build/releases/v0.0.26/`, including
`verification.json`, build/test/deployment logs, native/package checks, `hosted/`, `pages/`,
`hosted-metal/` and `pages-metal/`. The first publication attempt is preserved in
`release-attempt-1.log` and `verification-attempt-1.json`; current orchestration log:
`/private/tmp/proteus-release-v0.0.26.log`. The temporary Metal checker is
`/private/tmp/proteus-v0.0.26-directory-metal.py`.
Next: human package/input/audio and physical-device play, wider network/long-session checks,
and continued browser timing/freshness review. Publication and required hosted cutover are complete.

### v0.0.25 — 2026-11-04

Earlier release: **[v0.0.25](https://github.com/doomdavve/proteus/releases/tag/v0.0.25)**
is published at `f6152ba3eb655772dc2fcea1de177bb8c79b86be`. The
[native release](https://github.com/doomdavve/proteus/actions/runs/41867615283) and
[Pages](https://github.com/doomdavve/proteus/actions/runs/41867615336) workflows passed after
GitHub's Actions/Pages incident delayed scheduling and completion updates.

This release includes the graphics/water improvements, optional high resolution/HDR, fixed
sunset/dusk review presets, expanded marina structures and boat appearance, live-console
improvements, the browser landing page and canvas touch controls. The `river` location is retired;
clients and rooms must upgrade together to **protocol 12 / physics 9**, with Winterfell on `outer`.
Sunset/dusk remain review options; daytime and low resolution stay the defaults.

The tagged source passed Debug configure/build and all **366 enabled CPU CTests** on Apple
Silicon/macOS (`ctest --preset full`, GPU tests off, 13 retired wake-field cases disabled).
Before the six-file documentation-only preparation merge, all **34 enabled GPU-labeled checks**
passed (two retired GPU cases disabled). CPU basin/outer and authored-marina frames, GPU outer
HIGH RES/HDR, dusk and authored-marina frames were inspected; a 240-frame windowed outer GPU demo
completed. Both native downloads passed SHA-256, ZIP integrity and embedded version/commit
checks. The downloaded Mac app reports `Uncommitted changes: False`, passes strict signature
verification and completed a 240-frame outer GPU demo from outside the repository; its frame was
inspected. The build retains raylib's bundled stb_vorbis warning. Windows package execution,
human input/audio and physical-device acceptance of the released build were not performed.

Hosting preparation `9209fcd` and version pin `09a8cf2` are pushed to the private baseline.
The first deployment stalled fetching Lua for the hosted browser after its native build passed.
The download was terminated and its evidence retained; the browser cache was seeded from the
native build's archive after checking the pinned SHA-256, then the same immutable release command
was retried. No source or tag was changed. The retry completed with `ok=44 changed=7 unreachable=0
failed=0`; a further full repeat was not run. Room and relay are active on the exact tagged source.
Both browser sites report v0.0.25 and passed named joining/driving without page errors in
Chrome/SwiftShader and hardware Metal follow-up checks. The native
bot shared a two-player room, received 114 snapshots, repaired seven mismatches and finished
consistent with zero decode errors and zero resyncs (`received_ratio=0.893`, RTT 5.19 ms).
[Hosting verification](MULTIPLAYER_HOSTING.md#status-and-verification--2026-11-04) owns the
measurements and capture limitations.

Both [preparation qualification](https://github.com/doomdavve/proteus/actions/runs/41864476555)
at `8f4f496` (the same product code) and
[exact-tag qualification](https://github.com/doomdavve/proteus/actions/runs/41867789408) passed
Firefox and WebKit but failed Chromium. The first Chromium run logged an objective migration
deadline, then timed out taking the failure screenshot, obscuring its original exception. The
second timed out on `Page.reload` after the validation freeze/resume checks. The unchanged full
Chromium qualification passed locally against the published Pages client in Chrome 156.0.8078.80
with SwiftShader, including freeze/resume, repeated navigation, marina Apply/Undo/export and
objective migration/Undo/restart/quarantine/timeout/session cleanup. No page errors were recorded.
This does not resolve CI Chromium reliability or the earlier Firefox deadline sensitivity.

Evidence: `/private/tmp/proteus-release-v0.0.25/build/releases/v0.0.25/`, including
`verification.json`, build/test/deployment logs, package checks, browser captures and
`browser-qualification/` and
`chromium-local/`. The interrupted first deployment is retained in `deployment-attempt-1.log`,
`release-attempt-1.log` and `verification-attempt-1.json`. Current orchestration log:
`/private/tmp/proteus-release-v0.0.25.log`.
Next: investigate CI browser qualification and continue human package/input/audio and wider
platform/network review. Publication and the required hosted cutover are complete.

### v0.0.24 — 2026-11-01

Earlier release, 2026-11-01: **[v0.0.24](https://github.com/doomdavve/proteus/releases/tag/v0.0.24)**
is published at `24760a63788f2267a5547e41b00b3e570adbe52f`. The
[native release](https://github.com/doomdavve/proteus/actions/runs/41293803685) and
[Pages](https://github.com/doomdavve/proteus/actions/runs/41293803664) workflows passed.
This release makes packages the only path for play (the [plugins-by-default
plan](PLUGIN_DEFAULT_PLAN.md)) and moves rooms to protocol v9 / physics 9. Native clients and the
room must upgrade together.

The source passed Debug configure/build and all **343 enabled CPU CTests** on Apple Silicon/macOS
(`ctest --preset full`, GPU tests off, 13 retired wake-field cases disabled). The build reported
raylib's existing bundled stb_vorbis warning. CPU basin, river and outer captures at `--time 3`
were inspected and their hashes match the [PD5 pins](PLUGIN_DEFAULT_PLAN.md#pd5-result-2026-10-31);
a 120-frame windowed river GPU demo completed. Both downloaded native ZIPs passed SHA-256, ZIP
integrity and embedded version/commit checks. The Mac package reports `Uncommitted changes: False`,
passes strict signature verification, and completed a 120-frame river GPU demo from outside the
repository. Windows package execution, human input/audio and physical-device acceptance were not
performed.

The required Winterfell native/browser cutover passed through `davve-srv` pin `89c4037`; room and
relay are active on the exact tagged commit, and the room reports `proteus.deathmatch`. Both live
browser sites passed named joining/driving with no page errors. Public metadata is protocol 9 /
physics 9. The native bot shared the room with the Pages browser client and finished consistent with
zero decode errors. [Hosting evidence](MULTIPLAYER_HOSTING.md#status-and-verification--2026-11-01)
owns the measurements and deployment limits.

The [three-engine plugin qualification](https://github.com/doomdavve/proteus/actions/runs/41292279884)
ran on the release commit before tagging and passed Chromium, Firefox and WebKit on attempt 2.
Attempt 1 passed Chromium and WebKit; Firefox timed out in the objective-recovery check after
reporting `isolated objective deadline` and a quarantined checkpoint, the same class of failure as
v0.0.23. No product or test changes were made between attempts. This is the second release in a row
to need the retry, so Firefox deadline sensitivity remains open and is not treated as resolved.
Evidence: `/private/tmp/proteus-release-v0.0.24/build/releases/v0.0.24/`, including
`verification.json`, build/test/deployment logs, package checks and browser captures; orchestration
log `/private/tmp/proteus-release-v0.0.24.log`.
User play report, 2026-11-01 (build and platform not stated): a two-person harbor room with
deliberate contact and deathmatch both worked; jumping over another boat is still not possible, as
the [deathmatch playtest plan](DEATHMATCH_PLAYTEST_PLAN.md) expects until its vertical-contact steps.
Next: iPhone run, wider human package/input/audio and network review; investigate Firefox deadline
sensitivity.

Earlier publication evidence, 2026-10-30: **[v0.0.23](https://github.com/doomdavve/proteus/releases/tag/v0.0.23)**
is published at `11b5e1a75bbf7d43afd331db3e7e520f3ddf855a`. The
[native release](https://github.com/doomdavve/proteus/actions/runs/41103761378) and
[Pages](https://github.com/doomdavve/proteus/actions/runs/41103761440) workflows passed.
This release collects Lua plugin hosting/authoring/objectives and location scenery/harbor
modules, the cabin boat, CLI help, Windows control fixes, snapshot liveness fixes and
protocol-v8 compact combat pages since v0.0.22. Native clients and the room must upgrade together.

The reviewed source passed Debug configure/build and all **321 enabled CPU CTests** on Apple
Silicon/macOS (`ctest --preset full`, GPU tests off, 13 retired wake-field cases disabled).
The build reported raylib's existing bundled stb_vorbis pointer-comparison warning. CPU basin,
river and outer captures were inspected; a 120-frame windowed river GPU demo completed.
Both downloaded native ZIPs passed SHA-256, ZIP integrity and embedded version/commit checks.
The Mac package reports `Uncommitted changes: False`, passes strict signature verification,
and completed a 120-frame river GPU demo from outside the repository. Windows package
execution, human input/audio and physical-device acceptance were not performed.

The required Winterfell native/browser cutover passed through `davve-srv` pin `90c0823`;
room and relay are active on the exact tagged commit. A full deployment repeat reported
`changed=0 unreachable=0 failed=0`. Both live browser sites passed named
joining/driving with no page errors, and their captures were inspected. Public metadata is
protocol 8 / physics 9. The native bot received 66 snapshots, repaired seven mismatches and
finished consistent with zero decode errors and zero resyncs.
[Hosting evidence](MULTIPLAYER_HOSTING.md#status-and-verification--2026-10-30) owns deployment limits.

The [three-engine plugin qualification](https://github.com/doomdavve/proteus/actions/runs/41103604448)
passed Chromium, Firefox and WebKit on attempt 2. The first
attempt passed Chromium and WebKit; Firefox crossed an objective-worker deadline while the test held
a reply for recovery, changing quarantine/waiting flags without changing the checkpoint state.
The same source passed the full workflow on retry; no product or test changes were made.
Firefox deadline sensitivity remains a qualification limitation.
Evidence: `/private/tmp/proteus-release-v0.0.23/build/releases/v0.0.23/`, including
`verification.json`, build/test/deployment logs, package checks and browser captures;
orchestration log `/private/tmp/proteus-release-v0.0.23.log`.
Follow-ups at that release: human package/input/audio and wider network review; investigate Firefox deadline sensitivity.

Earlier publication evidence, 2026-10-28: **[v0.0.21](https://github.com/doomdavve/proteus/releases/tag/v0.0.21)**
is published at `0cb1921224149ddeb4707e818dd2069096bc9e3d`, after
[PR #38](https://github.com/doomdavve/proteus/pull/38) passed macOS, Windows and Linux CI.
The [native release](https://github.com/doomdavve/proteus/actions/runs/40685734545) and
[Pages](https://github.com/doomdavve/proteus/actions/runs/40685734544) workflows succeeded.
The new release command completed publication, both downloaded ZIP checksum/integrity and
version/commit checks, then the required Winterfell authority/browser cutover through
`davve-srv` pin `e6d0871`. Both services are active on the matching tag; public metadata is
protocol 7 / physics 9. The full deployment repeat reported `changed=0 failed=0`.
Both live browser sites passed named joining/driving; a matching native bot received 150
snapshots, repaired eight mismatches and finished consistent with zero decode errors.
The Mac ZIP reports `Uncommitted changes: False`. Neither downloaded package was launched
locally; CI performed relocation checks. Android-emulated mobile touch, tilt, fullscreen and
portrait/landscape checks passed against Pages. iPhone-style emulation passed against Winterfell,
including connected touch/tilt commands and leaving the room. Representative desktop/mobile
captures were inspected. Physical device/audio/human acceptance remain
open. [Hosting evidence](MULTIPLAYER_HOSTING.md#status-and-verification--2026-10-28) owns
deployment limits. Next: physical phone and native package play, then wider multiplayer
qualification. Local evidence: `build/release/verification.json` and browser logs/captures in
the release worktree; orchestration log `/private/tmp/proteus-release-v0.0.21.log`.

The merged release commit also passed Debug configure/build and all 233 enabled CPU tests
(`ctest --preset full`, GPU off, 13 retired cases disabled). CPU river/outer captures were
inspected and a 120-frame windowed GPU river demo completed. The two offline archive/pin
tests and eight existing publisher tests passed. No new human playback is claimed.

Earlier publication evidence, 2026-10-28: **[v0.0.20](https://github.com/doomdavve/proteus/releases/tag/v0.0.20)**
is published at commit `2f9adfc`, after [PR #34](https://github.com/doomdavve/proteus/pull/34)
passed macOS, Windows and Linux CI. The
[native release run](https://github.com/doomdavve/proteus/actions/runs/40668366272)
and [Pages deployment](https://github.com/doomdavve/proteus/actions/runs/40668366195)
both succeeded. Both published native ZIPs were downloaded and passed SHA-256 and
ZIP-integrity checks; both `build.txt` files identify v0.0.20 and the tagged commit.
The Mac metadata also reports `Uncommitted changes: True`; the workflow's generated
`build-mac/` directory is not ignored by the current packaging status check.
Neither downloaded package was launched locally; CI performed package relocation checks.

This release collects the changes since v0.0.19: outer-map Höjdmodell terrain and river
scenery, expanded deathmatch weapons and optional rearview, multiplayer smoothing, the
docked VINGA LINE ferry, marine menus and scrolling credits (including erik), solo time
controls through 8x, and the optional nautical minimap (`N`). Multiplayer uses protocol v7;
hosts and clients should use compatible versions. The required Winterfell cutover to v0.0.20
completed on 2026-10-28 through `davve-srv` commit `2cf0974`: matching authority and hosted
browser built, room/relay active, public metadata protocol 7 / physics 9, full repeat
`changed=0`. Hosted browser and live Pages named join/drive/weapon input/leave/rejoin
passed alongside a matching native bot; [hosting evidence](MULTIPLAYER_HOSTING.md#status-and-verification--2026-10-28)
owns client verification and its limits. Next: human package/input/audio review and wider
multiplayer qualification.

Local verification, 2026-10-28, Apple Silicon/macOS: Debug configure/build passed;
`ctest --preset full` passed all 232 enabled tests, with 13 retired cases disabled
and `PROTEUS_GPU_TESTS=OFF`. CPU basin, river and outer captures and the GPU title
capture were inspected; a 120-frame windowed river GPU demo completed. The build
reported only raylib's existing bundled stb_vorbis pointer-comparison warning.
Human input/listening, downloaded-app execution and user acceptance are not claimed.

Earlier publication evidence, 2026-10-26: **v0.0.18** was published at commit `2f94335`. The
[release run](https://github.com/doomdavve/proteus/actions/runs/40371176253) passed macOS,
Windows and publication; [Pages](https://github.com/doomdavve/proteus/actions/runs/40371176205)
also built and deployed successfully. Both native ZIPs were downloaded and passed SHA-256
and ZIP-integrity checks; both `build.txt` files identify v0.0.18 and the tagged commit.
Neither downloaded package was manually launched. Winterfell subsequently cut over through
`davve-srv` main `dc206f9`, with native/browser builds from that tag, an idempotent wrapper rerun,
and automated named joining plus weapon-input/combat-page checks. Next: human package and
weapons review, then wider platform/soak qualification.

Earlier publication evidence (superseded by v0.0.18): native package naming and versioned
archives, checksums and Actions artifacts are implemented. The macOS executable,
bundle display name, Windows launcher/readme and CLI usage use the released name.
Internal source/CMake names remain unchanged. Version tags `v0.0.1`–`v0.0.17` have since
been pushed to `origin` (2026-10-17 to 2026-10-26; `v0.0.17` at `2b55994`, after the MSVC
initializer and `-ffp-contract=off` portability fixes). Checked with `gh` on 2026-10-26: the
`v0.0.17` release run (40306222878) and the web run succeeded, the macOS, Windows and Linux
runs at `2b55994` succeeded, and `v0.0.17` was the latest GitHub release at that check with macOS arm64 and
Windows x64 ZIPs plus checksums. Both ZIPs were downloaded and matched their `.sha256` files;
neither package was launched. The `v0.0.14` and `v0.0.15` release runs failed (the race
smoke-test timing defect fixed in `v0.0.16`); `v0.0.11`–`v0.0.13` and `v0.0.16` are also
published. Next: launch both packages for user review.

Verification on Apple Silicon/macOS 26, 2026-10-24:

- Debug configure/build passed. `ctest --test-dir build -j 4 --output-on-failure`
  passed all 110 enabled tests; 15 retired wake-field checks stayed disabled. The initial
  sandboxed attempt hit loopback permissions and was stopped; the complete rerun used
  desktop/socket access.
- Eight offline publisher tests passed, including prerelease filenames and rejection
  of assets for a different version. Actionlint and `bash -n` passed.
- A real `v0.1.0-rc.1` Mac ZIP from the local Debug build passed checksum, extraction,
  strict signature, bundle metadata, relocated CLI help/CPU capture, title capture,
  a 120-frame GPU demo, four-second no-argument startup and scripted server checks.
  Title and CPU gameplay captures were inspected.
- Windows versioned ZIP layout and checksum passed with a fixture executable; this
  does not verify PowerShell packaging or Windows execution. Changed local documentation
  file links and `git diff --check` passed.

No release was published during that local verification (later tags are listed in the
current status above). Updated CI, real Windows packaging/execution, browser-download
Gatekeeper behavior, human input/audio playback and user acceptance remain unverified.

### Earlier release automation evidence

2026-10-18: reusable platform workflows, version-tag and published-release triggers,
Windows release ZIP/checksum, draft/upload/publish script, and documentation implemented.
Seven offline tests passed using a fake GitHub CLI: stable/prerelease creation,
reruns, upload failure, create failure, missing assets, and invalid tag rejection.
All workflows passed actionlint 1.7.12 (ShellCheck unavailable); the publication
script passed `bash -n`. Debug configure/build and all 69 CTests passed on Apple
Silicon/macOS 26 with desktop access, including 18 GPU checks. The archive step's
folder layout and both checksums were checked locally with fixture Windows files
and the real local Mac ZIP, using `shasum -a 256` in place of Linux's `sha256sum`.
Changed documentation links and `git diff --check` passed. No release has been
created or uploaded as part of local verification.

The Windows fix at `3bffdb7` passed its real
[GitHub run](https://github.com/doomdavve/proteus/actions/runs/39164837209), including
handling/capture tests, packaging, relocation, and artifact upload. The Mac build's
existing evidence is in its [guide](MACOS_BUILD.md#implementation-status-and-verification).

Historical next step (superseded by the current status above): publish a version to verify
the full release path and download both ZIPs. Actual release publication, GitHub
token permissions, and human Windows GPU/audio/control playback remain unverified.
