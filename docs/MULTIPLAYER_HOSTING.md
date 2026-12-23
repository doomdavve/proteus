# Winterfell internet room

**The browser client is no longer built (RE5.2, 2026-12-23).** The hosted and GitHub Pages copies are
v0.0.33 and stay as they are. The `wake_velocity` role in `davve-srv` still builds that client from
the release tag and must drop those steps before the next deployment (see
[releases](RELEASES.md)). Browser details below describe the deployment as it runs now.

The Winterfell deployment runs released **v0.0.26**, commit
`ab01d92daeb8d31470bd1ebbba0fd11ecda1aa06`, with the optional WebRTC transport enabled.
The native room, hosted browser and Pages client use protocol v14 / physics 9. The room runs the
`proteus.deathmatch` package and sends clients its definition as data, so the browser needs no Lua.
Upgrade native clients to this matching release.
It hosts one shared four-player outer-river deathmatch room for native and browser players.
The [arsenal](DEATHMATCH_PLAN.md#arsenal-milestone--2026-10-27) provides the water cannon
(hold Space), stern wave grenade (E), torpedo (Q) and optional rearview mirror (V).
A round starts when two players join. There is no room token or player account requirement.

## Join

- Native: use v0.0.26, choose MULTIPLAYER and select WINTERFELL, or enter
  `wake.davve.net:24680`.
- Browser: open [Wake Velocity on Winterfell](https://wake.davve.net/) or
  [GitHub Pages](https://doomdavve.github.io/proteus/), press PLAY, choose MULTIPLAYER,
  then the selected **SERVER: WINTERFELL** row. No address entry is needed.
  URL / CONNECT remain available for manual joining.
- On the home LAN, the native address `10.0.21.3:24680` bypasses router hairpin NAT.

The native server and hosted browser client are built from the same v0.0.26 tag by the
`wake_velocity` role in `davve-srv`. The published Pages client is also v0.0.26 and uses
the same public directory and signaling endpoint. The directory reports protocol 14 / physics 9.
Both launchers include public STUN. The public `wake.davve.net` hostname avoids the VPN's
private `*.winterfell.davve.net` DNS override. Native v0.0.20 includes the connection fix;
the v0.0.18 connection limitation described in the historical notes no longer applies.

## Routine deployments (davve-srv)

The v0.0.25 protocol-v12 cutover retired the room's `--location river`. Hosting preparation
`9209fcd` selects `wake_velocity_location: outer` and makes the service description name the
configured location; version pin `09a8cf2` and the ordinary role deployed the outer deathmatch.
[Current verification](#status-and-verification--2026-11-09) records deployment and client evidence.

Every release must include this hosted cutover after native publication succeeds.
The [release command](RELEASES.md#release-command) automates the version-pin commit, pushes
the private hosting baseline and executes/verifies this routine role. Its preflight mode
checks prerequisites before publication. The manual steps below remain the fallback.
`davve-srv` owns normal deployment. Pin `wake_velocity_version` in
`ansible/host_vars/winterfell/main.yml`, commit and push, then run from that repository:

```sh
git add ansible/host_vars/winterfell/main.yml
git commit -m "Update Wake Velocity version"
git push
scripts/ansible-run.sh --limit winterfell --tags wake_velocity
```

The ordinary unfiltered wrapper also includes the game in the baseline. The tagged command
limits changes to this role. It builds native and browser artifacts on Winterfell, reads the
SDK version from the selected release, and caches the pinned SDK per version under `/srv`.
The controller needs no Proteus checkout, local Emscripten, release artifacts or extra-vars.
Both builds finish before service/nginx configuration is switched. Upgrades briefly disconnect
players; repeat deployments reuse the builds and leave a healthy room running.

The v0.0.26 cutover passed through that exact wrapper on 2026-11-09.
`davve-srv/docs/wake-velocity.md` owns operator commands and deployment evidence; [current verification](#status-and-verification--2026-11-09) records the client checks
and their limits. Do not alternate the baseline role with the standalone Proteus playbook:
they manage the same service names and ports. The standalone commands below are historical
reference, not the routine workflow.

## Known-server directory

The public directory is a version-1 JSON document with a `servers` array (at most eight entries).
Each entry has `name` (up to 24 printable ASCII characters), `description` (up to 64),
`websocket` (a secure `wss://` URL up to 63 characters), `protocol` and `physics` integers.
`native` records a native HOST:PORT. Native clients fetch this same directory at startup and
when MULTIPLAYER opens; entries without native addresses are omitted. LAN discovery and manual
joining remain available. The listing is curated, not a live availability/player count.
A listed room with different protocol/handling metadata shows a version warning and cannot
be selected; this avoids offering the live handling-8 room to development handling-9 clients.

The browser and native client fetch `https://wake.davve.net/servers.json` at startup and refresh
it when MULTIPLAYER opens, without
blocking the game. Left/Right cycles multiple named servers; Enter/click joins the selected
one. Requests bypass the browser cache, time out after five seconds, and bound accepted JSON
to 16 KiB. If a refresh fails, an already loaded list remains usable. An initial failure or
empty list leaves manual joining available. Browser servers must be secure WebSocket endpoints;
URLs with credentials are rejected. The client still performs the normal server handshake.

The normal launcher uses `Module.boatServerListUrl` to query Winterfell from either the
Winterfell site or Pages. nginx allows anonymous cross-origin GETs for this public JSON only
and disables its cache. Deployment generates the room's protocol/physics metadata from the
checked-out server headers. After an upgrade, all clients see the new metadata on refresh;
an older or newer client remains blocked until its room version matches. A new Pages client
must not keep using a stale version entry bundled in its own build.

To change names, descriptions or add known servers, edit
`davve-srv/ansible/roles/wake_velocity/templates/servers.json.j2`
and rerun deployment; no rebuild is needed. No accounts or dynamic registry service is required.

## Router and network

Forward these ports to **10.0.21.3**, preserving the external and internal port numbers:

| Protocol | Ports | Purpose |
| --- | --- | --- |
| UDP | 24680 | Native ENet gameplay |
| TCP | 443 | Public Wake Velocity HTTPS and WebSocket signaling (router forwards to Winterfell TCP 24443) |
| TCP | 24443 | Legacy direct listener; optional compatibility forward |
| UDP | 49160–49200 | WebRTC relay allocations |

Do not forward TCP 24682 or UDP/TCP 3478. The former is the plain WebSocket upstream
behind nginx on the LAN address; the TURN allocation listener binds only to localhost. LAN discovery is disabled.
Winterfell's inspected host firewall had no INPUT filtering; preserve the rules for other
services. If an INPUT firewall is added, it must also allow the table above.

For EdgeRouter Lite / EdgeOS, run `show configuration commands | match port-forward`
first. These additive commands assume rule numbers 20, 21 and 22 are unused and reuse the
existing WAN/LAN forwarding configuration. Substitute unused numbers if needed.
Enabling auto-firewall lets EdgeOS maintain firewall openings for configured forwards.

```text
configure
set port-forward auto-firewall enable
set port-forward rule 20 description 'Wake Velocity native'
set port-forward rule 20 original-port 24680
set port-forward rule 20 protocol udp
set port-forward rule 20 forward-to address 10.0.21.3
set port-forward rule 20 forward-to port 24680
set port-forward rule 21 description 'Wake Velocity WebRTC relay'
set port-forward rule 21 original-port 49160-49200
set port-forward rule 21 protocol udp
set port-forward rule 21 forward-to address 10.0.21.3
set port-forward rule 21 forward-to port 49160-49200
set port-forward rule 22 description 'Wake Velocity public HTTPS'
set port-forward rule 22 original-port 443
set port-forward rule 22 protocol tcp
set port-forward rule 22 forward-to address 10.0.21.3
set port-forward rule 22 forward-to port 24443
compare
commit
save
exit
```

The [EdgeOS guide](https://dl.ui.com/guides/edgemax/EdgeOS_UG.pdf) documents ranges and
auto-firewall. To undo just these forwards, delete rules 20, 21 and 22 in configuration mode,
then commit/save. Preserve existing shared auto-firewall and interface settings.

Browser data uses WebRTC rather than ENet or the signaling WebSocket. The release cannot
constrain its direct ICE socket ports. A private coturn instance gives the authority public
relay candidates in the bounded range above; browser clients need no TURN credentials. Public STUN lets the browser advertise its
external address so the authority can establish relay permissions for it.
The server can also negotiate a direct LAN route. Coturn requires port-preserving forwards
for its [public/private address mapping](https://github.com/coturn/coturn/wiki/turnserver).
Clients on networks blocking UDP may still fail; no public TCP/TLS TURN fallback is provided.

The playbook discovers the public IPv4 address at deployment time and records it in the
relay config. After the ISP changes that address, update DNS as usual and rerun the playbook.
Check from a separate internet connection: an on-LAN public-address test depends on router
hairpin NAT and does not qualify a residential WAN path.

## Standalone controller deployment (legacy)

**Historical, does not run from this tree:** `tools/build_winterfell_web.sh` and the browser sources were
removed in RE5.2. `deploy/` is kept for reference.

From the Proteus repository root, activate the pinned Emscripten SDK as described in
[the browser guide](WEB_BUILD.md), then build the released-core browser UI and deploy using
the existing controller inventory and vault file:

```sh
bash tools/build_winterfell_web.sh
ansible-playbook -i ../davve-srv/ansible/inventory.yml deploy/winterfell.yml \
  --vault-password-file ../davve-srv/ansible/.vault_pass.txt
```

This installs Debian build dependencies and coturn, checks out the pinned commit under
`/srv/wake-velocity/releases/`, and builds only `boat_server` and `boat_bot`. CMake still
requires desktop development libraries because this release has no server-only configure.
No display, audio device or game assets are needed at runtime. The optional libjuice build
needs `-DCMAKE_C_FLAGS=-D_DEFAULT_SOURCE` with the release's strict C17 on Debian 13.

The `wake-velocity` account builds and runs the authority; systemd makes its filesystem
read-only at runtime and sandboxes both services (no capabilities, a syscall allowlist,
hidden kernel, device and credential paths, memory and task caps; see
[the sandbox notes](../../davve-srv/docs/wake-velocity.md#service-sandbox)). On 2026-11-14 the
sandbox took `systemd-analyze security` from 7.9 to 1.1 on Winterfell; native and browser
joins worked, while a join through the TURN relay from outside the LAN is unchecked. A separate `turnserver` account runs `wake-velocity-relay` with eight
allocations at most. Both services start at boot and restart on failure. The package's unused
default `coturn` service is disabled. Logs go to the system journal. The persistent private
relay credential lives under `/etc/wake-velocity/`; it is not a player admission token.

The room binds specifically to `10.0.21.3`. Binding to all interfaces on this multihomed
host made ENet replies to VPN clients originate from `10.0.90.1`, which clients discarded.
nginx therefore proxies signaling to `10.0.21.3:24682` on the same machine.
The systemd address-family allowlist includes `AF_NETLINK` for Linux interface discovery;
without it, WebRTC fails to gather host candidates. Room and relay restart independently.

### In-process lockdown

The full picture of the layers, limits and decisions is in [SERVER_SECURITY](SERVER_SECURITY.md).

`boat_server --lockdown kill` (Linux, opt-in) restricts the process after startup, on top of the
systemd sandbox. It applies `PR_SET_NO_NEW_PRIVS`; Landlock with no rules (every filesystem right,
plus TCP bind/connect and the abstract-socket and signal scopes, denied; open descriptors and
already-bound sockets keep working); and a hand-written seccomp-bpf allowlist for x86-64 and
aarch64 (audit architecture checked). Landlock does not cover UDP, so the ENet socket is
limited by the seccomp list and the nftables rules, not by Landlock. The allowlist covers
console and open-descriptor I/O, time, memory, futex and thread creation (`clone` needs
`CLONE_THREAD`; `clone3` answers `ENOSYS` so glibc falls back), polling, IP and netlink sockets,
and `ioctl`/`fcntl`/`prctl` with a few permitted requests. `open`, `execve` and other socket
families are not allowed. The lockdown is fail-closed (see
[COMMAND_LINE](COMMAND_LINE.md)); the achieved Landlock ABI is printed at start-up. To tune the
list under a soak, run `--lockdown log` and read the kernel's `SECCOMP` audit records
(`journalctl -k` or `ausearch -m SECCOMP`), then extend `build_allowlist` in
`src/room/boat_lockdown.c`. The WebRTC threads (libdatachannel, libjuice) were exercised under `kill` on
Winterfell with native and browser joins (2026-11-14); the lockdown warms up glibc's lazy file
reads and address probing first (`warm_libc`), so later lookups and log timestamps do not need
files, and fixes glibc's malloc arena limit (`M_ARENA_MAX`, 8) so it never reads the CPU count
after the filter is installed. Winterfell runs `--lockdown kill` (`wake_velocity_lockdown` in
the host vars). The recording file is opened before the lockdown, and
`--package-reload` is refused because it needs files.

The playbook adds `/etc/nginx/conf.d/wake-velocity.conf`, validates nginx, then reloads it.
Its dedicated TLS listener serves only the game assets and `/room`, using Winterfell's
existing Let's Encrypt certificate. The baseline's infrastructure HTTPS site is unchanged;
public TCP 443 was refused during the external check and is not required for this room.
The game deployment remains a separate playbook; running the baseline does not deploy or
upgrade the game. Keep the existing certificate renewal setup operating.

`tools/build_winterfell_web.sh` exports the pinned release into ignored build storage and
copies only the title/browser UI, directory and web packaging files from this checkout.
It builds `build/winterfell-web/site` with the released handling-8 core. The ordinary current
branch browser build retains its current physics and is not a substitute for that bundle.
The playbook copies its assets and publishes the launcher last, without restarting the room.
It serves the bundle under `/srv/wake-velocity/browser/<commit>/site/`.

For the earlier unmodified release client, `-e wake_browser_site=` selects the checksum-pinned
Pages downloads in `deploy/browser-v0.0.17.json` instead. Old hashed files may disappear from
Pages, so keep cached copies for that fallback. The default locally built directory UI does
not depend on those downloads. No new GitHub release or Pages deployment is performed.

```sh
ssh winterfell 'systemctl is-active wake-velocity wake-velocity-relay'
ssh winterfell 'sudo journalctl -u wake-velocity -n 50 --no-pager'
ssh winterfell 'sudo journalctl -u wake-velocity-relay -n 50 --no-pager'
ssh winterfell 'sudo systemctl restart wake-velocity'
ssh winterfell 'sudo systemctl disable --now wake-velocity wake-velocity-relay'
```

Restarting disconnects all players and resets the round. Keep old release directories for
rollback; deploy the old browser/server pair together. The pinned source directory must
remain unmodified. No automatic upgrade, old-release cleanup or persistent state is configured.

## Cut over to the next release

For routine cutovers, use the version pin and `davve-srv` wrapper above. The following records
the earlier standalone procedure; the v0.0.18 baseline cutover is already complete.

The original hosting PR was based on protocol-v6 weapons-enabled main while the server
still ran v0.0.17 (protocol 5, handling 8). Publishing a newer browser/native release does not
upgrade that server automatically. Plan a brief room interruption and deploy matching server
and browser artifacts after the new release tag has been pushed. For example, using the next
unused version tag containing this PR:

```sh
release_version=v0.0.18
git fetch origin --tags
release_commit=$(git rev-parse "${release_version}^{commit}")
bash tools/build_winterfell_web.sh "$release_version"
ansible-playbook -i ../davve-srv/ansible/inventory.yml deploy/winterfell.yml \
  --vault-password-file ../davve-srv/ansible/.vault_pass.txt \
  -e "wake_version=$release_version" -e "wake_commit=$release_commit"
```

The recipe exports the selected commit and emits `build/winterfell-web/deployment.json` with
its commit/protocol/physics. Ansible rejects a browser bundle for a different server commit
before installation, and publishes directory metadata from the server headers. Protocol-v6
clients can then select the upgraded room on Winterfell or Pages. Update the playbook's
pinned defaults to the chosen release after cutover, so later routine deploys target it too.
Do not move an existing published tag. Verify native and browser joins, both weapons and
leave/rejoin; a passing deployment is not human weapon-balance acceptance.

For an isolated rehearsal build, `WAKE_WEB_SOURCE_DIR` and `WAKE_WEB_BUILD_DIR` select ignored
source/build locations. This does not deploy or publish a release. The default v0.0.17 build
backports only the UI and removes the newer outer-location title row unavailable in that core.

For a native connection check using a client built from the matching release:

```sh
./build/boat_bot --connect wake.davve.net:24680 --seconds 15 --predict
```

Use `10.0.21.3:24680` for the LAN check. A development build with newer handling may correctly
be rejected; use the release checkout's bot instead. Browser testing must reach the room,
receive snapshots and play alongside a native client, then leave and rejoin. Inspect the
selected ICE candidate pair to distinguish direct connectivity from relay verification.

## Status and verification — 2026-11-30 (v0.0.33)

**v0.0.33** (source `6284fc6`, hosting pin `d567da7`) is deployed on Winterfell with protocol 17 /
physics 9; the host vars keep `wake_velocity_lockdown: kill`. `tools/cut_release.py` verified the room and relay
active on the tagged commit, the hosted and GitHub Pages browser versions and joins, the directory entry
(`wss://wake.davve.net/room`, `wake.davve.net:24680`) and a native bot join with zero decode errors.
v0.0.32 was tagged but never published or deployed, because its release qualification failed (see [the release notes](RELEASES.md#v0033--2026-11-30)); the pin went
from v0.0.31 straight to v0.0.33. Not checked: a relay join from outside the LAN, long soaks and the
TURN allocation leak noted under v0.0.31.

## Status and verification — 2026-11-14 (v0.0.31, lockdown kill and relay quota)

**v0.0.31** (source `f8c3fbf`, hosting pin `1869475`) is deployed and the unit now sets
`wake_velocity_lockdown: kill`: the running process shows `--lockdown kill` and `seccomp kill (70 syscalls)`.
Release checks, repeated hosted and Pages browser joins with the room empty in between, and a native join
passed before and after the switch, with 0 restarts and 0 seccomp records. The soak is short (about 25
minutes), so a rare syscall under real play would end the room and systemd would restart it. A browser join
then stalled because the private relay's allocation quota (8) was full of slots held by peers that had
already left (libjuice never releases a TURN allocation when a peer closes; they expire after 10 minutes).
Restarting the relay freed them, and the quotas are now 24
([plan](SERVER_HARDENING_PLAN.md#turn-allocation-quota-operator-side)). The leak itself remains. Not
checked: a relay join from outside the LAN and long soaks.

## Status and verification — 2026-11-14 (v0.0.30, credential unit and second soak finding)

**v0.0.30** (source `43666cb`, hosting pin `c9302eb`) is deployed with `--lockdown log`; protocol 14 /
physics 9. The relay password was rotated and the room now reads its ICE server URL from
`/etc/wake-velocity/ice-server` (root, 0600) through `LoadCredential=` and `--ice-server-file`, so it is
absent from `ps` and `/proc/<pid>/cmdline` (H1; `davve-srv`). The soak was not clean: the first
browser join after an empty room logged two `openat` calls, traced with `strace -k` to glibc sizing its
malloc arena limit from the CPU count once WebRTC had started enough threads. The next release sets the
limit before locking; a scratch build ran `--lockdown kill` through repeated hosted and Pages browser
joins and a native join with no `SIGSYS` and no audit records. Not checked: a relay join from outside the
LAN and long soaks. The live room stays in `log` mode until that release and a clean soak.

## Status and verification — 2026-11-14 (v0.0.29 and lockdown soak)

**v0.0.29** (source `6ca3954`, hosting pin `a603dcd`) is deployed with `--lockdown log`: room and
relay are active, protocol **14 / physics 9**, and native and hosted-browser joins passed. After the
SDP offer filter, the kernel logged no name-lookup calls from the WebRTC threads. The remaining
would-be violations were traced with `strace` on Winterfell (v0.0.29 binary, scratch run on the real
ports, native and browser joins) to glibc's lazy first use, not to the game: the timezone file for log
timestamps, `gai.conf` when a lookup returns several addresses, and a probe of the `nscd` socket.
`boat_lockdown_apply` now performs those once before locking (`warm_libc`); a scratch build of that
change ran `--lockdown kill` on Winterfell through a native join and a browser join with no
`SIGSYS` and no audit records. **That change is not in v0.0.29**: the live room still runs `log`, and
`kill` waits for a release containing it. Not checked: a relay join from outside the LAN, long soaks,
and joins from several browsers at once.

## Status and verification — 2026-11-14

The release command deployed **v0.0.28** at source `a0ba228cdf85316e0b8b6c4a112d4be9961cb87e` through
hosting pin `e8b5ebe`, pushed to the private baseline. Room and relay are active on the tagged commit
(`Wake Velocity v0.0.28 outer room`). Directory compatibility is protocol **14 / physics 9**. The
hosted and Pages browser directory checks passed in Chrome, and the matching native bot joined
`wake.davve.net:24680` with zero decode errors. This build includes the H1-H5 hardening code; the
unit does not enable `--lockdown`, so [lockdown](#in-process-lockdown) is not yet in effect on
Winterfell. Evidence: `/private/tmp/proteus-release-v0.0.28/build/releases/v0.0.28/`. Not run: human
input, a Release-build `--fortify` check of the deployed binary, and a relay join from outside the LAN.

## Status and verification — 2026-11-11

The release command deployed **v0.0.27** at source
`47b203dbaf037c175831a952107b332d73911840`, through hosting pin `928147b` and fixes
`80dcec3` / `ae09189`, all pushed to the private baseline. The first attempt stopped on
old header paths before service replacement. The second failed linking the C++ WebRTC runtime.
The role detects the new module headers while retaining old-layout support and supplies
`-DCMAKE_C_STANDARD_LIBRARIES=-lstdc++` for native builds. Both changes passed Ansible
syntax-check; the third deployment passed `ok=45 changed=8 unreachable=0 failed=0 skipped=1`.
No source/tag was changed. A further deployment repeat was not run.

Room and relay are active on the exact tagged commit; both hosted browser sites report
v0.0.27. Public directory compatibility is protocol **14 / physics 9**. The hosted and Pages
Chrome/SwiftShader directory checks passed named joining and driving without page errors.
Their driving captures were inspected; they show warmup and a STALE indicator at capture time,
so they do not establish sustained snapshot liveness or hardware rendering. The matching
native bot shared a two-player room, received 91 snapshots, repaired six mismatches and
finished consistent with zero decode errors and zero resyncs (`received_ratio=0.784`,
RTT 5.73 ms, travelled 54.8 m).

Evidence: `/private/tmp/proteus-release-v0.0.27/build/releases/v0.0.27/verification.json`,
`deployment.log`, `hosted.log`, `pages.log`, `native.log`, browser capture directories and
preserved failed-attempt logs. Human input/audio, hardware-browser, physical-device and
wider-network review remain open. The source follow-up is to enable C++ before entering
app subdirectories when WebRTC is selected: a minimal CMake reproduction confirmed that
late enablement generates a C link driver without the required runtime. The hosting flag is
a workaround for this immutable release, not a source fix.

## Status and verification — 2026-11-09

The [release command](RELEASES.md#release-command) published and deployed **v0.0.26** through
private-baseline pin `b61e289`. The routine role completed with `ok=44 changed=9 unreachable=0
failed=0`; no full repeat was run. Room and relay are active, with description
`Wake Velocity v0.0.26 outer room`, on exact tagged commit
`ab01d92daeb8d31470bd1ebbba0fd11ecda1aa06`. Both browser sites report v0.0.26; public directory
compatibility is **protocol 14 / physics 9**. Clients must upgrade together with the room.

Both sites passed named joining/driving without page errors in Chrome/SwiftShader and follow-up
Metal runs. Inspected software frames show `STALE`; Metal frames do not, though Pages shows
`WAKES REPAIRING`. Continuous freshness/repair behavior and the software delay's cause were not
measured. The matching native bot shared a two-player room, received 150 snapshots, repaired
eight mismatches and finished consistent with zero decode errors and zero resyncs;
`received_ratio=0.987`, RTT 4.05 ms, 56.1 m travelled.

Evidence: `/private/tmp/proteus-release-v0.0.26/build/releases/v0.0.26/verification.json`,
`deployment.log`, `native.log`, `hosted/`, `pages/`, `hosted-metal/` and `pages-metal/`.
The temporary checker is `/private/tmp/proteus-v0.0.26-directory-metal.py`.
[Release status](RELEASES.md#status-and-verification) records package checks, 472 enabled local
CPU tests, passing three-browser plugin qualification and the macOS runner-capacity retry.
Windows package execution, human input/audio, physical devices, independent external-network/
TURN selection, restrictive networks and long sessions remain unverified. Next: those human and
network checks, plus continued browser timing/freshness review.

## Status and verification — 2026-11-04

The [release command](RELEASES.md#release-command) deployed **v0.0.25** through committed/pushed
hosting preparation `9209fcd` and version pin `09a8cf2`. The role now selects `outer` because
protocol 12 retires `river`. Both room and browser builds finished before switching the service
and nginx. The first attempt was interrupted while the browser configure stalled downloading
Lua; its native build had passed. Reusing that native build's archive after verifying the pinned
SHA-256 allowed the unchanged routine command to complete with `ok=44 changed=7 unreachable=0
failed=0`. No source or tag changed; a further full repeat deployment was not run.

Room and relay are active; the service description is `Wake Velocity v0.0.25 outer room`, and
the service-account checkout matches tagged commit `f6152ba3eb655772dc2fcea1de177bb8c79b86be`.
Both Winterfell and Pages report v0.0.25. Public directory compatibility is protocol 12 /
physics 9. Both Chrome/SwiftShader clients joined the named room and drove without page errors;
their captures were inspected. The matching native bot shared a two-player room, received
114 snapshots, repaired seven mismatches and finished consistent with zero decode errors and
zero resyncs, `received_ratio=0.893`, RTT 5.19 ms and 55.3 m travelled.

The software-rendered captures show `STALE`. Follow-up used a temporary copy of the directory
checker with `--use-angle=metal`; both sites passed again and reported the Apple M1 Max Metal
renderer. Their inspected driving frames have no `STALE` marker; the Winterfell frame shows
`WAKES REPAIRING`, while the Pages frame has neither marker. This is observed capture evidence,
not a continuous browser freshness/repair measurement or proof of the software-rendered delay's
cause. Human input, audio, Windows package execution, released-build physical phones,
independent external-network/
TURN selection, restrictive networks and long sessions remain unverified. The separate browser
plugin qualification passed Firefox/WebKit CI and full local Chrome, while CI Chromium reload
and objective-deadline failures remain open; [release status](RELEASES.md#status-and-verification)
owns that evidence and the remaining review limits.

Evidence: `/private/tmp/proteus-release-v0.0.25/build/releases/v0.0.25/verification.json`,
`deployment.log`, `native.log`, `hosted/`, `pages/`, `hosted-metal/`, `pages-metal/`,
`browser-qualification/` and `chromium-local/`. The temporary checker is
`/private/tmp/proteus-v0.0.25-directory-metal.py`.
The interrupted deployment is preserved in `deployment-attempt-1.log`, `release-attempt-1.log`
and `verification-attempt-1.json`; orchestration log `/private/tmp/proteus-release-v0.0.25.log`.
Next: investigate CI Chromium reliability and continue
human package/multiplayer and wider platform/network review.

## Status and verification — 2026-11-01

The [release command](RELEASES.md#release-command) upgraded Winterfell to **v0.0.24** through
committed/pushed `davve-srv` pin `89c4037`. Native and browser builds completed before the switch;
the ordinary wrapper returned `ok=44 changed=9 unreachable=0 failed=0`. This was the first hosted
build with the Node generator, and it passed. A full repeat deployment was not run for this release.
Room and relay are active, the service-account checkout matches tagged commit
`24760a63788f2267a5547e41b00b3e570adbe52f`, and the journal reports room package
`proteus.deathmatch (Deathmatch)`, protocol 9, handling 9. Both live browser sites report v0.0.24
and passed Chrome named joining/driving with no page errors; their captures were inspected and show
the warmup banner and `Deathmatch` in the status line. Public directory metadata is protocol 9 /
physics 9.

The release's native bot joined while the Pages browser client was still in the room, so the room
ran one native and one browser player and started round 1. The bot finished consistent with zero
decode errors, but with one resync and `received_ratio` 0.638, against 0 and 0.953 for v0.0.23. It
overlapped that browser's departure, which abandoned the round. Four further five-second runs alone
in the settled room each reported 0 resyncs, zero decode errors and a consistent finish, with
`received_ratio` 0.902–0.925 and 3.9–7.7 ms RTT. The transition itself was not investigated further.
The journal also shows one `WebSocket handshake failed` line two seconds after the room started; its
source was not identified, and later browser joins succeeded.

Evidence: `/private/tmp/proteus-release-v0.0.24/build/releases/v0.0.24/verification.json`,
`deployment.log`, `native.log`, and `hosted/` / `pages/` browser logs/captures in that directory;
orchestration log `/private/tmp/proteus-release-v0.0.24.log`.
These automated checks do not qualify physical phones, human gameplay/audio, Windows package execution, restrictive networks, independent external-network/TURN
behavior or long soaks. The [release status](RELEASES.md#status-and-verification) owns the separate
three-engine plugin qualification result and its limits. The user later reported that a two-person
harbor room with deliberate contact and deathmatch both worked (2026-11-01; build, platform and
whether either used this room were not stated). Next: wider human package play and multiplayer
qualification.

## Status and verification — 2026-10-30

The [release command](RELEASES.md#release-command) upgraded Winterfell to **v0.0.23** through
committed/pushed `davve-srv` pin `90c0823`. Native and browser builds completed before the
switch; the ordinary wrapper returned `ok=44 changed=9 unreachable=0 failed=0`.
A full repeat returned `ok=41 changed=0 unreachable=0 failed=0`.
Room and relay are active, and the service-account checkout matches tagged commit
`11b5e1a75bbf7d43afd331db3e7e520f3ddf855a`. Both live browser sites report v0.0.23 and passed
Chrome/SwiftShader named joining/driving with no page errors; their driving captures were
inspected. Public directory metadata is protocol 8 / physics 9.
A matching native bot received 66 snapshots, repaired seven mismatches, finished consistent
and reported zero decode errors and zero resyncs.

Evidence: `/private/tmp/proteus-release-v0.0.23/build/releases/v0.0.23/verification.json`,
`deployment.log`, `deployment-repeat.log`, `native.log`, and `hosted/` / `pages/` browser
logs/captures in that directory;
orchestration log `/private/tmp/proteus-release-v0.0.23.log`.
These automated checks do not qualify physical phones, human gameplay/audio, Windows package
execution, restrictive networks, independent external-network/TURN behavior or long soaks.
The [release status](RELEASES.md#status-and-verification) owns the separate three-engine plugin
qualification result and its limits. Next: human package play and wider multiplayer qualification.

## Status and verification — 2026-10-28

The release command in [the release guide](RELEASES.md#release-command) upgraded Winterfell
to v0.0.21 through committed/pushed `davve-srv` pin `e6d0871`. Native and browser builds
completed on Winterfell before the switch. The ordinary wrapper finished with
`ok=44 changed=9 failed=0 unreachable=0`; a full repeat returned
`ok=41 changed=0 failed=0 unreachable=0`. Room and relay are active; the room reports
v0.0.21, `NRestarts=0`, active since 2026-10-28 13:17:48 CET. The service-account checkout
identifies exact tagged commit `0cb1921224149ddeb4707e818dd2069096bc9e3d`.
Both live browser sites report v0.0.21 and passed Chrome/SwiftShader named joining/driving
without page errors. The public directory reports protocol 7 / physics 9. A matching native
bot received 150 snapshots, repaired eight mismatches, finished consistent and reported zero
decode errors. Android-emulated Pages touch/tilt/fullscreen/orientation checks passed;
iPhone-style Winterfell emulation also passed, including connected touch/tilt commands and
leaving. Representative desktop/mobile captures were inspected.
These are automated checks on this controller: physical phones, human gameplay/audio,
restrictive networks, long soaks and independent external-network/TURN qualification remain
open. Logs/captures are under the release worktree's `build/release/`; deployment logs are
`/private/tmp/proteus-release-v0.0.21.log` and `/private/tmp/proteus-v21-hosting-repeat.log`.
Next: physical-device and human package play, then broader multiplayer qualification.

### Earlier v0.0.20 cutover

The required v0.0.20 release cutover ran through `davve-srv` commit `2cf0974` using
`scripts/ansible-run.sh --limit winterfell --tags wake_velocity`. Ansible completed with
`failed=0`, then `changed=0` on a full repeat. The running executable resolves to
`/srv/wake-velocity/releases/v0.0.20/build-server/boat_server`; the source commit matches
`2f9adfc`. Room and relay are active; the room has `NRestarts=0` and its active timestamp
is 2026-10-28 11:11:51 CET. Public HTTPS metadata reports protocol 7 / physics 9.

Chrome/SwiftShader verified both the hosted browser and live GitHub Pages v0.0.20 clients:
named join, driving and weapon-key input, leaving and rejoining alongside a matching native
bot. Both directory/gameplay captures were inspected, and neither browser reported a
JavaScript page error. A separate native run completed 100 snapshots, all consistent,
with zero decode errors and a consistent final state. Test clients exited. These are automated transport,
input and rendering checks. Human gameplay/audio, weapon balance, restrictive-network and
long-session qualification remain open. This controller check does not requalify a separate
external network or prove TURN relay use. Next: human play and broader qualification.

## Historical status and verification — 2026-10-26


At that check, v0.0.18 was deployed by `davve-srv` main commit `dc206f9`, with protocol 6 / handling 9.
The native server and browser were built on Winterfell; both services are active. A complete
wrapper rerun reported no changes and preserved the room's active timestamp. A 90-second
matching native bot run ended consistent with zero decode errors; Chrome/SwiftShader named
joining, gun/grenade inputs and authoritative combat-page reception passed. Captures were
inspected. The SDK is cached, and all test clients exited. Next: human weapons play and wider
platform/soak checks. The following records are earlier standalone/development evidence.

PR preparation on the rebased weapons-enabled main: native Debug build and the routine
CTest suite passed all 98 enabled checks with optional GPU tests off. The full opt-in GPU
attempt passed the non-GPU checks but 25 native graphics cases could not initialize a monitor
(`GLFW: Failed to determine Monitor to center Window`); this desktop-session limit is not
reported as a graphics pass. Both current protocol-v6 and v0.0.17 browser builds passed.
The release recipe was also run against the weapons-core commit and emitted protocol 6 /
physics 9 metadata. Chrome verified deployed named joining, cross-origin directory fetching,
and the protocol-v6 client's version warning against the still-old room; those captures are
[the released menu](evidence/internet-hosting/browser-v17-servers.png) and
[the newer client guard](evidence/internet-hosting/browser-v6-incompatible.png).
Public JSON returned CORS `*` and `Cache-Control: no-store`. The coordinated release cutover
has not been run; no tag, Pages update or weapons-server upgrade was published.

Initial UI verification before rebasing onto weapons-enabled main:
`v0.0.17-server-directory` was deployed. Both current-tree and
released-core Emscripten MinSizeRel builds passed. The current native Debug build and all
123 enabled CTests passed (GPU checks enabled; 15 retired checks disabled). The Node
directory contract covers schema/URL bounds, version matching, coalesced refresh, updates,
cached-list failure and empty lists. Chrome/SwiftShader joined through the default named
row from a local served build and the deployed site without typing; a simulated directory
HTTP 503 still allowed manual joining. Local/server-list and fallback captures were inspected.
Evidence is in ignored `build/directory-*.log` and `build/directory-*-review/` files.
Deployment passed and its complete rerun reported `changed=0`; the room's active timestamp
stayed at 16:09:12 and `NRestarts=0`, confirming this UI deploy did not restart the server.
The new named-server flow awaits human review. Native directory fetching and a new Pages
publication were not part of this slice. Next: user review, then next-release Pages testing.

The following records the original room deployment and manual-address browser qualification
before the directory UI was added:

Implemented and deployed: v0.0.17 authority, private coturn relay, pinned browser client and
dedicated game TLS listener. The user confirmed adding the EdgeRouter UDP 24680,
UDP 49160–49200 and TCP 24443 forwards. No weapons patches or new release were published.

Verification actually performed on 2026-10-26:

- Apple Silicon/macOS: Debug configure/build passed. CTest passed all 122 enabled checks
  with `PROTEUS_GPU_TESTS=ON`; 15 retired wake-field checks remained disabled. Evidence:
  ignored `build/winterfell-ctest.log`.
- Debian 13/x86-64 Winterfell: released-source Release build with WebRTC passed; both
  services were active and enabled at boot. Core-service deployment was repeated with
  `changed=0` before adding the pinned browser site. Final site deployment passed with
  checksum validation and nginx validation/reload; its cache rerun was not yet checked.
- A matching v0.0.17 macOS bot joined over the VPN after the explicit bind fix, then via
  the router's public address. With the VPN disconnected, its route used `en0` and its
  public source address differed from Winterfell's: the separate-internet-path native
  check ran 90 seconds, ended consistent and reported zero decode errors.
- Chrome headless/SwiftShader opened the deployed game URL from that separate internet
  path, joined alongside a native bot, drove, selected LEAVE ROOM and rejoined. The browser
  reported no page errors; gameplay, menu and rejoined captures were inspected. The selected
  remote ICE candidate was the public **relay** on UDP 49180, verifying the bounded relay
  path rather than a direct VPN path. A simultaneous 90-second native run saw two players,
  ended consistent and reported zero decode errors. Evidence: ignored
  `build/winterfell-browser-external-final.log`, `build/winterfell-browser/` and
  `build/winterfell-mixed-external-reconnect.log`.
- Playbook syntax, changed local documentation links and both repositories' whitespace
  checks passed. Test clients exited; the room remains running. Earlier automation failures
  exposed missing public TLS forwarding and `AF_NETLINK`, and a test menu mismatch (the
  released menu has four rows); the final external check passed after these were corrected.

Next: human native/browser play, then Firefox/Safari, Windows and longer mixed/four-player
sessions with loss/jitter. No human gameplay/audio acceptance, restrictive-network TCP TURN
fallback, full M5/M6 soak or broader cross-platform qualification is claimed. Those gates
remain owned by the [multiplayer plan](MULTIPLAYER_PLAN.md).

Follow-up, same date: the user reported Chrome joining only over VPN. With the VPN off,
agent automation reproduced the exact 10-second join timeout from the GitHub Pages launcher;
the Winterfell launcher passed join/drive/leave/rejoin over public relay UDP 49168 on the same
machine and connection. After switching to the Winterfell launcher, the user confirmed
“works!”. This confirms the corrected browser connection workflow; extended gameplay and
audio acceptance remain separate.

## Native directory client, 2026-10-26

Historical implementation evidence: the v0.0.18 workaround and live-join limitation below
are superseded by the matched v0.0.20 deployment and native/browser checks above.

Follow-up, 2026-10-26: fixed the native game client checking an unset transport flag after
creating its ENet connection, which caused an empty `Cannot connect:` message for every
native join. The macOS Debug build and full preset passed (230 active tests); the loopback
host test now exercises the game client's token rejection. A direct connection to
`wake.davve.net:24680` reached the server but was rejected for a map/content mismatch
(both sides reported protocol 6 / physics 9). The digest includes all compiled maps, including
the outer map changed since the deployed v0.0.18 release, even though the room uses the river.
Protocol and physics numbers alone do not establish content compatibility. The client reports
the server and client protocol, physics revision and content hash together on a mismatch.
For the deployed room, build a client from v0.0.18 with the connection fix applied; the released
native client also contains that bug. Alternatively deploy a server built from the same source
as the fixed client. A compatible live build and manual gameplay
remain to be verified; this fix has not been deployed or packaged.

Native builds now fetch the public directory asynchronously and offer its compatible native
rooms in the SERVER row. Refresh failure preserves the last successful list for the current
process; manual joining and LAN discovery remain available. Hosted rooms are not registered
automatically: the directory is still maintained by the operator. The next qualification step
is a packaged Windows and macOS manual join against a compatible room. On 2026-10-26,
the macOS Debug build succeeded and the full CTest preset passed 230 active tests with
local socket access. The published JSON was retrieved and its native endpoint and revision
fields checked. Menu interaction, live joining, Windows/Linux builds and packaging have not
been manually verified. PR CI initially exposed Windows header collisions and unsupported C
atomics; the Windows worker now uses its thread handle for completion. Linux built and passed
CTest but its Wayland smoke check exceeded Weston’s 10-second startup deadline; the deadline
is now 60 seconds. On 2026-10-26 the revised PR CI passed the Windows, Linux and macOS
builds and their configured automated checks, including the Linux Wayland smoke and Windows
package check. Manual menu play and a live native room join remain pending.
