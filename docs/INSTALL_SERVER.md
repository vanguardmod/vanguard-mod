# Installing VanguardMod on a Server

This guide covers installing the VanguardMod server-side files on
an existing ETLegacy server (Linux, Windows or macOS). All platforms
use the same archive: it carries the server modules for every
supported platform, and the engine automatically loads the one that
matches your host. Supported: Linux x86_64, i386, aarch64 (ARM64),
armv7 (32-bit ARM, best effort, no bots), Windows x64 and x86, macOS
(universal, Intel + Apple Silicon).

## Prerequisites

- An ETLegacy server (the dedicated build) installed and working
  with vanilla / `etmain` / `legacy`. VanguardMod is a mod, not a
  full game install; it does not replace the engine.
- Pure-server enabled (`sv_pure 1`), which is the default for
  competitive setups. Pure-server is what makes clients download
  the multi-platform `.pk3` from the server on connect.
- The unpacked archive on hand: `vanguard-vX.Y.Z-server.zip`.

## Quick install (Linux)

```bash
# 1. Unpack the server archive next to your ETLegacy install
cd /path/to/etlegacy-server
unzip /tmp/vanguard-vX.Y.Z-server.zip

# 2. The unzip places a vanguard/ directory containing the server
#    modules (qagame + tvgame) for every platform plus the
#    multi-platform vanguard_vX.Y.Z.pk3 — verify:
ls vanguard/
#   qagame.mp.x86_64.so   tvgame.mp.x86_64.so   (Linux x86_64)
#   qagame.mp.i386.so     tvgame.mp.i386.so     (Linux 32-bit)
#   qagame.mp.aarch64.so  tvgame.mp.aarch64.so  (Linux ARM64)
#   qagame.mp.arm.so      tvgame.mp.arm.so      (Linux 32-bit ARM)
#   qagame_mp_x64.dll     tvgame_mp_x64.dll     (Windows 64-bit)
#   qagame_mp_x86.dll     tvgame_mp_x86.dll     (Windows 32-bit)
#   qagame_mac            tvgame_mac            (macOS universal)
#   vanguard_vX.Y.Z.pk3   description.txt       omni-bot/   lua/
#   (You may delete the files of platforms you don't run.)

# 3. Launch the server with +set fs_game vanguard
#    (etlded.x86_64, etlded.i386, etlded.aarch64 ... — whatever your
#    ETLegacy install ships)
./etlded.x86_64 +set fs_game vanguard +exec server.cfg
```

## Quick install (Windows)

Same archive, same `vanguard/` directory. Drop it next to your
`etlded.exe` install:

```
etlegacy-server\
├── etlded.exe
├── etmain\
└── vanguard\
    ├── (qagame/tvgame for every platform)
    └── vanguard_vX.Y.Z.pk3
```

Launch with `etlded.exe +set fs_game vanguard +exec server.cfg`.

The server will load `qagame_mp_x64.dll` (or `qagame_mp_x86.dll`
on 32-bit builds) directly via `dlopen`/`LoadLibrary`. The
`.pk3` is what gets shipped to connecting clients on a pure server.

## Quick install (macOS)

Same archive. Put the `vanguard/` directory next to `etmain/` of your
ETLegacy macOS install and start the dedicated server with
`+set fs_game vanguard`. The server loads `qagame_mac`, a universal
binary that runs natively on Intel and Apple Silicon Macs.

## What's in the archive

| File | Purpose |
|------|---------|
| `vanguard/qagame*`, `vanguard/tvgame*` | Loose server modules for every platform — the server `dlopen`s the one for its platform |
| `vanguard/vanguard_vX.Y.Z.pk3` | Multi-platform client modules (cgame + ui) + assets — clients download this on connect. Since v0.16.0 the numbers are zero-padded (`vanguard_v000.016.000.pk3`) so name order = version order; keep only ONE mod pk3 in `vanguard/` |
| `vanguard/description.txt` | Mod name shown in the ETLegacy mod menu |
| `vanguard/omni-bot/` | Omni-bot runtime (Linux .so, Windows .dll, macOS .so) |
| `vanguard/lua/modes/` | The two example Lua game modes, `hello_mode.lua` (template) and `example_oitc.lua` (One in the Chamber, team edition: mode `oitc-teams` since v0.22.0), as plain files to read and copy (since v0.21.0; the same scripts are inside the pk3). Load one with `set lua_modules "lua/modes/example_oitc.lua"`; to change it, copy it under a new name first, the next archive overwrites these files. See `docs/LUA.md` and the manual chapter "Lua scripting". |
| `LICENSE` | GPL-3.0-or-later license summary |
| `COPYING.txt` | Full text of the GNU GPL version 3 |
| `COPYRIGHT` | Copyright holders |
| `NOTICE` | Third-party attributions (ETLegacy, Wolfenstein:ET, Quake III, cJSON, MDX bone math) |
| `ACKNOWLEDGEMENTS.md` | Credits: projects VanguardMod builds on and ideas that inspired it |
| `INSTALL.md` | This file |
| `manual/vanguardmod-manual-vA.B.C.pdf` | The full VanguardMod manual (cvars, cup setup, ban list, admin commands) as PDF, English. Not game data: keep it out of `vanguard/`. |
| `manual/vanguardmod-manual-vA.B.C-de.pdf` | The same manual in German (Handbuch auf Deutsch). |

