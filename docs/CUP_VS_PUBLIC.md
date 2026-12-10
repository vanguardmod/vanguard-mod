# Cup vs Public — Netcode Profile

## vg_fun Master Mode

VanguardMod's primary mode-switch is `vg_fun` (since v0.7.0). It
controls whether `vg_fun_*` sub-cvars are locked to cup-defaults
or unlocked for public-server tuning.

See `docs/VG_FUN_MODE.md` for the full specification + feature
roadmap.

The cup-vs-public netcode divergences documented below (sv_fps,
g_pronedelay, lag-comp, Pterodactyl gotcha) are **independent of
`vg_fun`** — they live in the netcode profile system from
Phase 7.2 (`vanguard_netcode_profile`) and apply to all modes.

Future feature divergences (Falldamage in v0.7.1, etc.) will be
gated by `vg_fun=1` and documented in this file as they ship.

---

VanguardMod ships a single cvar that swaps the server between
"cup-grade" and "public-grade" netcode tuning without touching
`server.cfg`:

```
set vanguard_netcode_profile "cup"     // tournament / scrim
set vanguard_netcode_profile "public"  // pub server (default)
set vanguard_netcode_profile "custom"  // hands-off, admin owns it
```

The cvar is `CVAR_LATCH | CVAR_ARCHIVE | CVAR_SERVERINFO`:

  - **Latched** — locked for the map lifetime. Change requires a
    map restart. By design (no mid-match drift between regimes).
  - **Archived** — persists in `etconfig_server.cfg`, no need to
    re-set after server restart.
  - **Serverinfo** — published to clients on connect; future
    cgame work will surface the profile in HUD / disclaimer copy.

## What each profile does

| Setting | `public` (default) | `cup` | `custom` |
|---|---|---|---|
| `sv_fps` | engine default (20) | 40 | untouched |
| `g_antilag` | engine default (1) | re-assert 1 | untouched |
| `g_antiwarp` | engine default (1) | re-assert 1 | untouched |
| Client cvar rules (v0.8.1) | none | 31 rules (30 before v0.23.0) from `configs/vanguard_cvarrules_cup.cfg`, re-applied every map; off with `vanguard_cup_cvarrules 0` ([`CVAR_RULES.md`](CVAR_RULES.md)) | none |
| Behaviour vs v0.4.x | byte-identical | competitive tuning | admin-owned |

For the **`cup`** profile, each cvar is set via `trap_Cvar_Set`
and verified by reading back through `trap_Cvar_VariableIntegerValue`.
The verify-after-set pattern catches the Pterodactyl edge case
(see "Pterodactyl gotcha" below).

For **`public`**, nothing changes — same behaviour any v0.4.x
server has today. Default value chosen so existing servers can
upgrade to v0.5.0 with zero config edits.

For **`custom`**, the apply path is also a no-op — VanguardMod
deliberately doesn't touch sv_fps / g_antilag / g_antiwarp. The
admin's `server.cfg` is authoritative, and the profile flag in
serverinfo signals "this server is hand-tuned" to anyone who's
looking.

## Phase 6 lag-comp covers multi-region damage automatically

A frequently asked question coming into Phase 7.2 was whether
ETLegacy's lag-compensation rewinds the per-bone animation state
needed by the multi-region `mdx_hit_test` damage path, or whether
it only rolls back player-origin and leaves the bone calculations
running off current-frame data (which would mis-credit hits on
laggy clients).

**It rewinds the bone state.** `G_StoreClientPosition`
(`g_antilag.c:125-188`) captures, per server tick per client:

  - origin / mins / maxs / viewangles
  - eFlags / pm_flags / viewheight / groundEntityNum
  - **the full torsoFrame state** (frame, oldFrame, frameModel,
    oldFrameModel, frameTime, oldFrameTime, yawAngle,
    pitchAngle, yawing, pitching, animation->movetype)
  - **the full legsFrame state** (same set)

`G_AdjustSingleClientPosition` (`g_antilag.c:196-486`) lerps the
continuous fields and snaps the discrete fields back to either of
the two markers bracketing the requested historical time, then
calls `trap_LinkEntity` to make the engine notice. By the time
`G_Damage`'s multi-region branch reads `ent->torsoFrame.*` /
`ent->legsFrame.*` (via `mdx_gentity_to_grefEntity`,
`g_mdx.c:298-349`), those fields are the historical values,
and `mdx_calculate_bone_lerp` walks the historical pose.

