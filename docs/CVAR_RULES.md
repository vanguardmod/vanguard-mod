# Cup client cvar rules

Since v0.8.1 a cup server (`vanguard_netcode_profile cup`) applies a
vetted set of client cvar restrictions on every map load. The file is
`configs/vanguard_cvarrules_cup.cfg` inside the mod pk3 (source:
`etmain/configs/vanguard_cvarrules_cup.cfg`); every rule there has a
comment with the reason.

The mechanism itself is ETLegacy's (`legacy` mod code that VanguardMod is
built from): the server command `sv_cvar <cvar> <mode> <v1> [v2]` adds a
rule, `sv_cvarempty` clears all rules, the set travels to every client in
the configstring `CS_SVCVAR`, and the client's cgame checks the values
every frame (`src/cgame/cg_view.c`, `CG_ProcessCvars`). VanguardMod ships
the vetted rule set and applies it per map on the cup profile.

## Turning it on and off

On the cup profile the rule set is applied when `vanguard_cup_cvarrules`
is `1` (its default). Set it to `0` to run the cup profile without the
client cvar rules. On any other profile the set is not applied
automatically.

| Profile / `vanguard_cup_cvarrules` | Set applied on every map load |
|---|---|
| `cup` + `1` (default) | the shipped `cup` set |
| `cup` + `0` | none |
| `public` / `custom` | none (apply your own by hand, below) |

| Other ways | Effect |
|---|---|
| `rcon exec configs/vanguard_cvarrules_cup.cfg` | Apply by hand, on any profile; lasts until the next map load |
| `.config` file (`g_customConfig`) | Its `sv_cvar` lines run as part of the config; same-named cvars: the later line wins |
| `rcon sv_cvarempty` | Remove all rules for the current map |

**What happens at map load:** on the cup profile with
`vanguard_cup_cvarrules 1` the mod checks that
`configs/vanguard_cvarrules_cup.cfg` exists and queues
`exec configs/vanguard_cvarrules_cup.cfg` before any client of the new
map connects (console: `VG_Netcode: applying cup client cvar rules`).
The exec's `sv_cvar` lines fill the `CS_SVCVAR` configstring.

Why per map: the forced-cvar rules live in the game module's level
state, which is wiped on every map load. An `exec` in `server.cfg`
therefore only covers the first map (and fails before the first map,
when the game module is not loaded yet).

The shipped file does **not** call `sv_cvarempty`. Rules from a `.config`
(for example the network rules of ETLegacy's default
`defaultpublic.config`) stay, and a rule for the same cvar is replaced by
ours (e.g. `snaps EQ 20` from `defaultpublic.config` becomes
`snaps EQ 40`).

## What a player sees

- A value outside a rule is **silently set back** to a compliant value,
  every frame, by the client's own cgame (`CG_ProcessCvars`). No kick,
  no warning, no message to the player.
- On disconnect (and when the map changes) the player's own values are
  restored (console: `Restoring CVARS forced by server`,
  `CG_RestoreProfile`).
- Latched renderer cvars (`r_mapOverBrightBits`, `r_subdivisions`,
  `r_colorMipLevels`) are set at once (the cvar shows the new value),
  but the renderer only reads them when it next starts, so they take
  full effect after the player's next `vid_restart` (ETLegacy's standard
  behaviour for latched cvars).
- This is honest-client enforcement: the client polices itself. It
  stops old configs, accidents and naive scripts, not a modified
  client.

## The rules

**A. Tripwires.** A stock ETLegacy client cannot change these at all
(`CVAR_CHEAT` while `sv_cheats 0`), so honest players never notice them.

| Rule | Why |
|---|---|
| `r_drawworld EQ 1`, `r_drawentities EQ 1` | world off / models only = wallhack |
| `r_showtris EQ 0`, `r_shownormals EQ 0` | wireframe overlays draw players through walls |
| `r_lightmap EQ 0`, `r_ambientScale EQ 0.5` | full-bright / lighting changes remove the shadows players hide in |
| `r_nocull EQ 0`, `r_novis EQ 0`, `r_lockpvs EQ 0`, `r_clear EQ 0` | visibility debug switches reveal geometry behind walls |
| `r_znear EQ 3`, `r_zfar EQ 0` | near-plane abuse looks through walls while leaning (ETLegacy chose 3 "because of lean/fov cheats") |
| `r_drawfoliage EQ 1` | foliage off removes cover on outdoor maps |

**B. Visual advantage** (a stock client may change these).