The manual is a separate project with its own version numbers
(`vA.B.C`, see <https://github.com/vanguardmod/vanguard-manual/releases>); the
server archive carries the manual release that matches this mod
version, in English and German (the client archive has none; both
PDFs are also separate downloads on the release page).
(Release-candidate archives may come without `manual/` when the
matching manual was not published yet.)

## Bots (Omni-bot)

The archive ships the Omni-bot runtime under `vanguard/omni-bot/`
for every supported server platform — Linux x86_64
(`omnibot_et.x86_64.so`), 32-bit Linux (`omnibot_et.so`), Linux
ARM64 (`omnibot_et.aarch64.so`), Windows x64 (`omnibot_et_x64.dll`), Windows x86
(`omnibot_et.dll`), and macOS (`omnibot_et_mac.so`). qagame
`dlopen`s the matching binary on map start; nothing else needs
to be downloaded. Exception: there is no Omni-bot build for 32-bit
ARM (armv7), so bots are not available on such servers.

To enable bots, add to your `server.cfg`:

```
set bot_enable     "1"
set omnibot_enable "1"
set omnibot_path   "omni-bot"      // relative to fs_game/
```

Then `rcon bot addbot <axis|allies> <skill>` to spawn one (skills
1=easy through 5=very hard). `bot help` from the server console
lists the rest.

If `bot help` is silent, the server log will say either
`Looking for omni-bot/omnibot_et... found` (working) or
`Failed to load Omni-bot` (typically a mismatched
`omnibot_path` or a missing runtime DLL — verify the
`vanguard/omni-bot/` directory survived the unzip).

### Bot freeze — test / practice (v0.25.0)

`vg_bot_freeze` turns the bots into targets for aim and weapon tests
(**test / practice only**, default `0` = off; humans are never
affected):

```
set vg_bot_freeze 3    // standing targets: bots don't move, hold fire
set vg_bot_freeze 7    // statues: bots also don't turn
set vg_bot_freeze 0    // off: bots move and fight normally again
```

The value is a bit mask: `1` no movement, `2` hold fire, `4` no
turning (values outside 0..7 are clamped). Frozen bots still take
damage, die and respawn frozen. Not archived — a server restart turns
it off. Every change is announced to all players (English / German)
and logged (`VG_BotFreeze: ...` in the server log). Admins with the
`bot` permission use `!bot freeze ...` or the BOT FREEZE page of the
in-game admin menu instead. Details: [`ADMIN.md`](ADMIN.md#bot-freeze-v0250-test--practice).

### Waypoints for extra maps

Bots need waypoints (`<map>.way`) and a map script (`<map>.gm`,
`<map>_goals.gm`) for every map, in `vanguard/omni-bot/et/nav/`. The
ETLegacy package covers the stock maps and many custom ones. On top of
it the server archive ships VanguardMod's own additions (repo
`assets/omni-bot/nav/`; source, checksums and credits in
`assets/omni-bot/PROVENANCE.md`):

| Map | Files | Map pk3 |
|---|---|---|
| `adlernest_hns` (Hide & Seek edition of Adlernest) | `adlernest_hns.way`, `adlernest_hns.gm`, `adlernest_hns_goals.gm` | not in the archive: FastDL (`dl.vanguardmod.com/etmain/`), see `docs/FASTDL.md` |
| `teuthonia_final` | `teuthonia_final.way`, `teuthonia_final.gm`, `teuthonia_final_goals.gm` | not in the archive: FastDL |
| `1v1dm` | `1v1dm.way`, `1v1dm.gm` | not in the archive: FastDL |

These files replace a same-named file of the package. Waypoints of
your own for other maps also belong in `vanguard/omni-bot/et/nav/`
(Omni-Bot does not look for them in `et/user/`), but a new release
replaces that directory (the Pterodactyl egg and its auto-update keep
only `et/user/` and `et/logs/`): keep a copy and put it back after
every update. The server log shows whether a map's waypoints work:
`Loaded Waypoints.` followed by `<N> Goals Loaded` with N above 0;
`0 Goals Loaded` means Omni-Bot only found a script-less fallback and
the bots will mostly stand around.

## Pure-server requirement

ETLegacy refuses to UDP-download loose `.so`/`.dll` modules to
clients on connect (security feature). On a pure server the client
must get the modules out of a hash-checked `.pk3`. The
`vanguard_vX.Y.Z.pk3` in this archive bundles the client modules
(cgame + ui) for every supported platform plus the matching mod
assets, so a client
joining your pure server can connect even with no prior knowledge
of VanguardMod.

If you run a non-pure server (`sv_pure 0`), connected clients still
need the loose binaries on their end. Most admins should leave
`sv_pure 1` as-is.

## Fast downloads

Players load missing maps and the mod from your server. `vg_download 1` lets the
server hand them out at full speed without a web space; the game port has to be
open for TCP too. See [DOWNLOADS.md](DOWNLOADS.md).

## Cup / competitive configuration

VanguardMod ships multi-region damage and a strict-hitbox toggle.
For tournament play:

```
// in your server.cfg, at the bottom

// Multi-region damage pipeline. mode 1 (default) routes through
// the Phase 6 mdx_hit_test. mode 0 falls back to vanilla AABB.
set vanguard_hitbox_mode 1

// Strict hitbox: reject AABB-only hits that don't match a
// human_base.hit capsule. Default 1 — flip to 0 for byte-
// identical legacy behaviour.
set vanguard_hitbox_strict 1
```

`vanguard_hitbox_mode` is `CVAR_LATCH` — it cannot drift mid-match.
The other two are `CVAR_ARCHIVE` — set them in `server.cfg` and
they persist across map changes.

**Client cvar rules (v0.8.1+).** With `set vanguard_netcode_profile cup`
the server also applies 31 client cvar restrictions on every map load
(`configs/vanguard_cvarrules_cup.cfg`, shipped inside the pk3 — nothing
extra to install). Players' out-of-range values are silently set back,
nobody is kicked. To run the cup profile without them, add
`set vanguard_cup_cvarrules 0`. If you use your own `.config`
(`g_customConfig`) with many `sv_cvar` lines, mind the 1024-byte limit
of the rule set — the server warns and drops rules that do not fit.
The cup rule set is applied automatically on the cup profile while
`vanguard_cup_cvarrules` is `1` (the default); set it to `0` to run the
cup profile without the client cvar rules.
Rule table and details: [`CVAR_RULES.md`](CVAR_RULES.md).

**6on6 config and pause cooldown (v0.23.0+).** `rcon ref config
vanguard6` (or `set g_customConfig "vanguard6"`) loads a 6on6
stopwatch config in the ESL style: ETLegacy's `legacy6` rules plus the
cup netcode, the cup cvar rules and a 60-second pause cooldown.
`set vg_pause_cooldown <seconds>` (default `0` = off) works with any
config: after a team's pause has ended, that team cannot pause again
for that long. Both: [`CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#6on6-config).

**Knife round and map veto (v0.24.0+, both off by default).** `set
vg_kniferound 1` plays a knife-only round before the match; the
winners choose their side with `/side`. `ref veto start` runs a
ban / pick veto over `vg_veto_pool` (`bo1`, `bo3`, ...) and the server
then plays the chosen maps in order; `set vg_veto 1` lets the teams
start it themselves with `/veto start`. Details:
[`CUP_VS_PUBLIC.md`](CUP_VS_PUBLIC.md#knife-round).

**Signed global ban list (optional, on by default).** Each server can
enforce the project's signed global ban list. The mod does **not**
download it; something outside the game keeps a signed file on disk
current and the mod verifies its Ed25519 signature before using it. The
file lives at `<homepath>/<fs_game>/vanguardmod/banlist.txt` (usually
`<homepath>/vanguard/vanguardmod/banlist.txt`). The mod checks it once a
minute: a changed file is verified and applied, and listed players who
are already on the server are dropped — no map change needed. A
missing, broken, older or expired file never unbans anyone, also not
after a map change or restart: the server keeps a copy of the last valid
list (`banlist.good`, re-verified on every use) and falls back to it.

- **Pterodactyl:** the VanguardMod egg downloads the list at start-up
  and every 5 minutes while `VG_BANLIST=1` (`VG_BANLIST_URL` changes the
  source; the default is the official list).
- **Other hosts:** run `banlist/fetch-banlist.sh` from
  [vanguard-tools](https://github.com/vanguardmod/vanguard-tools/tree/main/banlist)
  every 5 minutes (cron line and systemd timer included there).
- **By hand:**

```bash
# download to a temp file, then replace atomically (never a half file)
curl -fsS --proto =https https://vanguardmod.com/api/v1/banlist \
     -o "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt.tmp" \
  && mv -f "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt.tmp" \
           "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt"
# optional, in the server console / rcon - apply now instead of within a minute:
vg_banlist_refresh
```

Do not copy `banlist.serial` or `banlist.good` — the server writes both
itself (rollback guard and its copy of the last valid list).

`set vg_banlist 0` turns enforcement off. `vg_banlist_status` (console /
rcon) shows the serial, entry count and last load result. A banned
player is refused at connect with a neutral message, its `WG-XXXX-XXXX`
ban id and an appeal link; no names, IPs or reasons are stored in the
list. Only a list signed by a project root-certified key is trusted.

## IPv6 (v0.23.0+)

VanguardMod servers accept players that connect over IPv6 (older
versions dropped them with "Malformed IP in userinfo"). The engine
listens on IPv6 only with `net_enabled 3` (IPv4 + IPv6; the ETLegacy
default `1` is IPv4 only), e.g.:

```bash
./etlded +set fs_game vanguard +set net_enabled 3 +set net_ip6 "::" +set net_port6 27960 +map oasis
```

IPv6 bans: `addip 2001:db8::1` bans the /64 network of the address
(IPv6 privacy addresses change inside it), `addip 2001:db8::/48` a
whole prefix (/1 to /128); `removeip` takes the same text, `g_banIPs`
lists IPv6 entries as `network/len`. IPv4 bans never match an IPv6
player.

## Upgrading from a previous VanguardMod version

```bash
# 1. Stop the server.
# 2. Replace the entire vanguard/ directory contents.
rm -rf vanguard/*
unzip /tmp/vanguard-v0.4.4-server.zip
# 3. Restart.
```

Back up any of your own `.cfg` files in `vanguard/` before the `rm`.
If your server's homepath is the install directory (no separate
`fs_homepath`), also keep `vanguard/vanguardmod/` — it holds the signed
global ban-list file.
If you unpack over an existing install instead of replacing it, delete
the previous `vanguard_v*.pk3` yourself (otherwise clients are offered
both), and when coming from v0.7.x also the loose `cgame*` / `ui*`
files: since v0.8.0 the server ZIP no longer ships them (clients take
`cgame`/`ui` from the pk3), so they would only be stale leftovers.

Across minor upgrades the ZIP layout is stable, so the steps above are
all you usually need, and cup servers keep their client cvar rules
(applied on the cup profile while `vanguard_cup_cvarrules` is `1`). Fun
servers can opt into throwing knives (`vg_fun_throwknives 1`). The
signed global ban list is enforced by default; refresh it as shown under
"Signed global ban list" above.

Connected clients will pull the new `.pk3` automatically on next
connect (visible as a brief "Awaiting downloads…" prompt). Old
client caches are addressed by hash, so the new pk3 with its new
filename is downloaded fresh.

## Troubleshooting

**Server logs `failed to load qagame.mp.<arch>.so`:**
You unpacked into the wrong directory or the binaries don't match
the server architecture. Verify with `file vanguard/qagame.mp.x86_64.so`.

**Connecting client logs `Couldn't load default.cfg`:**
The client is connecting before the pk3 finishes downloading. Try
again — if persistent, check that `vanguard_vX.Y.Z.pk3` is readable
on the server.

**Client crashes on connect:**
Likely a version mismatch — make sure both your server's
`vanguard_vX.Y.Z.pk3` and the client's local cache are the same
version. Force a re-download by deleting the client's
`~/.etlegacy/vanguard/vanguard_v*.pk3`.

For deeper issues, see the project's GitHub issues or the
maintainer contact in `COPYRIGHT`.

---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)  
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