So **no Phase 7.2 work was needed** for that question. Both `cup`
and `public` (and `custom`) inherit the same lag-comp behaviour
the multi-region damage pipeline has been getting correctly since
v0.3.3 — the question only existed because nobody had traced the
chain end-to-end before.

## Caveats and tradeoffs

### Lag-comp history window shrinks at higher sv_fps

`MAX_CLIENT_MARKERS = 40` (`g_local.h:912`) — a fixed-size circular
buffer of historical client states. The buffer covers
`MAX_CLIENT_MARKERS / sv_fps` seconds of rewind history:

  - At `sv_fps = 20` (public default): **2 seconds** of history.
  - At `sv_fps = 40` (cup): **1 second** of history.

For typical cup pings (30–80 ms one-way → 60–160 ms round-trip,
i.e. ≤80 ms server-time deficit), 1 second of history is 12–33×
the rewind distance the antilag actually requests. Even tournament-
edge 200 ms pings (rare on cup servers, but accepted) need ~100 ms
of history — still 10× margin. The buffer would only **clip** at
roughly 500 ms ping, where the player is unplayable on networking
merits regardless of antilag.

This is an **explicitly accepted limitation in v0.5.0**, not a
deferred concern. No realistic cup-play scenario exercises the
clip. If a future live-test ever surfaces clipping symptoms (a
player reports hits visibly on-target but not registering), the
fix is a one-line bump of `MAX_CLIENT_MARKERS` to 80 (= 2 s
history at sv_fps 40):

```diff
-#define MAX_CLIENT_MARKERS 40
+#define MAX_CLIENT_MARKERS 80
```