| Rule | Why |
|---|---|
| `r_mapOverBrightBits LE 2` | 3 brightens every lightmap and dark corner (latched) |
| `r_lodCurveError GE 60`, `r_subdivisions IN 1 20` | coarse curves open see-through gaps (values from ETLegacy's `legacy1.config`; `r_subdivisions` latched) |
| `r_colorMipLevels EQ 0` | debug mip colouring makes distant models stand out (latched) |
| `cg_shadows LE 1` | only off and blob shadows; `LE`, not `IN 0 1` (see gotchas) |
| `cg_fov IN 75 130` | very wide FOV = peripheral vision advantage |
| `r_picmip LE 2` | **commented out** in the file: the engine already clamps picmip to 0–3 and low-detail textures are a long-standing player preference |

**C. Network and input.**

| Rule | Why |
|---|---|
| `snaps EQ 40` | matches `sv_fps 40` of the cup profile |
| `rate IN 25000 45000`, `cl_maxpackets IN 100 125`, `com_maxfps IN 40 250` | fair, stable netcode (values from `legacy1.config`); note `com_maxfps 0` (unlimited) becomes 40 |
| `cl_timenudge EQ 0` | negative nudge extrapolates other players |
| `cl_packetdup GE 1` | v0.23.0: `0` sends each movement command only once; on a lossy line the server misses commands and the player warps (harder to hit). `1` is the engine default, the engine caps it at 5, higher values only cost the player's own upload, so a lower bound is enough (`GE` is also shorter than `IN 1 5` in the byte budget) |
| `cl_freelook EQ 1`, `cl_yawspeed EQ 0`, `cl_pitchspeed EQ 0` | blocks keyboard-turn scripts (instant 180° turns) |
| `m_pitch OUT -0.015 0.015` | tiny vertical sensitivity damps recoil; inverted mice (negative values) stay allowed, a value inside the band becomes about `0.0151` |
| `m_yaw IN -0.022 0.022` | stops turn-macro sensitivities |
| `cg_autoAction WB 1` | every client records a demo of each match (evidence for disputes); other `cg_autoAction` bits stay the player's choice |

Size: 31 rules, **654 bytes** of `CS_SVCVAR` (limit 1024); v0.22.0 and
earlier: 30 rules, 633 bytes (without `cl_packetdup`).

## Gotchas when editing or adding rules

- **0 means "no bound" in `IN` and `OUT`.** `IN 0 1` does not stop `-1`.
  Whenever a bound would be 0, use `GE` / `LE` instead (as `cg_shadows`
  does).
- **Byte limit.** The whole set is one info string of at most 1024
  bytes. ETLegacy's `sv_cvar` warns near the limit (`sv_cvar: WARNING
  client cvar rules use <n> of 1024 bytes ...`) and **drops** a rule
  that does not fit (`sv_cvar: WARNING rule for <cvar> dropped ...`)
  instead of silently breaking the whole set. Combining this file with
  a full ETLegacy competition `.config` (30–38 rules of its own) can hit
  the limit.
- `EQ` compares strings: write the value exactly as the engine stores
  its default (`0.5`, not `.5`).
- Values cannot contain spaces.
- Only cvars that exist in ETLegacy. Vanilla-era cvars (`r_ati_*`,
  `r_nv_*`, `r_depthbits`, ...) produce false violations on ETLegacy
  clients.
- To customise, do not edit the file in the pk3 (that changes the pk3
  checksum every client has to match). Copy its `sv_cvar` lines into a
  `.config` `init` block (`g_customConfig`) and run the cup profile with
  `vanguard_cup_cvarrules 0`, or `exec` your own copy from the homepath
  by hand.

## Verified on the test rig (v0.8.1)

Cup profile, one client, 6 bots: `CS_SVCVAR` 633 bytes / 30 rules;
`cg_fov 150`, `cl_timenudge -20`, `cl_yawspeed 300`, `m_pitch 0.005`,
`com_maxfps 0`, `rate 5000`, `cg_autoAction 0`, `cl_freelook 0`,
`cg_shadows 2`, `r_drawworld 0` were all set back within a frame
(`r_mapOverBrightBits 3` / `r_subdivisions 50` stay latched until
`vid_restart`, as described). The rules were still active after a map
change (`oasis` → `battery`) and after `map_restart`;
`vanguard_cup_cvarrules 0` left only `defaultpublic.config`'s 4 rules.
The budget warning and the drop warning fired as described.