The constant feeds modular arithmetic across `g_antilag.c`
(circular ring traversal in `G_AdjustSingleClientPosition`,
`G_StoreClientPosition`'s `topMarker` advance), so the change
wants its own validation pass — would land under a Phase 7.2.1
follow-up ticket if needed, not pre-emptively in v0.5.0.

### Animation timing comment in bg_pmove

`bg_pmove.c:5458` carries a TODO from upstream:

```c
// in reality, this should be split according to sv_fps,
```

The comment is about animation-frame timing math that was
historically only validated at `sv_fps = 20`. Most ETLegacy cup
servers run at `sv_fps = 40` in production with no observable
animation issues, so the comment is likely a latent issue with no
real bug behind it. Flagged here in case a future cup live-test
turns up an animation glitch that traces to it.

### ETLegacy issue #1637 — sv_fps 40 mechanics caveats

The ET engine has mechanics hardcoded for the 50ms tick (`sv_fps 20`).
At `sv_fps 40` (25ms tick) the following are known to misbehave per
[etlegacy/etlegacy#1637](https://github.com/etlegacy/etlegacy/issues/1637):

  - **Cv-ops disguise theft** — disguise grab range and timing window
    shift; some grabs that work at sv_fps 20 fail at sv_fps 40.
  - **Flamer max range** — flame-tick scaling means the visual flame
    reaches further than the damage hitbox at sv_fps 40.
  - **Script_movers** — map-script-driven movers (doors, lifts on some
    custom maps) timed against 50ms ticks may de-sync.
  - **Pause timer** — match-pause countdown skews against wall-clock
    time at sv_fps 40.

**Mitigation in cup play:** match-rules typically forbid disguise theft
in critical situations and use referee-managed pauses, sidestepping
the worst issues.

**If your cup ruleset requires strict sv_fps 20:** the canonical
escape hatch is the `custom` profile (see "Pterodactyl gotcha" below
for the same `set sv_fps … + profile custom` pattern). A future
`cup-strict` profile (sv_fps 20 baseline) may ship in v0.7.x if
cup-tester feedback demands it.

### Pterodactyl gotcha

Some managed-hosting providers (most prominently Pterodactyl) lock
certain engine cvars at the engine layer and silently drop
`trap_Cvar_Set` calls on them. If the cup-preset apply hits this,
the server log will show:

```
VG_Netcode: WARNING sv_fps set to 40 but engine reports 20 —
host may lock the cvar. Set in server.cfg and switch profile to
"custom" to avoid this warning.
```

The remedy on a locked-cvar host is the documented escape hatch:

1. Set `sv_fps 40` (and `g_antilag 1`, `g_antiwarp 1`) directly in
   `server.cfg` — these the engine accepts as part of normal cvar
   loading.
2. Set `vanguard_netcode_profile "custom"` — VanguardMod stops
   trying to set the cvars itself, the WARNING goes away, and the
   profile's published serverinfo value tells observers "this
   server is hand-tuned".

`vanguard_netcode_profile = "custom"` is also the right choice for
admins who want a non-standard combination (e.g. `sv_fps 40` for
hit-detection precision but `g_antiwarp 0` because they want to
gate it via a different layer — unusual, but the profile shouldn't
override that).

### Cup profile is latched

`vanguard_netcode_profile` is `CVAR_LATCH`, so changing the value
mid-match has no effect until the next map load. This is by
design: cup organisers don't want the regime drifting between
maps in a series, let alone between rounds.

To apply a profile change, restart the map (or end the match —
the next map's `G_InitGame` re-evaluates the cvar):

```
\map oasis    // or whatever map the server is running
```

## Falldamage (v0.7.1+)

Cup-orthodox (vg_fun=0) preserves engine-default falldamage.
Fun-public (vg_fun=1) allows admin tuning via 5 sub-cvars. See
`docs/VG_FUN_MODE.md` Falldamage section for the full cvar list
+ recommended public-profile values.

| Setting | Cup-orthodox (vg_fun=0) | Fun-public recommended | ETPro Crossfire | ETLegacy legacy6 |
|---|---|---|---|---|
| Falldamage tuning | locked to engine defaults via `vg_Fun_GetInt` short-circuit | cvars unlocked, helper resolves admin values | engine defaults (no cvar surface) | engine defaults (no cvar surface) |
| `vg_fun_falldmg_dmg_10` | 10 (engine) | 8 recommended | 10 | 10 |
| `vg_fun_falldmg_dmg_50` | 50 (engine) | 40 recommended | 50 | 50 |
| `vg_fun_falldmg_gib_health` | -175 (`GIB_HEALTH` engine constant) | -300 recommended | -175 | -175 |

VanguardMod's vg_fun system makes falldamage tuning the first
divergence from upstream cup-orthodox that's enabled — and only
when `vg_fun=1` is explicitly set. Phase 7.3 audit §3.4 confirmed
no cup-mod tunes falldamage; v0.7.1 keeps cup-mode aligned with
that, and only opens tuning on the public-mode side.

## Double-Jump (v0.7.2+)

Cup-orthodox (vg_fun=0) preserves engine-default single-jump.
Fun-public (vg_fun=1 + vg_fun_doublejump=1) enables a second
mid-air jump. See `docs/VG_FUN_MODE.md` Double-Jump section for
the full cvar list.

| Setting | Cup-orthodox (vg_fun=0) | Fun-public recommended | ETPro Crossfire | ETLegacy legacy6 |
|---|---|---|---|---|
| Double-jump | disabled (engine single-jump) | enabled when vg_fun=1 + doublejump=1 | disabled | disabled |
| Default 2nd-jump height | N/A | 270 (= JUMP_VELOCITY, same as ground) | N/A | N/A |
| Class restrictions | N/A | 0 (all) by default | N/A | N/A |
| Stamina cost | N/A | 0 (no cost) by default | N/A | N/A |

VanguardMod's vg_fun system makes double-jump opt-in only.
Cup mode is byte-identical to upstream — no double-jump
mechanic exposed at the server level. Phase 12 audit §3 chose
in-place modification of `PM_CheckJump` (Option A) and `pm_flags`
bit 128 (`PMF_VG_DOUBLEJUMPED`) — single function changed,
~30 LoC addition, prediction-safe via `vg_pm_cvar_int`
helper that uses `trap_Cvar_VariableStringBuffer` (available
in both cgame + qagame).

## Throwing knives (v0.9.0)

Cup-orthodox (vg_fun=0) has no throwing knife: `vg_fun_throwknives`
is locked to its cup default 0 by `vg_Fun_GetInt`, the server answers
`vg_throwknife` with "disabled", and our cgame leaves `weapalt` with
the knife on its stock behaviour (it reads `vg_fun` from `CS_VG_FUN`).
Fun-public (vg_fun=1 + vg_fun_throwknives=1) enables it. See
`docs/VG_FUN_MODE.md` Throwing knives section.

| Setting | Cup-orthodox (vg_fun=0) | Fun-public default | ETPro Crossfire | ETLegacy legacy6 |
|---|---|---|---|---|
| Throwing knives | disabled (locked) | off until `vg_fun_throwknives 1` | none | none |
| Knives per life (`_count`) | N/A | 3 | N/A | N/A |
| Damage per hit (`_damage`) | N/A | 50 (+ hitbox region multiplier) | N/A | N/A |
| Launch speed (`_speed`) | N/A | 1500 u/s, gravity arc | N/A | N/A |
| Classes (`_classes`) | N/A | 0 = all | N/A | N/A |
| Lifetime on the ground (`_lifetime`) | N/A | 30 s after the throw | N/A | N/A |

## Movement: `g_pronedelay`

| Setting | VanguardMod (v0.6.1+) | ETPro `b_pronedelay` | ETLegacy legacy6 |
|---|---|---|---|
| `g_pronedelay` | **1** (TOGGLE bit, 1750ms unprone lock) | 1 (1750ms unprone lock) | 3 (TOGGLE + JUMP-block) |

**As of v0.6.1:** `defaultpublic.config` sets `g_pronedelay 1` to
match ETPro Cup orthodoxy. Previously (v0.6.0 and earlier) the
default was `0` (750ms gate, no jump block) which was softer than
every cup-mod listed in the Phase 7.3 audit.

`g_pronedelay` is a bitfield, not a duration:

  - bit 0 (`+1`) — `PRONEDELAY_TOGGLE`: 1750ms unprone lock instead
    of the default 750ms gate. ETPro convention.
  - bit 1 (`+2`) — `PRONEDELAY_JUMP`: blocks prone for 850ms after a
    jump, preventing prone-spam exploits.

If your server prefers the stricter ETLegacy `legacy6` ruleset,
override in your `server.cfg`:

```
set g_pronedelay 3
```

This activates both bits (TOGGLE + JUMP-block). Phase 7.3 audit §3.2
covers the cross-mod comparison.

## Verifying the active profile

Three places to check:

1. Server console at map start:

   ```
   VG_Netcode: profile=cup
   VG_Netcode: applying "cup" preset (sv_fps 40, g_antilag 1,
   g_antiwarp 1)
   VG_Netcode: applied sv_fps=40
   VG_Netcode: applied g_antilag=1
   VG_Netcode: applied g_antiwarp=1
   ```

2. From rcon:

   ```
   \rcon vanguard_netcode_profile
   "vanguard_netcode_profile" is:"cup" default:"public"
   ```

3. From any connected client (via `serverinfo`):

   ```
   \serverinfo
   ... vanguard_netcode_profile : cup ...
   ```

## Recommended cup configuration

`etmain/configs/vanguard_competitive.cfg` already locks down the
dev-mode visualisation and forces `sv_pure 1` and (since the release
after v0.24.1) `sv_wh_active 1`, the engine's server-side wallhack
culling. With v0.5.0 it
reduces to one additional line:

```
set vanguard_netcode_profile "cup"
```

Running `\exec configs/vanguard_competitive.cfg` followed by a
map restart applies the full cup posture. Since v0.8.1 that includes
the client cvar rules (`vanguard_cup_cvarrules 1` is the default), see
[`CVAR_RULES.md`](CVAR_RULES.md).

## Pause cooldown

ETLegacy limits team pauses by count (`match_timeoutcount`, per team
and match) and length (`match_timeoutlength`). Since v0.23.0
`vg_pause_cooldown` adds a minimum time between two pauses of the
same team:

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_pause_cooldown` | `0` | `0`-`3600` s (larger values are clamped) | after a pause called by a team has ended, that team cannot call `pause` again for this many seconds; `0` = off |

- The time counts from the moment play resumes ("FIGHT!"), not from
  the `unpause` command.
- Per team: the other team may still pause (a crash on their side
  must not wait for the opponent's cooldown).
- A refused pause costs no timeout. The player sees "Your team paused
  recently. It can pause again in N seconds." in English or German.
- Referee and rcon pauses (`ref pause`) are never blocked and start
  no cooldown.
- The cooldown is level state: a new map or `map_restart` (stopwatch
  halves) starts without one, like ETLegacy's timeout counter.
- Like the `match_*` cvars it is reset to its default when a `.config`
  is loaded, so a config sets its own value (`vanguard6` uses 60).

Code: `src/game/g_vg_pause.c` (decision, unit test
`tests/pause/run_tests.sh`), `G_pause_cmd` in `g_cmds_ext.c`,
`G_delayPrint` in `g_match.c`.

## Knife round

Since v0.24.0 `vg_kniferound 1` plays a knife-only round before the
match; the team that wins it chooses its side. Off by default, cup and
fun mode alike. It is built into ETLegacy's warmup, so ready-up,
referees, pauses and stopwatch keep working as they are:

1. Warmup: when everybody is ready (`/ready`, or `ref allready`), the
   server starts the knife round instead of the match countdown
   (`map_restart` into warmup: everybody spawns fresh).
2. A 6-second countdown (no damage), then "FIGHT!": every player has
   only the knife (Allies: the Ka-Bar). Only knife hits between the two
   teams count, whatever `match_warmupDamage` says; no team damage,
   no mounted guns, no respawn. Players who join late watch.
3. The last team standing wins. When `vg_kniferound_time` runs out,
   the team with more players standing wins, then the one with more
   health left, then a coin toss.
4. The winners choose with `/side` (any team member, the first valid
   command counts): `stay`, `swap`, `axis`, `allies`, `attack` or
   `defence`. `attack` / `defence` need a map with a defending side
   (the map's objective info); on other maps only the first four work.
   Without a choice in `vg_kniferound_choosetime` seconds
   `vg_kniferound_default` applies.
5. Teams are swapped if needed, warmup restarts, players `/ready`
   again (the second ready-up is the "everybody on the right side with
   the right class" signal). Then the normal match countdown runs.

One knife round per match: stopwatch round 2, a stopped countdown and
`ref restart` do not start another one; a new map does. It runs only
in objective, stopwatch and campaign game types, with `g_doWarmup 1`,
and not while a VanguardMod game mode (`vg_mode`) is selected.
Timeouts (`pause`) are not spent during it: it runs in warmup.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_kniferound` | `0` | `0`/`1` | `1` = knife round before the match |
| `vg_kniferound_time` | `120` | `0`, `10`-`600` s | fight time limit; `0` = until one team is out |
| `vg_kniferound_choosetime` | `30` | `5`-`300` s | time for `/side` |
| `vg_kniferound_default` | `stay` | `stay`, `swap`, `axis`, `allies`, `attack`, `defence` | side when nobody chose in time |

Referee / rcon: `ref kniferound` (status), `ref kniferound start`
(start now, in warmup), `ref kniferound skip` (no knife round for this
match), `ref kniferound cancel` (stop it, back to warmup),
`ref kniferound winner axis|allies` (decide the fight),
`ref kniferound side <choice>` (choose for the winners).

## Map veto

Since v0.24.0 a map veto decides the maps of a match in warmup: the
teams ban and pick from `vg_veto_pool` in turns, the server then
changes to the first map and keeps `nextmap` pointing at the series.

- Start: a referee with `ref veto start [format]`, or (with
  `vg_veto 1`) both teams with `/veto start` (one player of each team).
- Turn: `/veto <map>` by any member of the team whose turn it is
  (ETLegacy has no team captains; the first valid command counts, so
  agree in team chat first, like with `/ready`). A unique part of the
  name is enough (`/veto gold`). `/veto ban <map>` and
  `/veto pick <map>` check the step type too. `/veto` or
  `/veto status` shows the state.
- A step that runs out of time (`vg_veto_time`) takes a random free
  map. `ref veto skip` does the same at once; `ref veto <map>` acts for
  the team whose turn it is.
- Formats (`vg_veto_format`): `bo1` = bans until one map is left;
  `bo3` / `bo5` (any odd `boN` up to `bo9`) = up to two bans, then
  N-1 picks, then bans; the last map left is the decider. Or an
  explicit sequence of `b` and `p` with one step less than the pool
  has maps (`bbppb`, also `b-b-p-p-b`). The teams alternate,
  `vg_veto_first` begins.
- Result: picks in order + decider. 10 seconds after the last step the
  server changes to the first map (unless it is already running). Each
  series map is played as one match (stopwatch: both rounds,
  `nextmap` is `map_restart 0` between them), then the server changes
  to the next one. After the last map's match the server restores the
  `nextmap` it had before the veto (`Veto series finished`). A map
  change by hand (`map`, a vote) to a map outside the series ends the
  series; `ref veto clear` ends it too.
- Maps of the pool the server does not have are left out with a
  message; at least two maps must remain (at most 16).
- While a veto runs, `/ready` and the match countdown wait.
- HUD: a panel on the right side shows the pool with bans, picks and
  the decider, whose turn it is and the step timer; in warmup a line
  shows the series position.
- The running veto and the series survive map changes and restarts
  (read-only cvars `vg_veto_progress`, `vg_veto_series`,
  `vg_veto_seriespos`, `vg_veto_savednext`).

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_veto` | `0` | `0`/`1` | `1` = players may start a veto (`/veto start` by both teams); referees always can |
| `vg_veto_pool` | empty | 2-16 map names, separated by spaces | the maps of the veto |
| `vg_veto_format` | `bo1` | `bo1`, `bo3`, `bo5`, ..., `bo9`, or a `b`/`p` sequence | ban / pick order |
| `vg_veto_time` | `30` | `0`, `10`-`300` s | time per step; `0` = no limit |
| `vg_veto_first` | `random` | `random`, `axis`, `allies` | team that begins |

Referee / rcon: `ref veto status`, `ref veto start [format]`,
`ref veto stop` (= `cancel`, abort the running veto), `ref veto skip`,
`ref veto clear` (end the series), `ref veto <map>` /
`ref veto ban|pick <map>`.

All knife round and veto settings are reset to their defaults when a
`.config` is loaded, like the `match_*` cvars. ETLegacy loads the
active config again on every map and `map_restart`, so with a config
active a value set by rcon lasts only until then: put league values
into the config. A running knife round or veto series is not affected.
Log lines: `VG_Knife: ...` and `VG_Veto: ...` in the server log.

Code: `src/game/bg_vg_cup.c` (rules, unit test
`tests/cup/run_tests.sh`), `src/game/g_vg_cup.c` (game glue),
`src/cgame/cg_vg_cup.c` (HUD).

## 6on6 config

`etmain/configs/vanguard6.config` (in the mod pk3, since v0.23.0) is a
6on6 stopwatch config in the ESL / ClanBase style. Load it with `rcon
ref config vanguard6`, `set g_customConfig "vanguard6"` in server.cfg
or `callvote config vanguard6`; it restarts the map once.

It is ETLegacy's `legacy6.config` (based on the ETPro global 6on6
config) with these differences - everything else, including all map
blocks, is identical:

| Setting | `legacy6` | `vanguard6` | Why |
|---|---|---|---|
| Client cvar rules | `sv_cvarempty` + 38 own rules | the cup set (`configs/vanguard_cvarrules_cup.cfg`, 31 rules) + the 6 `legacy6` rules it lacks = 37 rules, 788 bytes | both sets together would exceed the 1024-byte `CS_SVCVAR` budget; the vanilla-only rules (`r_ati_*`, `r_nv_*`, `r_clamptoedge`, `r_ext_ATI_*`, `r_depthbits`) do not exist in ETLegacy |
| `IN 0 1` rules | `cg_simpleItems`, `r_flares` | `LE 1` | a 0 bound in `IN` is ignored ([`CVAR_RULES.md`](CVAR_RULES.md)) |
| `r_drawfoliage` | `EQ 0` on radar | `EQ 1` everywhere (cup set) | the cup set is applied after the config on every map |
| `vanguard_netcode_profile` | - | `cup` | `sv_fps 40`, `g_antilag 1`, `g_antiwarp 1` re-asserted every map |
| `vg_fun` / `vg_mode` | - | `0` / empty | no fun features, plain stopwatch |
| `vg_pause_cooldown` | - | `60` | see [Pause cooldown](#pause-cooldown) |
| `team_maxplayers` | `0` (no limit) | `6` | six per team |
| Knife round / map veto (v0.24.0) | - | knife round off; veto pool and `bo1` set, `vg_veto 0` | the referee runs the veto (`ref veto start`); see [Knife round](#knife-round), [Map veto](#map-veto) |
| `sv_wh_active` | engine default `0` | `1` | server-side wallhack culling: players a client cannot see are not sent, so a wallhack has nothing to draw; recommended on competitive servers |
| `g_log` | `legacy6.log` | `vanguard6.log` | |

`vanguard_netcode_profile` and `vg_fun` are latched and therefore
`set`, not `setl`: `setl` compares the current value, sees the latched
difference before the map restart and unloads the config ("external
manipulation"). Verified on the test rig: after `ref config vanguard6`
the server runs stopwatch with `sv_fps 40` and the cup client cvar
rules from `configs/vanguard_cvarrules_cup.cfg` (37 rules, 788 bytes),
and keeps all of it after a map change.

## Reference

- Phase 7.2 audit: `docs/notes/PHASE_7_2_AUDIT.md`
- Phase 7.3 audit: `docs/notes/PHASE_7_3_AUDIT.md`
- ETLegacy issue #1637: <https://github.com/etlegacy/etlegacy/issues/1637>
- ETPro Crossfire/EuroCup configs: `b_pronedelay 1` in `global1.config` + `global6.config`

---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)  
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
