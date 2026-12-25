# VanguardMod vg_fun Mode

VanguardMod operates in two distinct modes via the `vg_fun` master
cvar — cup-orthodox or fun-public. This document explains how the
mode system works and what features are gated by it.

## Modes

| `vg_fun` | Mode | Behaviour |
|---|---|---|
| `0` (default) | **cup-orthodox** | All `vg_fun_*` sub-cvars locked to cup-defaults. ETPro / cup-mod-aligned values. Stats tagged as `mode=cup`. |
| `1` | **fun-public** | Sub-cvars unlocked; server admin can tune. Public-server-friendly values. Stats tagged as `mode=fun`. |

## Mode switching

`vg_fun` is `CVAR_LATCH` — changes take effect at the **next
`map_restart`**, not immediately. This protects cup-integrity: a
match cannot start in cup-mode and silently switch mid-game.

```
\rcon vg_fun 1
\rcon map_restart
```

Sub-cvars (`vg_fun_*`) are `CVAR_ARCHIVE` (no LATCH) — admins can
pre-stage tweaks anytime; they take effect on the next read once
the master is `1` after a map restart.

## Stats separation

Both modes tag stats events with `mode=cup` or `mode=fun`. The
vanguardmod.com backend renders separate leaderboards per mode
(cup board and fun board; matches arrive through the server-tools
`stats-shipper`, see "Player GUID hashes in games.log" below).

This means cup-stats and fun-stats are **never mixed** —
cup-integrity of the leaderboard is preserved regardless of how
many fun-mode servers exist.

Tagged log lines (v0.7.0):

- `Kill: ... mode=<cup|fun>` — primary stats event
- `ClientConnect: ... mode=<cup|fun>` — session bookend
- `ClientDisconnect: ... mode=<cup|fun>` — session end
- `WeaponStats: ... mode=<cup|fun>` — per-player weapon dump
- `InitGame: ... mode=<cup|fun>` — server session bookend

A future stats endpoint can retroactively reconstruct per-mode
totals from any log file produced by v0.7.0+.

### Player GUID hashes in games.log

Since v0.15.0 every mode (cup and fun) writes one line per player that
ties the client slot to the player's GUID hash:

```
VG_Player: client=<n> guid=<64 lower-hex|bot|-> team=<axis|allies|spectator>
```

- **When:** at every `ClientBegin` (map start, late join, team change:
  ETLegacy runs ClientBegin again after a team switch, so the latest
  line has the current team), and once for every connected client at
  the start of the intermission (the final roster, even for a tool
  that started reading mid-map).
- **`guid`:** the guid_sha256 of the cl_guid, the same value
  `/vg_link` and the dog-tag stats block report and the
  website stores as `players.guid`. `bot` for bots, `-` without a valid
  cl_guid. The raw cl_guid and the IP are never logged.
- **Why:** stats tools (the server-tools `stats-shipper`, which sends
  finished matches to vanguardmod.com) need a stable player id for
  cup matches too. Before this line only the dog-tag block carried a
  hash, which exists only in fun mode with `vg_fun_dogtags 1`.
- **Stable contract:** fixed field order, no name in the line (names
  come from `ClientUserinfoChanged`). Every field is whitelisted by
  `vg_Link_FormatPlayerLine` (`src/game/g_vg_link_core.c`, unit test
  `tests/vg_link/test_vg_link.c`): anything else becomes `-` /
  `spectator`, a slot outside 0..63 writes nothing.

Right after the intermission roster one result line follows:

```
VG_Match: winner=<axis|allies|draw>
```

It is the winner the debriefing shows (`CS_MULTI_MAPWINNER`, set by
the map script; never guessed from scores). `draw` = no winner set.
Why: games.log names the winner only for some exits (LMS, surrender);
an objective map ending with `Timelimit hit.` or `Wolf EndRound.` did
not log it, so the website could not count wins. Mapping:
`vg_Link_WinnerName` (unit-tested in `tests/vg_link`).

## Anti-cheat universality

The global ban list and any anti-cheat add-on apply on **both** modes.
Fun-mode is for relaxed gameplay tunings, **not** for relaxed
enforcement.

## Server console commands

- **`vg_status`** — prints current vg_fun mode + registered
  features + cup-defaults

  Example output (cup mode, foundation only):

  ```
  ========================================================
    VG_FUN STATE
  --------------------------------------------------------
    Master:           vg_fun = 0 (cup)
    Registered:       0 sub-cvars
      (none — v0.7.0 foundation only; v0.7.1 adds first feature)
  ========================================================
  ```

  Example output (fun mode with v0.7.1 Falldamage registered):

  ```
  ========================================================
    VG_FUN STATE
  --------------------------------------------------------
    Master:           vg_fun = 1 (fun)
    Registered:       5 sub-cvars
      vg_fun_falldmg_dmg_10                (cup-default: 10)
      vg_fun_falldmg_dmg_15                (cup-default: 15)
      vg_fun_falldmg_dmg_25                (cup-default: 25)
      vg_fun_falldmg_dmg_50                (cup-default: 50)
      vg_fun_falldmg_gib_health            (cup-default: -175)
  ========================================================
  ```

## Feature roadmap

vg_fun is **infrastructure only** in v0.7.0 — no features yet gate
on it. The first vg_fun-controlled feature ships in v0.7.1:

| Version | Feature | Status |
|---|---|---|
| v0.7.0 | Foundation (master cvar, helper API, status command, banner integration, stats tagging) | shipped |
| v0.7.1 | Falldamage profile (Phase 8.0b): `vg_fun_falldmg_dmg_10/15/25/50`, `vg_fun_falldmg_gib_health` | shipped |
| v0.7.2 | Double-jump (`vg_fun_doublejump_*`); airborne fix v0.7.2.4, cgame prediction via `CS_VG_FUN` v0.7.2.5 | shipped |
| v0.7.3 | Falldamage Tier 2 (`vg_fun_falldmg_delta_*`, `vg_fun_falldmg_kb_*`) | shipped |
| v0.7.4 | Fast-reload (`vg_fun_fastreload_multiplier`) | shipped |
| v0.9.0 | Throwing knives (`vg_fun_throwknives_*`) | shipped |
| v0.10.0 | Feature pack: shove, goomba, weapon wars, headshot-only, instagib, infinite sprint, low gravity, regeneration, knockback, body dragging (see below) | shipped |
| v0.11.0 | Map settings for mappers (worldspawn keys / `maps/<mapname>.vgfun`, `vg_fun_mapsettings`) and free gravity (`vg_fun_gravity`), see [For mappers](#for-mappers) | shipped |
| v0.13.0 | Play dead, poison syringes, dog tags, wounded players slower ([group D](#play-dead-poison-syringes-dog-tags-hurt-speed-v0130)) | shipped |
| v0.13.0 | Group C: kill announcements, killer info, fear, instant spawn, infinite ammo, no charge cost, crazy gravity, damage XP, skill carry-over, see [Sprees, insanity, ...](#sprees-insanity-crazy-gravity-fear-xp-v0130) | shipped |
| v0.14.0 | Own dog tag and clip models, poison vignette, eleven more weapon wars, missile / mortar / killer cams, `!war` / `!insanity`, Venom rotary gun (once its assets are installed) | shipped |
| v0.15.0 | Trip mines (`vg_fun_tripmines*`): engineers mount a mine on a wall, a wire spans the corridor, enemies set it off, see [Trip mines](#trip-mines-v0150); dog tags in the scoreboard, +stats and awards | shipped |
| v0.16.0 | Hide 'n Seek (`vg_fun_hns*`): rounds of hiding and seeking, blind seekers, infection, taunts, see [Hide 'n Seek](#hide-n-seek-v0160); trip mines engineer only, landmine key and limbo tag | shipped |
| v0.17.0 | Trip mines are armed with the pliers like a landmine (`vg_fun_tripmines_pliers`, default 1), see [Arming with the pliers](#arming-with-the-pliers-v0170) | shipped |
| v0.17.1 | Hide 'n Seek hider cam (`vg_fun_hns_hidecam*`, F5) and visibility meter, see [Hider cam](#hider-cam-and-visibility-meter-v0171) | shipped |
| v0.18.0 | Game-mode framework (`vg_mode`, `!mode`, `callvote mode`, shared mode HUD, `VG_Mode:` stats line); Hide 'n Seek is its first mode `hns`, Gun Game (`gungame`: weapon ladder race, knife steal, 15 `vg_mode_gungame_*` cvars) the second, see [GAME_MODES.md](GAME_MODES.md). Next modes: Last Man Standing, Trickjump, Lua modes | shipped |
| v0.20.0 | Zombie (`zombie`, the third mode): infection rounds, patient zero, knife-only zombies with more health / speed / jump and a green tint, humans without respawn, last-human alert, winner banner, XP, 19 `vg_mode_zombie_*` cvars, `VG_Zombie:` log lines; see [GAME_MODES.md](GAME_MODES.md#zombie) | shipped |
| v0.21.0 | Trickjump (`trickjump`, the fourth mode): no damage, timed runs over a course of start / finish / checkpoint zones (`/vg_tj_zone`, stored per map), splits against PB and server record, records per course in `fs_homepath`, `/save` `/load` `/tjreset` `/tjtop`, HUD timer + speed meter, zone outlines, 16 `vg_mode_trickjump_*` cvars, `VG_Trickjump:` log lines, bots off by default; see [GAME_MODES.md](GAME_MODES.md#trickjump) | shipped |
| v0.21.0 | Last Man Standing (`lms`): no respawn within a round (`_lives`), free-for-all or team variant, rising hurry-up damage, winner banner, XP, 16 `vg_mode_lms_*` cvars, `VG_LMS:` log lines; 1v1 Duel (`duel`): two players fight, the others queue with `/duel` (`/leave`), first to N round wins, winner stays or both rotate, equal loadout, 13 `vg_mode_duel_*` cvars, `VG_Duel:` log lines; see [GAME_MODES.md](GAME_MODES.md#last-man-standing) | shipped |
| v0.22.0 | One in the Chamber (`oitc`, built in; before only the Lua example): free-for-all rounds, knife and one pistol bullet, a pistol hit kills (optional headshot-only), a kill gives the bullet back, lives per round, clock winner by lives then kills, Last Man Standing's round machine and hurry-up reused, bots hold the pistol when loaded and the knife when empty, 17 `vg_mode_oitc_*` cvars, `VG_OITC:` log lines; see [GAME_MODES.md](GAME_MODES.md#one-in-the-chamber) | shipped |
| v0.25.0 | Juggernaut (`juggernaut`): one buffed player wears the crown, whoever kills him inherits it, score per second held and per kill, 12 `vg_mode_jug_*` cvars, `VG_Jug:` log lines; vote and admin buttons since the Freeze Tag build; see [GAME_MODES.md](GAME_MODES.md#juggernaut) | dev |
| v0.25.0 | Freeze Tag (`freezetag`): team rounds on Last Man Standing's round machine, a killed player is frozen (ET's wounded state, held down; explosives cannot gib him) and his team mates thaw him by standing next to him (3 s, faster with more thawers, decays when nobody is near), medic syringe boosts the bar, auto-thaw after 90 s, sudden death in the last 60 s, the team with nobody standing loses the round, best of 9; ice tint, thaw bar, markers for every class, orbit camera; 35 `vg_mode_ft_*` cvars, `cg_vgFtHud` / `cg_vgFtCam`, `VG_FT:` log lines; vote page third GAME MODE row and admin FUN button; see [GAME_MODES.md](GAME_MODES.md#freeze-tag) | dev |
| v0.25.0 | Blueprint (`blueprint`): two teams race to build a five-stage structure (Frame, Walls, Power coupling, Antenna, Power-on) at their own build site; salvage comes from one contested Foundry (capture meter, +1 per 10 s into a stock of 6, catch-up for the trailing owner) and from kills of the leading team's players (catch-up salvage, `_killdropmode`), and is carried on foot (3 at most; a downed carrier keeps it when revived, drops it in limbo; piles anybody can take); engineers build with the pliers (charge bar, faster with more engineers and field-ops supply), an enemy satchel or dynamite knocks a site back exactly one stage (30 s shield), the power-on (arm 5 s + a 30 s defended countdown) wins at once, otherwise stages → salvage → Foundry hold time at the 20-minute clock; base spawns, 10 s respawn; per-map layouts `blueprint/<map>.vgbp` (shipped: oasis, radar, railgun, goldrush) placed in game with `/vg_bp_place`, `/vg_bp_drop`; stock pak0 models only; 65 `vg_mode_bp_*` cvars, `cg_vgBpHud`, `VG_BP:` log lines; vote page third GAME MODE row and admin FUN button (second row); see [GAME_MODES.md](GAME_MODES.md#blueprint) | dev |
| next | Team Deathmatch (`tdm`): kills win the map, by target score, clock or both; points for the objective, optional map vote; 7 `vg_mode_tdm_*` cvars; see [GAME_MODES.md](GAME_MODES.md#team-deathmatch) | dev |
| v0.7.x | XP-save (`vg_fun_xpsave_persist_across_maps`): superseded in v0.15.0 by ETLegacy's own `g_xpSaver`, which the release builds now carry (README "XP save, prestige, skill rating and Lua") | dropped |
| v0.7.x | Class modifiers (`vg_fun_classmod_*`): skill carry-over `vg_fun_classmod_carry` done in v0.13.0; max HP per class open | backlog |

## Falldamage (v0.7.1+) — first vg_fun-controlled feature

When `vg_fun 1`, the following cvars become tunable. Defaults
match cup-orthodox (engine values); recommended public-profile
values listed:

| Cvar | Cup default | Public recommended | Description |
|---|---|---|---|
| `vg_fun_falldmg_dmg_10` | 10 | 8 | Damage at "moderate fall" velocity (`EV_FALL_DMG_10`) |
| `vg_fun_falldmg_dmg_15` | 15 | 12 | Damage at "high fall" velocity (`EV_FALL_DMG_15`) |
| `vg_fun_falldmg_dmg_25` | 25 | 20 | Damage at "severe fall" velocity (`EV_FALL_DMG_25`) |
| `vg_fun_falldmg_dmg_50` | 50 | 40 | Damage at "near-death fall" velocity (`EV_FALL_DMG_50`) |
| `vg_fun_falldmg_gib_health` | -175 | -300 | Health threshold for fall-NDIE gib formula (engine: -175 = always gib on NDIE; -300 = aggressive gib-prevention) |

Public profile recommends symmetrical -20% damage scaling plus
aggressive gib-prevention. Server admins tune to taste.

### Tier 2: landing thresholds and knockback (v0.7.3+)

`PM_CrashLand` sorts every landing into a band by its impact
`delta` (≈ squared landing velocity / 10000). The band decides the
damage event above and how long the player is stunned
(`PMF_TIME_KNOCKBACK`). With `vg_fun 1` the bands are tunable:

| Cvar | Cup default | Meaning |
|---|---|---|
| `vg_fun_falldmg_delta_short` | 7 | above: "short fall" sound only, no damage |
| `vg_fun_falldmg_delta_10` | 38.75 | above: `EV_FALL_DMG_10` and horizontal velocity is cleared |
| `vg_fun_falldmg_delta_15` | 48 | above: `EV_FALL_DMG_15` |
| `vg_fun_falldmg_delta_25` | 58 | above: `EV_FALL_DMG_25` |
| `vg_fun_falldmg_delta_50` | 67 | above: `EV_FALL_DMG_50` |
| `vg_fun_falldmg_delta_die` | 77 | above: `EV_FALL_NDIE` (lethal fall) |
| `vg_fun_falldmg_kb_10` | 1000 | stun in ms for the DMG_10 band |
| `vg_fun_falldmg_kb_15` | 1000 | stun in ms for the DMG_15 band |
| `vg_fun_falldmg_kb_25` | 250 | stun in ms for the DMG_25 band (yes, shorter than its neighbours — upstream value) |
| `vg_fun_falldmg_kb_50` | 1000 | stun in ms for the DMG_50 band |

Keep the thresholds ascending (`short < 10 < 15 < 25 < 50 < die`):
the cascade is checked from `die` downwards and the first match
wins. Raising every threshold by ~20% pairs well with
`vg_fun_doublejump_height 400`, whose landings are harder.

These values are only read on the server (the landing block skips
client prediction), so they need no configstring sync.

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_falldmg_dmg_10 8
\rcon vg_fun_falldmg_dmg_15 12
\rcon vg_fun_falldmg_dmg_25 20
\rcon vg_fun_falldmg_dmg_50 40
\rcon vg_fun_falldmg_gib_health -300
```

Cup servers leave `vg_fun 0` and inherit engine defaults
unconditionally. The helper API at `vg_Fun_GetInt` short-circuits
to the cup_default when vg_fun=0, so any admin-set sub-cvar
values are silently ignored.

### Diagnostic

Set both `vg_fun 1` AND `developer 1` to see per-event damage
log lines (the qagame variable is called `g_developer`, but it is bound
to the engine cvar `developer`; there is no `g_developer` cvar):

```
VG_Falldmg: event=EV_FALL_DMG_10 dmg=8 (vg_fun=1, helper-resolved)
VG_Falldmg: event=EV_FALL_NDIE dmg=176 (vg_fun=1, helper-resolved)
```

Tuning workflow: drop from known oasis heights, observe damage
output, adjust cvar, repeat.

### Phase 8.0a regression-safety

Phase 8.0a's NULL-guard (`g_combat.c::G_Damage` v0.5.2.2 hotfix)
prevents SIGSEGV on `MOD_FALLING` with NULL attacker / point.
v0.7.1 adds tuning on top — the guard reads attacker / point /
mod, not the damage value, so new cvar values can't reach the
crash. Verified via `die -1` rcon test: 0 SIGSEGV before and
after, with vg_fun=0 and vg_fun=1.

### What's NOT in v0.7.1 (deferred)

- **Velocity threshold cvars** (`delta_short`, `delta_10`, etc. —
  6 cvars in `bg_pmove.c::PM_CrashLand`). Tier 2 in Phase 8.0b
  audit; deferred to v0.7.x because cgame + qagame share
  `bg_pmove.c` and prediction-correctness needs configstring sync.
- **PMF_TIME_KNOCKBACK durations** (4 cvars). Same prediction
  problem; deferred to v0.7.x with thresholds.
- **Lag-spike z-velocity clamp** (Phase 7.3 audit §2.5). The
  classic ET resync-spike-instant-fatal-fall bug. Deferred to
  v0.8.0 with netem testing infrastructure.
- **Class-based modifiers** (e.g. soldier-takes-less-falldamage).
  Cup-orthodox forbids — Phase 7.3 audit §3.4 confirmed every
  cup-mod treats classes identically. Deferred indefinitely.

## Double-Jump (v0.7.2+) — second vg_fun-controlled feature

When `vg_fun 1` AND `vg_fun_doublejump 1`, players can jump a
second time while airborne. Default behaviour matches engine
ground-jump (full height, no cost, all classes); admins tune
via 4 cvars.

| Cvar | Cup default | Public recommended | Description |
|---|---|---|---|
| `vg_fun_doublejump` | 0 | 1 | Master toggle for the feature |
| `vg_fun_doublejump_height` | 270 | 270 (or 200 for "lower second jump") | Vertical velocity for the second jump (engine `JUMP_VELOCITY` = 270) |
| `vg_fun_doublejump_classes` | 0 (all) | 0 or bitmask | Restrict to specific classes |
| `vg_fun_doublejump_stamina` | 0 (no cost) | 50 (drains sprint) | Sprint-bar cost per second jump (units of 100 on STAT_SPRINTTIME's 0..20000 scale) |

### Class bitmask

```
0  = all classes (default)
1  = soldier
2  = medic
4  = engineer
8  = field-ops
16 = covert-ops
```

Combine bits: `5` = soldier + engineer only.

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_doublejump 1
```

Cup servers leave `vg_fun 0` and inherit engine single-jump
behaviour unconditionally — `vg_pm_cvar_int` reads the master
gate; cup-orthodox path returns 0 and skips the entire
double-jump branch in `PM_CheckJump`.

### How the second jump works

1. Player jumps from ground (engine standard, `velocity[2] = JUMP_VELOCITY`)
2. While airborne, player can press jump once more (after release —
   the existing `PMF_JUMP_HELD` anti-spam still applies)
3. Engine's 850ms `PM_JUMP_DELAY` anti-bunnyhop cooldown is
   bypassed for the second jump only; ground-jumps still pay the
   delay (cup-orthodox bunnyhop prevention preserved)
4. `PMF_VG_DOUBLEJUMPED` flag set on the player; further jump
   presses while airborne are rejected
5. Flag cleared at the landing instant in `PM_GroundTrace`
   (transition `groundEntityNum` NONE → real entity), restoring
   the second-jump credit for next airtime

### Falldamage interaction

Higher jumps mean harder lands. Public-server admins running
`vg_fun_doublejump 1` should consider tuning
`vg_fun_falldmg_*` together for a balanced feel:

```
\rcon vg_fun_falldmg_dmg_50 35       # was 50 (cup), 40 (public-recommended)
\rcon vg_fun_falldmg_gib_health -300 # no-gib-on-fall
```

### Cup-orthodox preservation

`vg_fun=0` short-circuits double-jump entirely:

- `vg_pm_cvar_int("vg_fun", 0)` returns 0 → eligibility check
  fails immediately, byte-identical to upstream behaviour
- The 850ms `PM_JUMP_DELAY` gate stays active in the standard
  branch
- `PMF_VG_DOUBLEJUMPED` bit is never set; engine sees normal
  `pm_flags` layout
- Phase 6 multi-region hitbox + Phase 7 strict-mode + Phase 8.0a
  NULL-guard untouched (movement layer is independent)

### Edge cases handled by upstream

- **Prone:** PM_CheckJump early-returns on `EF_PRONE` (line 825),
  so prone players don't double-jump
- **Ladder:** `PM_LadderMove` dispatches before `PM_AirMove`, so
  PM_CheckJump never fires on ladders
- **Swimming:** `PM_CheckWaterJump` runs before, water-jump path
  takes precedence
- **Spectator/free-fly:** different pm_type dispatches; PM_CheckJump
  doesn't fire
- **MG42-mounted, vehicles:** `EF_MOUNTEDTANK` blocks all jumps
  upstream

## Splash-damage handling (v0.7.2.1+)

VanguardMod's Phase 6 multi-region hitbox is **bypassed for
splash-damage MODs** (grenades, Panzerfaust, rifle-grenades,
dynamite, satchel, mortars, airstrike, landmines). Direct-hit
damage still uses Multi-Region capsules; splash uses engine
AABB radius — same as ETLegacy/W:ET upstream.

The bypass is implemented via `vg_Hitbox_IsBypassMod` (combined
self-damage + splash) at the strict-mode rejection point in
`g_combat.c::G_Damage`. With `vanguard_hitbox_strict 1` (default,
cup-orthodox), splash MODs that resolve to `IMPACTPOINT_UNUSED`
fall through to the multiplier path with `dmg_default` instead
of being rejected.

This fix shipped in v0.7.2.1 after v0.7.2 production-test
revealed all explosion MODs were dealing 0 damage. The fix is
a Phase 8.0a-pattern extension — same architectural class as
the v0.5.2.2 NULL-guard for self-damage MODs.

## Cvar sync (v0.7.2.3+)

Only the master switch `vg_fun` carries `CVAR_SERVERINFO`. The
`vg_fun_*` sub-cvars do **not**: with ~20 of them the serverinfo
string would overflow the engine's `CS_SERVERINFO` limit.

Instead, qagame packs the sub-cvars that cgame needs
(double-jump, fast-reload, the throwing-knife toggle + class mask —
the list `s_vg_fun_cs_keys[]` in
`g_vanguard.c`) into the dedicated configstring `CS_VG_FUN` (45) via
`vg_Fun_UpdateConfigstring()`. The raw cvar strings are copied, so
float values survive. The configstring is only re-sent when a value
actually changed.

On the client, shared `bg_pmove.c` reads them through
`vg_pm_cvar_int()` / `vg_pm_fun_float()`, which use
`CG_ConfigString(CS_VG_FUN)` in cgame and the cvar directly in
qagame. Server-only sub-cvars (falldamage thresholds/knockback, damage
values) are not sent at all: `PM_CrashLand`'s damage path runs only
on the server (`!pm->predict`).

History: v0.7.2.1 first set `CVAR_SERVERINFO` on every `vg_fun_*`
cvar; v0.7.2.3 replaced that with `CS_VG_FUN` because of the
serverinfo overflow.

This fix shipped in v0.7.2.1 after v0.7.2 production-test
revealed `vg_fun_doublejump_*` cvars were not reaching cgame's
prediction context (returned empty string → `atoi("")` = 0 →
eligibility check failed silently). Future `vg_fun_*` features
inherit the fix automatically.

## Implementation notes

All `vg_fun_*` cvar reads MUST use the helper API
(`vg_Fun_GetInt`, `vg_Fun_GetFloat`). Direct `.integer` / `.value`
access on `vg_fun_*` cvars bypasses the cup-default lock mechanism
and is a **CI failure** (the discipline grep in
`.github/workflows/ci.yml` enforces this).

Helper signature:

```c
int   vg_Fun_GetInt(const char *cvar_name, int   cup_default);
float vg_Fun_GetFloat(const char *cvar_name, float cup_default);
```

Behaviour:
- `vg_fun=0` → returns `cup_default` (the engine value, untouched)
- `vg_fun=1` → returns the cvar value (admin's tuned value, or
  `cup_default` if the admin hasn't set it)

See `src/game/g_vanguard.c::vg_Fun_*` for the helper implementation
and the introspection registry that powers `vg_status`.

## Reference

- Architectural recon: `docs/notes/PHASE_9_0_VG_FUN_FOUNDATION_AUDIT.md`
- Spec source: VanguardMod Memory #8 (Phase 6 era architectural plan)
- Stats spec: VanguardMod Memory #25 (multi-endpoint stats)
- Cup-vs-public divergences: `docs/CUP_VS_PUBLIC.md`
- Phase 8.0b Falldamage audit (v0.7.1 first feature):
  `docs/notes/PHASE_8_0B_AUDIT.md`

## Fast-reload (v0.7.4+)

| Cvar | Cup default | Public suggestion | Description |
|---|---|---|---|
| `vg_fun_fastreload_multiplier` | 1.0 | 0.75 | Multiplies the time until a reloaded weapon can fire again |

- Applied in `bg_pmove.c::PM_BeginWeaponReload` after the
  light-weapons "faster reload" skill bonus, so both stack
  (0.65 × 0.75 ≈ 0.49 of the base time).
- Clamped to `[0.1, 1.0]`: the feature only makes reloads faster.
  Values ≥ 1.0 (and `vg_fun 0`) leave upstream behaviour untouched.
- The reload animation and sound are not sped up; with low
  multipliers the weapon is ready before the animation finishes.
- The value is mirrored into the `CS_VG_FUN` configstring so cgame
  predicts the shorter `weaponTime` (no ready-to-fire stutter).


## Throwing knives (v0.9.0)

Players can throw their knife: hold the Alt Weapon key to wind up,
release to throw (reworked after v0.25.8; before that a press threw at
once). Server side in `src/game/g_vg_throwknife.c`, the predicted wind-up
in `src/game/bg_pmove.c` (`vg_pm_throwknife`), the numbers in
`src/game/bg_vg_throwknife.c` (unit test `tests/throwknife`), key, hand,
sounds and charge bar in `src/cgame/cg_vg_throwknife.c`.

*Deutsch:* Alt-Waffen-Taste mit dem Messer halten = ausholen, loslassen =
werfen. Länger halten = schneller und mehr Schaden. Linke Maustaste oder
Waffenwechsel bricht ab.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_throwknives` | 0 | 0 | 0/1 | Master toggle (needs `vg_fun 1`) |
| `vg_fun_throwknives_count` | 3 | 3 | 0..20 | Knives per life |
| `vg_fun_throwknives_damage` | 50 | 50 | 1..500 | Damage of a full throw, before hitbox region multipliers; a tap does 50 % |
| `vg_fun_throwknives_speed` | 1800 | 1800 | 300..3000 | Launch speed of a full throw in units/s; a tap has 45 % (default was 1500 up to v0.25.8; a value saved in the server config stays) |
| `vg_fun_throwknives_chargetime` | 600 | 600 | 0..3000 | Milliseconds to hold for a full throw; 0 = every throw is a full one |
| `vg_fun_throwknives_classes` | 0 | 0 | bitmask | Classes allowed to throw, same bits as `vg_fun_doublejump_classes` (0 = all) |
| `vg_fun_throwknives_lifetime` | 30 | 30 | 5..300 | Seconds after the throw until the knife disappears |
| `vg_fun_throwknives_poison` | 0 | 0 | 0..100 | Health points per second the poison on the knife takes, 0 = none ([details](#poisoned-throwing-knives)) |
| `vg_fun_throwknives_poison_time` | 5 | 5 | 1..60 | Seconds that poison works |

Out-of-range values are clamped where they are read.

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_throwknives 1
```

### How to throw

- **Hold `weapalt`** (MOUSE2 in the default config) with the knife in the
  hand: the arm goes back and a bar under the crosshair fills up (gold =
  full). **Release** to throw. A tap is a quick, weak throw. The knife has
  no alternative weapon, so this key had no knife function before; on cup
  servers (and when the feature is off) it keeps its stock behaviour.
- **Call it off:** attack, a weapon switch or crawling.
- **Own bind:** Options → Controls → VANGUARDMOD → Throw Knife (since
  v0.15.0), or `bind MOUSE4 vg_throwknife`; holding works the same way.
  From the console or a script the command is a tap.
- cgame presses the engine's `+useitem` button while the key is held (as
  aim down sights does, which never uses it for the knife). The wind-up is
  part of pmove, so hand, sound and body react at once at any ping.
- No engine change; works with a stock ETLegacy 2.83.2 client.
- The HUD shows the knives left in the ammo place. Every throw also prints
  `Throwing knives: <left>/<count>` in the popup area; with none left: `No
  throwing knives left - pick one up.`

### Rules

- **Count per life:** the counter lives in `gclient_t`, which
  `ClientSpawn` clears, so every spawn **and every revive** refills.
- **Pace:** 500 ms from a throw until the next knife is in the hand (fixed).
- **Not while** switching weapons, mid-stab, mounted on an MG/tank,
  in limbo, dead, spectating, or while the match is paused.
- **Flight:** straight along the view direction with gravity (the
  same `TR_GRAVITY` grenades use), tumbling; faster knives tumble faster.
  Running forward adds its speed; strafing does not push the knife off the
  crosshair. The thrower can not hit himself.
- **Hit:** the first player or damageable entity on the path takes
  `_damage`. Hits run through the normal multi-region hitbox code
  (`vanguard_hitbox_mode 1`): the ray from the knife's last position
  is tested against the capsules exactly like a bullet, so head/arm/leg
  multipliers apply and a strict-mode graze (box but no capsule) does
  no damage. With the legacy hitbox mode `MOD_KNIFE` is not
  headshot-capable (upstream table), so there is no head bonus.
- **No backstab, no covert-ops double damage, no random +0..4:** those
  are melee rules that need the melee position check.
- **Means of death:** the knife's own `MOD_KNIFE` / `MOD_KNIFE_KABAR`
  ("was stabbed by"), so stats, obituaries, Lua and Omni-bot see a
  knife kill. No new `MOD_*` value was added on purpose: the enum is
  mirrored in `bg_misc.c`'s modTable, the cgame obituaries, the stats
  code, Lua constants and Omni-bot. Weapon stats count each throw as
  one knife attempt (`ws` accuracy stays ≤ 100 %). On top there are
  numbers of their own for this map: knives thrown, hits, kills and the
  farthest hit, in the `+stats` window, `/weaponstats` and `!stats`.
- **Friendly fire / spawn shield:** handled by `G_Damage` exactly as
  for a melee knife (the thrower is inflictor and attacker).
- **Not lag-compensated:** like every projectile in ET (grenades,
  panzer) the knife flies in server time; lead moving targets.
- **After the hit:** the knife drops at the victim's feet. On walls and
  floors it bounces, loses speed each time, turns the other way and comes
  to rest lying flat. Only the first contact can do damage. A lying knife is
  a pick-up: any living player who has thrown knives this life gets
  one back by walking over it (also enemy knives). Players with a
  full count walk over it — bots never throw, so they never collect.
- **Ammo packs and ammo cabinets refill:** one knife per clip of the pack.
  A pack is also picked up when only knives are missing.
- **Despawn:** `_lifetime` seconds after the throw, wherever it is.
  Knives that fly into the sky disappear at once.
- **Pause:** a knife in flight while the match is paused continues
  after the pause; the pause counts against its lifetime.
- **Sounds:** the stock knife impact sounds/particles (from `knife.weap`)
  on the first hit, a quieter ring on every further bounce, the knife's
  swing for the throw and the stock pick-up sound. The last three are the
  event `EV_VG_KNIFE`, played by our cgame.
- **Animation:** the stock "holding a grenade" and throwing poses for
  everybody else, our own hand movement in first person.
- **Assets:** the stock knife models, referenced by path only
  (`models/multiplayer/knife/knife.md3` from W:ET pak0,
  `models/weapons2/knife_kbar/knife.md3` from the ETLegacy base pak).
  VanguardMod ships no asset for this.

### Bots and stats

- **Omni-bot:** bots do not throw (the button is cleared for them;
  `WBUTTON_ATTACK2` was rejected because bots press it for their own
  alt-fire). They are hit and killed
  normally; the knife entity (`classname vg_thrown_knife`,
  `ET_GENERAL`) is ignored by them.

### Diagnostic

With `developer 1` the server log gets one line per knife event:

```
VG_ThrowKnife: throw client=0 knife=320 weapon=1 speed=1800 damage=50 charge=1000
VG_ThrowKnife: hit knife=320 attacker=0 victim=2 damage=50 mod=5 dist=150
VG_ThrowKnife: rest knife=320 pos=(3731 7291 -495) expires_in=29550ms
VG_ThrowKnife: pickup client=0 knife=315 left=1
VG_ThrowKnife: expire knife=298
```

## Fun-mode feature pack (v0.10.0)

Eleven more fun features, all in `src/game/g_vg_funmods.c` (server)
plus small hooks in `bg_pmove.c`, `g_active.c`, `g_cmds.c`,
`g_client.c` and `g_combat.c`. Every feature has its own cvar, is
**off by default** and, like every `vg_fun_*` cvar, is **ignored on cup
servers** (`vg_fun 0`): the `vg_Fun_Get*` helpers then return the cup
default, which is "off" / the stock value for all of them. No new
model, sound or texture; no new `MOD_*` value.

The pack reads its cvars once per server frame into a cache
(`vg_FunMods_Refresh()` from `G_RunFrame`), so a change made with
`rcon` takes effect on the next server frame. Out-of-range values are
clamped where they are read.

| Cvar | Cup default | Range | Description |
|---|---|---|---|
| `vg_fun_shove` | 0 | 0/1 | Shove with `+activate` (works even with `g_shove 0`) |
| `vg_fun_shove_strength` | 300 | 50..2000 | Push speed in units/s (stock: `g_shove` × 5 = 300) |
| `vg_fun_shove_cooldown` | 500 | 100..5000 | ms between two shoves of the same player |
| `vg_fun_goomba` | 0 | 0/1 | Goomba stomp: landing on an enemy's head hurts him |
| `vg_fun_goomba_damage` | 1.0 | 0.1..10 | Damage multiplier (base = fall speed / 10) |
| `vg_fun_weaponwar` | "" | "", `off`, `panzer`, `sniper`, `rifle`, `knife`; since v0.14.0 also `grenade`, `riflenade`, `flamethrower`, `poison`, `smoke`, `binoculars`, `pliers`, `mortar`, `smg`, `mg`, `pistol`, `venom`, `sten`, `ppsh` | Everyone spawns with only that weapon (+ knife + class tools); `off` = `""`. See [Weapon wars v0.14.0](#weapon-wars-v0140) |
| `vg_fun_weaponwar_ammo_regen` | 0 | -1..300 | Seconds between refills of the war weapon. 0 = the mode's default (off for the firearm modes, 5 s for `grenade`, `riflenade`, `poison`), -1 = never |
| `vg_fun_weaponwar_damage` | 1.0 | 0.1..10 | Damage multiplier for the war weapon |
| `vg_fun_weaponwar_reload` | 1.0 | 0.1..3.0 | Reload time multiplier for the war weapon (< 1 = faster) |
| `vg_fun_weaponwar_charge` | 0 | 0, 0.05..1.0 | Charge-time multiplier of the class bar during a war (0.25 = 4x faster). 0 = the mode's default (`binoculars` 0.25, `smoke` 0.5, others 1.0). New in v0.14.0 |
| `vg_fun_weaponwar_pliers_damage` | 25 | 1..200 | Pliers war: damage of one pliers hit on an enemy. New in v0.14.0 |
| `vg_fun_weaponwar_pliers_rate` | 500 | 100..2000 | Pliers war: ms between two pliers hits. New in v0.14.0 |
| `vg_fun_weaponwar_smoke_damage` | 5 | 0..50 | Smoke war: HP per second an enemy loses inside a smoke cloud (0 = plain smoke). New in v0.14.0 |
| `vg_fun_headshotonly` | 0 | 0/1 | Only headshots hurt players |
| `vg_fun_instagib` | 0 | 0/1 | Every damaging hit on an enemy kills |
| `vg_fun_infinitesprint` | 0 | 0/1 | Sprint never drains stamina |
| `vg_fun_lowgrav` | 1.0 | 0.1..1.0 | Gravity multiplier for players (0.5 = half gravity) |
| `vg_fun_gravity` | 0 | 0, 100..1600 | Absolute player gravity in units/s² (0 = off, use `g_gravity`); `vg_fun_lowgrav` scales it. New in v0.11.0 |
| `vg_fun_regen_health` | 0 | 0..100 | HP per second regenerated (0 = off) |
| `vg_fun_regen_health_delay` | 5 | 0..60 | Seconds after the last damage before regeneration starts |
| `vg_fun_regen_ammo` | 0 | 0..300 | Seconds between one free clip for every firearm (0 = off) |
| `vg_fun_knockback` | 1.0 | 0..10 | Knockback multiplier on damage (0 = none) |
| `vg_fun_dragbodies` | 0 | 0/1 | Medics drag wounded teammates with `+activate` |

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_weaponwar panzer
\rcon vg_fun_regen_ammo 10
\rcon vg_fun_goomba 1
```

### Shove

- ETLegacy already has a shove (`g_shove`, default 60 = 300 u/s push,
  500 ms cooldown, refused on players with the spawn shield, fall
  deaths after a shove credit the shover with `MOD_SHOVE`). The fun
  toggle builds on that code (`G_PushPlayer`): with
  `vg_fun_shove 1` the speed and cooldown come from the two sub-cvars
  and the shove works even when `g_shove` is 0. With the toggle off the
  stock code path is byte-identical.
- No damage; the victim must be alive, not mounted, not lagged out.
- **Spawn protection:** a player who still has his spawn shield can
  not shove **enemies** (no free pushing out of the spawn); he can
  still shove teammates. A shielded victim is never pushed (stock).
- Omni-bots shove only if `g_OmniBotFlags` allows it (stock rule).

### Goomba stomp

- Falling onto the head of a living enemy with at least 300 u/s
  downward speed (a drop of ~56 units at `g_gravity 800`) deals
  `speed / 10 × vg_fun_goomba_damage`: ~40 for a 100-unit drop, ~80
  for a 400-unit drop. The stomper bounces off (270 u/s, a normal
  jump); the bounce itself is slower than the 300 u/s gate, so standing
  on a head never turns into a damage chain.
- Teammates are just stood on, as in the stock game.
- **Means of death:** `MOD_CRUSH` ("was crushed"), the stock MOD for
  being squashed by something from above, so obituaries, stats, Lua and
  Omni-bot need no change. Spawn shield, friendly fire and warmup
  damage rules apply as for any damage (`G_Damage`).

### Weapon wars

- `vg_fun_weaponwar panzer|sniper|rifle|knife` — every player spawns
  with only that weapon plus the knife. v0.14.0 added eleven more
  modes, see [Weapon wars v0.14.0](#weapon-wars-v0140). Unknown values switch the war
  off (one warning in the server console). Upper/lower case does not
  matter.
- Weapons: `panzer` = Panzerfaust (Allies: Bazooka), `sniper` = K43
  (Allies: Garand), both scoped, `rifle` = Kar98 (Allies: M1 Carbine)
  without the rifle-grenade launcher, `knife` = knife only. Ammo is the
  class-table amount for that weapon (panzer 4 rockets).
- **Classes stay selectable.** The class still decides health, skills,
  charge bars and the tools that keep a map playable: pliers and
  dynamite (engineer), syringe, adrenaline and med packs (medic), ammo
  packs (field ops). Everything that kills on its own (grenades,
  pistols, mines, satchel, smoke/airstrike, binoculars) is removed.
- **Panzer for every class:** the panzer's charge-bar check keys off
  the weapon, not the class, so it works for medics etc.; it shares the
  class charge bar, so a medic who fires a rocket waits before the next
  med pack. In a panzer war the player keeps the panzer after a shot
  (stock switches away when the clip is empty); ammo regeneration
  refills it.
- `_ammo_regen` gives one clip of the war weapon every N seconds
  (overrides `vg_fun_regen_ammo` while a war runs), `_damage` scales
  only the war weapon's damage (knife war: knife and backstab),
  `_reload` scales its reload time (client-predicted through
  `CS_VG_FUN`).
- **Bots:** Omni-bot gets the normal "weapon added" event and fights
  with what it holds: panzer, sniper and rifle wars work with bots
  (observed: bot kills with Panzerfaust/Bazooka, K43/Garand,
  Kar98/Carbine and knife).
- Combinable with headshot-only and instagib (e.g. `sniper` + both =
  one-shot headshot war).

### Headshot-only and instagib

- **Headshot-only:** player-versus-player damage whose hit region is not
  the head does nothing (no damage, no knockback, no hit sound). Goomba
  stomps are exempt. Because explosions have no head region,
  **explosives do not hurt players** in this mode; world damage
  (falling, drowning, `/kill`) is unchanged.
- **Instagib:** any hit that would damage an **enemy** is raised to his
  current health, so it kills (including a 1-HP splash or a goomba
  stomp). Teammates and self damage are unchanged. Together with
  headshot-only: body shots 0, headshots lethal.

### Movement: infinite sprint, low gravity and free gravity

- **Infinite sprint:** sprinting does not drain stamina (same path as
  the adrenaline powerup in `PM_Sprint`). Mirrored to cgame through
  `CS_VG_FUN`, so the client predicts it.
- **Low gravity:** multiplies each player's `ps.gravity` every frame
  (`g_gravity × vg_fun_lowgrav`). `g_gravity` itself is never changed,
  so there is nothing to restore when the feature or fun mode is turned
  off, and projectiles/items keep stock gravity. `ps.gravity` is part of
  the networked player state, so the client predicts it without a
  configstring entry.
- **Free gravity** (since v0.11.0): `vg_fun_gravity N` sets the players' gravity to N
  units/s² regardless of the map's / server's `g_gravity` (stock 800;
  N is clamped to 100..1600, 0 = off). Made for moon or space maps (see
  [For mappers](#for-mappers)), but an operator can set it too. Same
  mechanism as low gravity: only `ps.gravity` changes, `g_gravity` is
  never written, grenades/items/bodies keep the map's gravity, the
  client predicts it from the networked player state.
- **Precedence:** `vg_fun_gravity` replaces `g_gravity` as the *base*,
  `vg_fun_lowgrav` then scales that base:
  `player gravity = (vg_fun_gravity if set, else g_gravity) × vg_fun_lowgrav`.
  So `vg_fun_gravity 400` alone gives 400, together with
  `vg_fun_lowgrav 0.5` it gives 200. `vg_fun_lowgrav` stays the simple
  relative switch ("half gravity on every map"), `vg_fun_gravity` is the
  absolute value. Not to be confused with the stock worldspawn key
  `"gravity"`, which sets `g_gravity` itself for every server, cup
  servers included; `vg_fun_gravity` only exists in fun mode.

### Regeneration

- `vg_fun_regen_health N`: N HP per second up to the player's max
  health, starting `vg_fun_regen_health_delay` seconds after the last
  damage taken.
- `vg_fun_regen_ammo N`: every N seconds one clip for every firearm the
  player carries (each ammo type once; grenades and rifle grenades are
  not firearms here), capped at the normal maximum.

### Knockback

`vg_fun_knockback` multiplies the knockback of every damage event; with
values above 1 the stock clamp for explosive knockback is widened by
the same factor. Server-side only: knockback reaches the client as a
velocity change like stock knockback.

### Body dragging

- A medic aims at a wounded (not yet tapped-out) teammate within the
  normal use range and **holds** `+activate`: the body follows him,
  kept ~48 units in front, max. 400 u/s. Releasing the key drops it;
  the drag also ends when the body is revived, taps out, gibs or ends
  up more than 160 units away.
- While dragging, `+activate` does nothing else (no shove).
- Omni-bot medics do not drag (would need bot scripting); wounded bots
  can be dragged.

### Information for players and admins

- On join, players on a fun server get one line listing the active
  features, e.g. `Fun mode: weapon war: panzer, low gravity x0.50,
  health regen 5/s (details: /vg_funinfo)`. When the map chose some of
  them ([map settings](#for-mappers)) the line says so:
  `Fun mode: weapon war: sniper, gravity 400 (map: weapon war sniper,
  gravity 400; details: /vg_funinfo)`.
- `/vg_funinfo` (client command, any time) prints the same list, or
  `Fun mode is off on this server (cup rules, vg_fun 0).` With map
  settings it adds `Set by this map (<map>): ...`, or a note that the
  server ignores them (`vg_fun_mapsettings 0`).
- `vg_status` (server console / rcon) ends with
  `Active features: ...` (`(none)` on cup servers) and, when a map
  setting applies, `Map settings: ... (<map>)`.
- `CS_VG_FUN` additionally carries `vg_fun_infinitesprint`,
  `vg_fun_weaponwar` and `vg_fun_weaponwar_reload` (pmove needs them);
  the other pack cvars are server-only. Since v0.13.0 also
  `vg_fun_infiniteammo`, `vg_fun_infiniteammo_explosives` and
  `vg_fun_classmod_carry` (see below).

### Diagnostic

With `developer 1` the server log gets:

```
VG_Goomba: stomper=0 victim=3 speed=614 damage=61
VG_Drag: grab medic=0 body=2
VG_Drag: release medic=0 body=2 pos=(696 2380 -493)
VG_Regen: ammo client=1 weapon=3 reserve=90
VG_Knockback: client=2 scale=3.00 knockback=10 kvel=150
```

## Play dead, poison syringes, dog tags, hurt speed (v0.13.0)

Four more fun features ("group D"). Server code in
`src/game/g_vg_fun_d.c` (cvars, cache, info, test command),
`g_vg_fun_playdead.c`, `g_vg_fun_poison.c`, `g_vg_fun_dogtags.c`,
`g_vg_fun_hurtspeed.c`; the rules (formulas, timings, who may pick up
a tag) in the SDK-free `g_vg_fun_d_core.c`, unit-tested by
`tests/fun_d/run_tests.sh` (CI). As every fun feature: **off by
default**, ignored on cup servers (`vg_fun 0`), map-settable
([For mappers](#for-mappers)), clamped where read, read once per
server frame. Listed in the join line, `/vg_funinfo` and `vg_status`.
No new asset, no new `MOD_*`.

| Cvar | Default | Range | Description |
|---|---|---|---|
| `vg_fun_playdead` | 0 | 0/1 | Players can play dead with `/vg_playdead` |
| `vg_fun_playdead_classes` | 0 | bitmask | Classes allowed (bits as `vg_fun_doublejump_classes`, 0 = all) |
| `vg_fun_playdead_mintime` | 1000 | 0..10000 | ms lying before getting up is allowed |
| `vg_fun_playdead_maxtime` | 30 | 0..300 | s until the automatic get-up (0 = never) |
| `vg_fun_playdead_cooldown` | 5 | 0..120 | s after getting up before the next use |
| `vg_fun_playdead_getup` | 1200 | 0..3000 | ms of the get-up (stock revive animation, movement locked); 0 = stand up at once |
| `vg_fun_playdead_objective` | 0 | 0/1 | 1 = objective carriers may play dead too |
| `vg_fun_playdead_bots` | 1 | 0/1 | 1 = Omni-bots treat a play-dead enemy as dead |
| `vg_fun_poison` | 0 | 0/1 | Medic syringe on a living enemy poisons him |
| `vg_fun_poison_damage` | 5 | 1..50 | Damage per tick |
| `vg_fun_poison_interval` | 1000 | 250..5000 | ms between ticks |
| `vg_fun_poison_duration` | 10 | 0..120 | s the poison lasts (0 = until cured or dead) |
| `vg_fun_poison_lethal` | 1 | 0/1 | 0 = the poison stops at 1 HP |
| `vg_fun_poison_cure` | 7 | bitmask | What cures: 1 health packs, 2 health cabinets, 4 adrenaline |
| `vg_fun_poison_cooldown` | 1000 | 250..10000 | ms per medic between two injections |
| `vg_fun_poison_ammo` | 1 | 0/1 | 1 = an injection uses up a syringe |
| `vg_fun_poison_range` | 64 | 32..128 | Reach in units (stock syringe 64) |
| `vg_fun_poison_effects` | 3 | bitmask | 1 hint to the victim, 2 message to the medic, 4 popup per tick |
| `vg_fun_poison_slow` | 1.0 | 0.3..1.0 | Speed factor while poisoned (1.0 = off) |
| `vg_fun_dogtags` | 0 | 0/1 | Killed players drop a dog tag |
| `vg_fun_dogtags_lifetime` | 30 | 5..300 | s a tag lies around |
| `vg_fun_dogtags_max` | 64 | 1..128 | Tags on the map at once; the oldest goes first |
| `vg_fun_dogtags_xp` | 1 | 0..20 | Battle-sense XP per collected tag |
| `vg_fun_dogtags_deny` | 1 | 0/1 | Team mates of the victim (and the victim himself) can take the tag away ("denied") |
| `vg_fun_dogtags_revive` | 1 | 0/1 | Reviving the victim removes his tag |
| `vg_fun_dogtags_announce` | 3 | bitmask | 1 collector, 2 victim, 4 everybody |
| `vg_fun_dogtags_anydeath` | 0 | 0/1 | 1 = also drop on suicide, team kill, world death |
| `vg_fun_hurtspeed` | 0 | 0/1 | Wounded players move slower |
| `vg_fun_hurtspeed_start` | 50 | 1..100 | % of max health below which slowing starts |
| `vg_fun_hurtspeed_floor` | 0.6 | 0.1..1.0 | Speed factor at 0 HP (linear in between) |
| `vg_fun_hurtspeed_classes` | 0 | bitmask | Classes affected (0 = all) |

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_playdead 1
\rcon vg_fun_poison 1
\rcon vg_fun_dogtags 1
\rcon vg_fun_hurtspeed 1
```

Players: Options → Controls → VANGUARDMOD (v0.15.0) or
`bind KP_SLASH vg_playdead` (free in both stock layouts; the old example
`x` was the stock prone key), `/vg_dogtags` for the tally.

### Play dead

- `/vg_playdead`: the player drops into a stock death animation
  (forward or backward, chosen at random) and lies still. The view
  freezes (the "corpse" does not turn with the mouse), the weapon is
  not shown in his hands, the crosshair disappears, the box and the
  shot height are the stock corpse ones.
- **Getting up:** jump, fire or `/vg_playdead` again, once
  `_mintime` ms have passed (a new press: holding jump from before does
  not count). After `_maxtime` s automatically. The get-up uses the
  stock revive animation with the movement locked for `_getup` ms. If
  there is no room to stand (under a table) the player gets up crouched.
- **Refused** (with a message) while: spectating or dead, the match is
  paused, the class is not in `_classes`, the cooldown runs, carrying an
  objective (unless `_objective 1`), in the air / on a ladder /
  swimming, prone, mounted on an MG / tank / AA gun, during the stock
  get-up lock, while the weapon is busy (reloading, switching, a cooked
  grenade) or a scope / set weapon (mortar, MG bipod) is up.
- **Damage:** a play-dead player can be shot and killed like anyone;
  dying ends the act (the real death animation follows). Picking up an
  objective while lying stands him up (with `_objective 0`).
- **Hands off while lying:** `+activate` does nothing (no shove,
  grenade kick, uniform or class stealing, doors, pickups), and
  `/vg_drop`, adrenaline sharing and knife throws are ignored until the
  player is up again.
- **Bots:** with `_bots 1` the Omni-bot interface reports a play-dead
  player as dead (`ENT_FLAG_DEAD`), so bots walk past him. Omni-bots
  never play dead themselves.
- **Switch-off:** `vg_fun_playdead 0` (or a restart into cup mode)
  stands every play-dead player up at once.
- **Prediction:** the pose is one networked flag (`EF_VG_PLAYDEAD` =
  the former `EF_SPARE0`, the only free bit of the 24 eFlags bits the
  engine sends). `bg_pmove.c` reads it on both sides: no movement /
  jump / fire / zoom / lean / prone, corpse box and view height, frozen
  view, the death animation is not overwritten. The server toggles the
  flag, so the client predicts the very first command one snapshot late
  (like any server-side change); afterwards client and server run the
  same code. Cup servers never set the flag, so every new branch is
  skipped.

### Poison syringes

- A medic's syringe on a **living enemy** within `_range` units
  poisons him: `_damage` every `_interval` ms for `_duration` s
  (0 = until cured or dead). The stock syringe trace ignores enemies on
  purpose (it looks for wounded team mates behind them), so the poison
  makes its own trace with the same muzzle point and antilag; only when
  the first hit is a living enemy does it take the shot. Team mates,
  bodies and empty air keep the stock revive / heal behaviour.
- Not on spawn-shielded players. One injection per medic per
  `_cooldown` ms; a second injection refreshes the timer and takes over
  the kill credit. With `_ammo 1` an injection uses up a syringe (a
  refused one gives it back).
- **Cure:** health packs (medic packs and map health items), health
  cabinets (also at full HP) and adrenaline, as set in `_cure`. Respawn
  and revive end it too.
- **Kill credit and statistics:** the medic, if he is still on the server
  (means of death `MOD_SYRINGE`). The death reads "was poisoned by" and
  counts as a normal kill; the damage counts as damage given (stock leaves
  the syringe out of both). Numbers of their own for this map (enemies
  poisoned, poison damage, poison kills) are in the `+stats` window,
  `/weaponstats` and `!stats`.
- **Feedback:** the stock pain feedback with every tick (sound, red
  flash, view kick), plus `_effects` texts and the optional slowdown
  `_slow`. Upside-down view and "can not attack" were left out on
  purpose.
- **Poison vignette (client):** while poisoned, a green border is drawn
  around the screen (artwork `gfx/vanguard/poison_vignette.tga`,
  "Poison vignette: wahke", shader in
  `etmain/scripts/vanguard_gfx_2d.shader`). It fades in and out in
  200 ms and pulses gently; spectators following the victim see it too.
  Drawn over the 3D view but under the HUD (with the stock blood/fire
  flashes, `CG_DrawFlashBlendBehindHUD`), stretched to the full screen
  on any aspect ratio, never in the limbo menu, intermission, demo free
  cam or with `cg_draw2D 0`. Players scale or switch it off with the
  archived client cvar `cg_vg_poisonVignette` (0..1, default 1).
  Signal: the server sets `STAT_VG_POISONED` (bit 2 of
  `stats[STAT_PS_FLAGS]`, free next to the two lean bits, networked as
  a 16-bit short; masked out of the entityState so other players do not
  learn who is poisoned). cgame also requires `vg_fun` and
  `vg_fun_poison` in `CS_VG_FUN`, so a cup server can never show it.
  Code: `src/cgame/cg_vg_poison.c`, rules in `cg_vg_poison_core.c`
  (unit test `tests/fun_d/test_cg_vg_poison.c`).
- Poison damage has no hit point: the multi-region hitbox skips it,
  `vg_fun_headshotonly` blocks it, `vg_fun_instagib` makes the first
  tick lethal. A paused match pauses the poison.

### Dog tags

- A player killed by an **enemy** drops a tag on the floor where he
  fell (not on suicides, team kills or world deaths unless `_anydeath
  1`). The tag is VanguardMod's own dog tag model (by wahke) in the
  **victim's** team look: `models/vanguard/dogtag/dogtag_axis.md3`
  (grey, red AXIS label) or `dogtag_allies.md3` (light grey-green
  olive, blue ALLIED label), shipped in the mod pk3 (sources in
  `assets-source/dogtag/`). The allied plates were brightened by wahke
  after the first release so the tag stays visible in shadow: +15 %
  encoded luma and -15 % chroma on the olive plate and edge pixels
  only (badge, glyphs and chain unchanged, no glow);
  `assets-source/dogtag/brighten_allies_dogtag.py` is his reproducible
  script (needs Pillow and NumPy, documentation only - not used by the
  build or CI). The original texture is in git history, commit
  `75b7b2f`.
  It is drawn at 2x size, upright (roll 90, chain on top), hovering
  11 units above the floor, spinning (120 deg/s) and bobbing 1.5 units
  (2 s period), so it reads as a pickup. The pickup box stays the old
  floor-relative -8..+24 box; the bob is client-side only (`TR_SINE`
  on an `ET_GAMEMODEL`, which the server never re-evaluates).
- An enemy of the victim who walks over it **collects** it ("kill
  confirmed": +1 on his tally, `_xp` battle-sense XP, the stock item
  pickup sound `sound/misc/w_pkup.wav`); a team mate of
  the victim **denies** it (tag removed, counted as "denied"). The
  victim himself counts like a team mate: after his respawn he can deny
  his own tag (intended - walking back to it is the counter-play).
  This holds even if he switched team in between: the identity (client
  slot + connect time stored in the tag) is checked before the team,
  so his own tag is always a deny, never a confirm (fixed after
  v0.13.1; before, a team switch turned it into a free "confirm").
  Corpses, spectators and play-dead players do not pick tags up.
- Tags vanish after `_lifetime` s; at most `_max` lie on the map (the
  oldest goes). A revive removes the revived player's newest tag
  (`_revive 1`). Switching the feature off removes all tags.
- **Tally:** per map (cleared on every map load / `map_restart`).
  `/vg_dogtags` prints collected / denied per player; at the start of
  the intermission everybody gets a top-3 line (`Dog tags: 1. ...`).
  Log lines `VG_DogTag: confirm|deny|ranking ...` (informational; the
  stable, parseable data is the stats block below).
- Why `ET_GAMEMODEL` and not an item: a new `bg_itemlist` entry
  would shift item indices; `ET_GAMEMODEL` carries the model scale in
  `s.angles2`, which the client applies (`ET_GENERAL` ignores it). The
  model needs no skin: the shader path in the MD3 is the texture next
  to it. The old stock mine marker (and its pitch/origin hack from
  v0.13.0, vanguard#82) is gone.

### Dog tags in the stats

Since v0.15.0 the tally is part of the stock ET player stats, but only
while the feature is on (`vg_fun 1` and `vg_fun_dogtags 1`, map
settings and `!insanity dogtags` included). With the feature off the
server sends byte-identical stock data and the client shows the stock
screens.

| Where | What | How it gets there |
|---|---|---|
| Scoreboard (TAB) | column **Tags** (DE *Marken*) between class/rank and XP: tags collected this map; the name column is 24 px narrower while it is shown, XP/ping/lives stay in place | server command `vgdt <k> {<client> <collected> <denied>}*k`, sent with every `sc0`/`sc1` update (`G_SendScore` -> `vg_FunDT_SendScores`) |
| +stats panel and `/wstats`, `/statsall`, end-of-round stats | row `Dog tags: n    Denied: n` (DE `Hundemarken: … Verhindert: …`) under rank/XP; since v0.25.0 the redesigned +stats window shows them as the pairs **Dog tags** / **Denied** in its RANK section | tail ` vgdt <collected> <denied>` after the last field of `gstats`/`wws`/`ws` (`vg_FunDT_WsTail`); **not** added to the `WeaponStats:` log line |
| Intermission awards | **Soul Collector** (DE *Seelensammler*) after the stock awards: most collected; tie -> more denied; then the lower client number; nobody with a tag -> no award | one extra `<client> <value> <team>` triple at the end of `CS_ENDGAME_STATS` (`vg_FunDT_AppendEndgameAward`) |
| games.log | stats block (below) | `vg_DT_LogStats` at intermission start |

Display gate on the client: `CS_VG_FUN` now mirrors `vg_fun_dogtags`;
cgame draws the column/row only while `vg_fun` and `vg_fun_dogtags` are
non-zero there, so switching the feature off hides them at once.

**Compatibility.** The `sc0`/`sc1` entries keep their 7 fields; the
stock weapon-stats and award parsers read a fixed sequence and ignore
trailing data, so a cgame without these changes simply does not show
them. `vgdt` is a new command: a cgame without the handler would print
"Unknown client game command" - in practice impossible, because the
cgame always comes from the server's mod pk3 (sv_pure). Old demos and
stock servers: no tail, no triple, no `vgdt` -> stock screens.
Bandwidth: at most ~840 bytes per scoreboard update (64 players at the
clamp limit 9999), typically ~100 bytes; bots get no `vgdt`.

**games.log stats block** (stable contract, parsed by the website's
`DogTagStatsLineParser`). Written once at the start of the
intermission, only while the feature is on; one line per connected
player on Axis/Allies, ordered by client number, then a trailer.
G_LogPrintf adds the usual time stamp:

```
VG_DogTag: stats client=<n> team=<axis|allies> collected=<n> denied=<n> guid=<hash|bot|-> mode=<fun|cup> name=<netname>
VG_DogTag: stats end players=<number of stats lines>
```

- `collected` / `denied`: the per-map tally, clamped to 0..9999.
- `guid`: guid_sha256 of the cl_guid (64 lower-case hex, the value
  `/vg_link` reports, `players.guid` on the website);
  `bot` for bots, `-` without a valid cl_guid. The raw cl_guid is never
  logged.
- `mode`: `vg_Fun_ModeString()`, always `fun` in practice (the feature
  needs `vg_fun 1`).
- `name`: the netname with colour codes, rest of the line (may contain
  spaces).
- A player who left before the intermission is not listed (his tally
  is gone with his slot). A map change without intermission (vote,
  `map`, `map_restart`) writes no block. The trailer lets a parser tell
  a complete block from a cut log.

Implementation: rules and formats are SDK-free in
`src/game/bg_vg_dogtags.c` (shared by qagame and cgame; unit test
`tests/fun_d/test_bg_vg_dogtags.c`), server glue in
`g_vg_fun_dogtags.c`, client glue in `src/cgame/cg_vg_dogtags.c`
(scoreboard: `cg_scoreboard.c`, panel: `cg_info.c`, award name:
`cg_debriefing.c`, `NUM_ENDGAME_AWARDS` +1 in `cg_local.h`).

### Hurt speed (wounded players are slower)

- Below `_start` % of the maximum health the player moves slower,
  linearly down to `_floor` x speed at 0 HP. Example with the defaults
  (50 %, 0.6), 100-HP soldier: full speed down to 50 HP, x0.8 at 25 HP,
  x0.6 near 0 HP. Max health includes the medic team bonus.
- Implemented on `ps.speed` (g_active.c sets it every command): every
  pmove speed (run, sprint, crouch, prone, swim, ladder) derives from
  it, and `ps.speed` is a networked playerState field, so the client
  predicts with the server's value (like `ps.gravity` for low gravity).
  Health only changes on the server, so there is nothing to mispredict.
  No `CS_VG_FUN` key needed. Combines multiplicatively with the poison
  slowdown and the objective carrier's speed.

### Test command and diagnostic

`vg_fund_test` (server console / rcon, **only with `developer 1`**)
drives the features for headless tests with bots (bots never send
client commands): `playdead <cl>`, `poison <medic> <victim>`,
`cure <cl> <bit>`, `hp <cl> <hp>`, `kill <attacker> <victim>`,
`goto <cl> <entnum>`, `state <cl>` (ends with `vgflag=`, the client
signal of the poison), `tags`. It never bypasses the cup
lock or the toggles. `tests/fun_d/smoke.sh` uses it (by hand: needs a
server build, the WET assets and Omni-bot).

With `developer 1` the server log gets:

```
VG_PlayDead: down client=3 legsAnim=... torsoAnim=...
VG_PlayDead: up client=3 why=maxtime anim=1 after=3000ms
VG_Poison: inject medic=1 victim=4 damage=5 interval=1000 duration=10
VG_Poison: tick victim=4 attacker=1 damage=5 health=73
VG_Poison: end victim=4 attacker=1 why=healthpack health=58
VG_DogTag: drop tag=97 victim=4 team=2 attacker=1 pos=(...)
VG_DogTag: remove tag=97 victim=4 why=confirmed
```

`VG_DogTag: confirm|deny|ranking` lines are always logged (game log).

## Sprees, insanity, crazy gravity, fear, XP (v0.13.0)

Group C of the v0.13.0 fun features. Code: `src/game/g_vg_fun_sprees.c`
(announcements, killer info, fear), `src/game/g_vg_fun_insanity.c`
(instant spawn, infinite ammo, no charge cost, crazy gravity, damage XP,
skill carry-over, cvar registration) and the SDK-free rules in
`src/game/g_vg_fun_c_core.c` (unit test `tests/fun_c/run_tests.sh`,
in CI; headless bot test `tests/fun_c/smoke.sh`, by hand). Same rules
as the pack above: every feature **off by default**, **ignored on cup
servers** (`vg_fun 0`), read once per frame (`vg_FunC_Refresh()`),
values clamped where read, settable by maps (all keys except the
sound paths, see [For mappers](#for-mappers)). No new model, sound or
texture, no new `MOD_*`.

| Cvar | Default | Range | Description |
|---|---|---|---|
| `vg_fun_sprees` | 0 | 0..255 | Kill announcements, bitmask: 1 killing sprees, 2 multikills, 4 first blood, 8 revenge, 16 spree ended, 32 medic revive sprees, 64 deaths in a row, 128 first headshot (255 = all) |
| `vg_fun_sprees_step` | 5 | 2..50 | A spree line every N kills (5, 10, 15, ...) |
| `vg_fun_sprees_ended_min` | 5 | 2..100 | Shortest spree whose end is announced |
| `vg_fun_sprees_multikill_ms` | 3000 | 500..10000 | Window between two kills of a multikill (restarts with every kill) |
| `vg_fun_sprees_revive_step` | 5 | 2..50 | A revive-spree line every N revives |
| `vg_fun_sprees_death_step` | 5 | 2..50 | A line every N deaths without a kill in between |
| `vg_fun_sprees_texts` | "" | file | Your own texts, see [below](#own-texts-for-the-announcements) |
| `vg_fun_sprees_print` | 0 | 0..2 | Where: 0 popup (left), 1 centre of the screen, 2 chat |
| `vg_fun_sprees_maxpersec` | 4 | 1..20 | Server-wide cap of announcements per second (extra lines are dropped, still logged) |
| `vg_fun_sprees_sounds` | 0 | 0/1 | 1 = the sounds that come with the mod, one per stage, see [below](#sounds-of-the-announcements). A player switches them off with `cg_vgAnnouncer 0`, 2 = only what is about him |
| `vg_fun_sprees_sound_spree` | "" | path | Optional sound per family: `sound/....wav` or `.ogg` that the clients have; "" = none |
| `vg_fun_sprees_sound_multikill` | "" | path | (as above) |
| `vg_fun_sprees_sound_firstblood` | "" | path | (as above) |
| `vg_fun_sprees_sound_revenge` | "" | path | (as above) |
| `vg_fun_sprees_sound_ended` | "" | path | (as above) |
| `vg_fun_sprees_sound_revive` | "" | path | (as above) |
| `vg_fun_sprees_sound_deaths`, `_headshot` | "" | path | (as above) |
| `vg_fun_killerhp` | 0 | 0..7 | Killer info on death, bitmask: 1 the killer's health, 2 the distance, 4 the killer reads "You killed X from N m" |
| `vg_fun_killerhp_unitspermetre` | 40 | 8..200 | Game units per metre for the distance (a player is 72 units, ~1.8 m) |
| `vg_fun_fear` | 0 | 0, 100..30000 | Fear window in ms: a `/kill` this soon after enemy damage counts as a kill for that enemy (0 = off) |
| `vg_fun_fear_announce` | 1 | 0/1 | Popup "X was scared to death by Y" |
| `vg_fun_fear_xp` | 1 | 0/1 | The enemy gets the normal kill XP |
| `vg_fun_instantspawn` | 0 | 0/1 | Players in limbo respawn at once instead of waiting for the reinforcement wave |
| `vg_fun_instantspawn_delay` | 0 | 0..30000 | ms in limbo before the instant spawn |
| `vg_fun_instantspawn_teams` | 0 | 0..2 | 0 both teams, 1 only Axis, 2 only Allies |
| `vg_fun_infiniteammo` | 0 | 0..3 | Bitmask: 1 the reserve stays full (reloads still happen), 2 the clip never empties (no reload); 3 = both |
| `vg_fun_infiniteammo_explosives` | 0 | 0/1 | Hand grenades and rifle grenades count as well |
| `vg_fun_nocharge` | 0 | 0/1 | The charge bar never empties (packs, mines, airstrikes, panzer, ...) |
| `vg_fun_nocharge_classes` | 0 | 0..31 | Class bitmask: 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops (0 = all) |
| `vg_fun_nocharge_reserve` | 128 | 64..512 | Free entity slots to keep: below that, no-charge and infinite grenades pause (anti-crash) |
| `vg_fun_nocharge_firesupport` | 30 | -1, 0, 1..600 | Fire support while no charge cost is on: airstrikes and artillery per team and minute (each its own budget). 0 = the stock budget, -1 = no limit. Never lowers the stock budget (v0.25.0, [fire support](#fire-support-with-no-charge-cost-v0250)) |
| `vg_fun_crazygravity` | 0 | 0/1 | A new random player gravity every interval |
| `vg_fun_crazygravity_min` | 200 | 100..1600 | Lowest gravity |
| `vg_fun_crazygravity_max` | 1200 | 100..1600 | Highest gravity |
| `vg_fun_crazygravity_interval` | 30 | 5..600 | Seconds between two changes |
| `vg_fun_crazygravity_warn` | 3 | 0..10 | Countdown popups before a change (seconds) |
| `vg_fun_crazygravity_announce` | 1 | 0/1 | Announce the new value (centre print) and the countdown |
| `vg_fun_crazygravity_mindelta` | 200 | 0..1500 | A new value differs from the old one by at least this much (where the range allows) |
| `vg_fun_crazyspeed` | 0 | 0/1 | A new random running speed for everybody every interval, announced (after v0.25.8; `!crazyspeed`) |
| `vg_fun_crazyspeed_min` | 50 | 25..300 | Lowest speed in percent of the normal one |
| `vg_fun_crazyspeed_max` | 200 | 25..300 | Highest speed in percent |
| `vg_fun_crazyspeed_interval` | 30 | 5..600 | Seconds between two changes |
| `vg_fun_damagexp` | 0 | 0..100 | XP per 100 damage dealt to enemies, in the weapon's skill (0 = off) |
| `vg_fun_classmod_carry` | 0 | 0..15 | Class skill rewards for every class, bitmask: 1 flak jacket, 2 enemy recognition with binoculars, 4 MG overheat cooldown, 8 adrenaline syringe |

### Activation

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_sprees 63
\rcon vg_fun_killerhp 3
\rcon vg_fun_fear 2000
\rcon vg_fun_crazygravity 1
```

#### Own texts for the announcements

`vg_fun_sprees_texts "vg_sprees.cfg"` reads your own texts from a file in the
server's mod folder (from the disk only, never out of a pk3), at map start and
when the setting changes. `[n]` is the player, `[o]` the other one, `[k]` the
number. A text that is not in the file stays ours, which is translated; yours
are shown to everybody as you write them.

```
# spree1..spree6: 5, 10, ... 30 kills   kills2..kills6: double kill and more
spree1     = ^3[n]^7 is warming up ([k])
kills2     = ^5Two at once: [n]
firstblood = [n] drew first blood from [o]
headshot   = [n] aims well: [o]
revenge    = [n] pays [o] back
ended      = [n] stopped [o] after [k] kills
over       = [n] is done after [k] kills
revives    = [n] has helped [k] up
deaths     = [n] should try another map ([k])
```

*Deutsch:* Eigene Texte für die Meldungen: eine Datei neben der Server-Config,
eine Zeile pro Text. `[n]` Spieler, `[o]` der andere, `[k]` Anzahl.

#### Sounds of the announcements

`vg_fun_sprees_sounds 1` plays one of these files with every line, all in
`sound/vanguard/announcer/`. They were made by us from pure arithmetic
(`assets-source/funsounds/announcer.py`) and stand in for spoken lines.

| Event | File |
|---|---|
| 2, 3, 4, 5, 6 and more kills at once | `doublekill` `triplekill` `multikill` `megakill` `monsterkill` |
| 5, 10, 15, 20, 25, 30 and more kills in one life | `killingspree` `rampage` `dominating` `unstoppable` `godlike` `legendary` |
| first kill, first head shot of the round | `firstblood` `firstheadshot` |
| revenge | `revenge` |
| a spree stopped by an enemy, over by his own fault | `spreestopped` `spreeover` |
| revive spree, deaths in a row | `revivespree` `badluck` |

- **Your own sounds:** put files with the same names into a pk3 of your own
  that sorts behind ours (`zz_....pk3`). WAV, **mono**, 16 bit, 22050 or
  44100 Hz, at most 1.3 seconds. ET 2.60b cannot play stereo.
- Several events at once play one after the other; what would come more than
  3.5 seconds late is left out.
- A path in `vg_fun_sprees_sound_*` still wins for its family.

*Deutsch:* `vg_fun_sprees_sounds 1` spielt zu jeder Meldung einen eigenen Ton,
für jede Stufe einen anderen. Eigene Töne: gleiche Dateinamen in ein eigenes
pk3, WAV in Mono, höchstens 1,3 Sekunden. Jeder Spieler kann sie mit
`cg_vgAnnouncer 0` abschalten, mit 2 hört er nur, was ihn selbst betrifft.

A "chaos server": `vg_fun_instantspawn 1`, `vg_fun_infiniteammo 3`,
`vg_fun_nocharge 1`.

### Kill announcements

- **Spree:** every `_step` enemy kills in one life: "X is on a killing
  spree! (5 kills)", then rampage (10), dominating (15), unstoppable
  (20), godlike (25), legendary (30 and more; with step 5).
- **Multikill:** kills within `_multikill_ms` of each other: double,
  triple, multi (4), mega (5), monster kill (6+).
- **First blood:** the first enemy kill of the round (map start or
  restart); warmup kills never count.
- **Revenge:** you kill the enemy who killed you last (once, until he
  gets you again).
- **Spree ended:** a spree of at least `_ended_min` kills ends with any
  death; the line names the enemy who ended it, or just "is over" for
  suicides, falls and team kills.
- **Revive spree:** every `_revive_step` revives of a medic in one life.
- Only kills of **enemies** count; team kills and suicides never feed a
  spree, a multikill or first blood. Every line is translated (EN/DE)
  on the client. Each line is also written to `games.log`:
  `VG_Spree: spree client=3 count=10 text=...` (stats tools, the smoke
  test).
- **Sounds:** `vg_fun_sprees_sounds 1` for ours, see
  [above](#sounds-of-the-announcements). Or each family can play any sound file the clients have,
  e.g. stock `sound/misc/referee.wav` or `sound/osp/fight.wav`, or an
  own voice line in a server pk3. Paths are checked once per change
  (must be `sound/...wav|ogg` and exist), a bad one gets one console
  line and is ignored.

### Killer info

The victim's "Killed by X" centre print becomes "Killed by X (37 HP,
24 m)" (bits 1 and 2). Bit 4 tells the killer "You killed Y from 24 m"
as a popup (not for bots). The health is the killer's at the moment of
the kill (0 when both died). Information a cup player would not have,
so it is a fun feature (and off in cup mode).

### Fear

A player who is about to lose a fight and types `/kill` denies the
enemy his kill. With `vg_fun_fear 2000`, a `/kill` within 2 s of
damage from an **enemy** player is a kill for that enemy, with the
weapon of the last hit (obituary, stats, XP, sprees). Self damage,
falls and team damage do not count. After the window `/kill` is a
normal suicide. Log line: `VG_Fear: victim=5 killer=2 mod=8 ago=640`.

### Instant spawn, infinite ammo, no charge cost

- **Instant spawn** uses the stock instant-respawn path
  (`g_forcerespawn -1`) for players in limbo: a wounded player can
  still be revived; after tapping out (or being gibbed) he respawns
  after `_delay` ms instead of with the next wave. Max lives, LMS and
  the spawn shield still apply. The client's reinforcement timer still
  shows the wave (cosmetic).
- **Infinite ammo**: bit 1 keeps the reserve full (server), bit 2 skips
  the ammo use in pmove, so the clip never empties and cgame predicts
  it (`vg_fun_infiniteammo`, `_explosives` in `CS_VG_FUN`). Covered:
  firearms and launchers (panzer, mortar, flamethrower); grenades only
  with `_explosives 1`. Never the class tools (syringe, pliers,
  dynamite, mines, satchel, smoke, packs): their limit is the charge
  bar.
- **No charge cost** keeps the charge bar full by resetting it every
  frame, exactly like the stock cheat `nostamina` does. The stock team
  limits (`team_maxMines`, ...) stay in force; the airstrike and
  artillery budget is raised by `vg_fun_nocharge_firesupport` (below).
- **Anti-crash:** ET has 1024 entities and the server stops with
  "G_Spawn: no free entities" when they run out. While fewer than
  `vg_fun_nocharge_reserve` slots are free, no-charge and infinite
  grenades pause until packs and grenades have disappeared again.

### Fire support with no charge cost (v0.25.0)

Airstrikes and artillery have two limits in ET: the field op's charge
bar and a **team budget per minute**. With `vg_fun_nocharge 1` the bar
is gone, so only the team budget is left, and field ops (Omni-bots in
particular) use it up within seconds: everybody else then reads "All
available planes are already en-route" or "Insufficient fire support".

`vg_fun_nocharge_firesupport` raises that budget while no charge cost
is on:

| Value | Budget per team and minute |
|---|---|
| `0` | the stock budget (below) |
| `30` (default) | at least 30 airstrikes **and** 30 artillery strikes |
| `60` | at least 60 of each |
| `1`..`600` | at least that many of each |
| `-1` | no limit |

- **The stock budget** (what `0` keeps): `team_maxAirstrikes` /
  `team_maxArtillery` when set; when they are `0` (the default) the
  stock formula: field ops in the team (counted 2 to 6) x players in the
  team x `g_heavyWeaponRestriction` % per minute; with
  `g_heavyWeaponRestriction 0` as well there is no limit at all.
- **Never lower:** the effective budget is the larger of the stock
  budget and this value, so a server that allows more already
  (`team_maxAirstrikes 100`) keeps it, and a server without a limit
  stays without one.
- **Only with no charge cost:** the raised budget counts for a call
  only while the caller's charge bar is covered by `vg_fun_nocharge`
  (fun mode on, his class in `vg_fun_nocharge_classes`). Otherwise the
  stock rule decides, unchanged. A cup server (`vg_fun 0`) never reads
  the cvar.
- **Anti-crash:** every strike spawns about a dozen bombs. While fewer
  than `vg_fun_nocharge_reserve` entity slots are free, the stock
  budget applies again (the same guard that pauses no charge cost).
- **Admin:** `!insanity firesupport <default|1-600|nolimit>` (also
  `fire`, `arty`, `airstrikes`; permission `insanity`), or the
  **FIRE SUPPORT** buttons STANDARD / 30 / MIN / 60 / MIN / NO LIMIT in
  the third INSANITY row of the admin menu's FUN page (the active one
  is green). `/vg_funinfo` and the join line show "fire support 30 per
  minute" next to "no charge cost". A map may set its own value
  (`.vgfun`).

### Crazy gravity

Every `_interval` seconds the player gravity jumps to a random value in
`[_min, _max]` (rounded to 10, at least `_mindelta` away from the last
one), with a countdown in the last `_warn` seconds and a centre print
"Crazy gravity: 450". The value replaces the base like
`vg_fun_gravity`; `vg_fun_lowgrav` still scales it. Only players
(`ps.gravity`, networked, so cgame predicts it); grenades, items and
bodies keep `g_gravity`. Paused matches pause the timer. Switching it
off returns to normal at once. Tip: high values plus normal fall damage
hurt; combine with the fall-damage profile. Log line:
`VG_CrazyGravity: value=450 next=30`, `VG_CrazySpeed: value=150 next=30`
(percent).

### XP tweaks

- `vg_fun_damagexp 2` = 2 XP per 100 damage to living enemies, in the
  skill of the weapon (on top of the kill XP). Only the health actually
  removed counts (no XP for gibbing bodies). Paid in whole points (one
  `xpgain` message per point, not per bullet).
- `vg_fun_classmod_carry` lifts the class check of four skill rewards
  (the skill level is still needed): 1 flak jacket (Explosives level 4,
  half damage from explosives), 2 enemy recognition with binoculars
  (Signals level), 4 faster MG cooldown (Heavy Weapons level), 8 the
  adrenaline syringe (First Aid level 4): it is handed out at spawn, sits
  on weapon bank 7 and has three doses per life; not for bots and not in
  weapon wars. XP is
  per map unless the server keeps it with `g_xpSaver` (bit 4, since
  v0.15.0); the carry-over follows whatever skill levels the player has.

### Admin fun commands (`vg_fun_tyranny`)

`!slap !fling !throw !launch !pip !pop !burn !lol`, and since v0.25.8
`!freeze !disorient !gib !glow !poison !shake !rocket !moon !party
!switch !revive !give !dw !crybaby !chicken !disguise` (`src/game/g_vg_fun_fx.c`), are admin commands
(own permissions, admin log, protection rule) that only run with
`vg_fun 1` and `vg_fun_tyranny 1`; full description, tunables
(`vg_fun_tyranny_*`) and permissions in `docs/ADMIN.md` ("Fun
commands"). `vg_fun_tyranny` is cup-locked like every fun cvar and
deliberately **not** map-settable. While it is on, `vg_funinfo` lists
"admin fun commands". Code `src/game/g_vg_fun_admin.c`, headless test
`tests/fun_c/admin_smoke.sh` (shares `tests/fun_c/smoke_lib.sh` with
`smoke.sh`).

### Test tool `vg_funtest` (rcon, `sv_cheats 1` only)

`vg_funtest hurt <victim> <attacker> <damage> [mod]` simulates a hit,
`vg_funtest kill <slot>` a `/kill`, `vg_funtest show <slot|all>` prints
health, limbo, gravity, charge bar, clip/reserve and some XP,
`vg_funtest tp <slot> <x> <y> <z> [yaw] [pitch]` teleports a living player
(v0.15.0, puts bots onto a trip mine wire for the rig test). Made for
`tests/fun_c/smoke.sh` (bots cannot aim on command); refused without
`sv_cheats 1`, every use logged (`VG_FunTest:`).

## Fun mode: explosives & projectiles (v0.13.0)

Five more fun features around grenades, rockets and dynamite, all in
`src/game/g_vg_fun_explosives.c` (server only, no cgame change) with
the maths in the SDK-free `src/game/g_vg_fun_explosives_core.c`
(unit-tested in `tests/funexplosives/`). One-line hooks: `g_cmds.c`
(`Cmd_Activate2_f`), `g_weapon.c` (`FireWeapon`, `G_ArmDynamite`,
`Bullet_Fire_Extended`), `g_combat.c` (`player_die`, `G_RadiusDamage`,
`etpro_RadiusDamage`). Same rules as the pack above: every cvar **off
by default**, **ignored on cup servers** (`vg_fun 0`), read once per
frame (`vg_FunB_Refresh()`), clamped to its range, settable by maps
([map settings](#for-mappers)). Only stock assets.

### Grenade kicking

Walk up to a grenade, smoke can, airstrike canister, dynamite or
satchel and press `+activate` to kick it away.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_kick` | 0 | 0 | 0..127 | What can be kicked (bitmask): 1 hand grenades, 2 rifle grenades, 4 smoke grenades, 8 airstrike canisters, 16 dynamite that is not armed, 32 satchels, 64 armed dynamite (may bypass objective announcements, see below). `15` = everything but dynamite and satchels, `63` = everything but armed dynamite |
| `vg_fun_kick_force` | 500 | 500 | 100..2000 | Kick speed in units/s |
| `vg_fun_kick_lift` | 200 | 200 | 0..1000 | Extra upward speed in units/s |
| `vg_fun_kick_range` | 80 | 80 | 32..160 | Reach from the player's body in units |
| `vg_fun_kick_angle` | 30 | 30 | 5..90 | Half-angle (degrees) of the horizontal cone around the facing direction |
| `vg_fun_kick_cooldown` | 1000 | 1000 | 100..10000 | ms between two kicks of one player |
| `vg_fun_kick_owner` | 0 | 0 | 0..2 | 0 the thrower keeps the kills, 1 the kicker becomes owner, 2 only for an enemy's projectile (kick it back) |
| `vg_fun_kick_classes` | 0 | 0 | 0..31 | Classes that may kick (bit 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops; 0 = all) |
| `vg_fun_kick_teams` | 3 | 3 | 1..3 | Whose projectiles: 1 own team's, 2 enemy's, 3 both |

- Reach: at most `_range` from the body, inside `±_angle` of where the
  player faces (horizontal), at most 64 units above/below, no wall in
  between; the nearest such projectile is kicked. Direction: the view
  direction with the pitch clamped (looking down = flat kick along the
  floor, looking up = at most a 60° lob) plus `_lift`.
- Order on `+activate` (fresh press only): body dragging, then the
  kick, then the stock shove / uniform stealing. A player standing
  closer on the activate line is shoved instead, so `vg_fun_shove`
  keeps working next to a grenade.
- Fuses keep running (a kicked grenade still explodes on time, kicked
  armed dynamite keeps ticking).
- Armed dynamite is kickable only with bit 64 (not part of `63`). A
  kick ends its plant: if it was armed on an objective, the kick sends
  the same "defused" script event as a defuse (no XP, log line
  `VG_Kick: unplant <client> <entity> <objective>`), so the map knows the
  objective is free. Players read "Dynamite kicked away from ..., still
  live!" without the "defused" voice, and it leaves the dynamite list of
  `vg_fun_dynamite_timer`, which is about objectives. The kicked
  dynamite can no longer destroy any objective wherever it lands. It
  still explodes and hurts players. Why the extra bit: moving armed
  dynamite after the planted / defused flow has run bypasses the
  objective announcements, so a server has to ask for it.
- Dynamite and satchels never change owner (their team decides who may
  defuse / detonate them). With `_owner 1`/`2` the other projectiles
  also take the kicker's team for friendly-fire rules and smoke colour.
- Bots never kick. Every kick is logged: `Kick: <client> <entity> <weapon>`.

### Party panzer and medpack panzer

One panzerfaust / bazooka shot fires a pattern of rockets; a panzer
that keeps killing its owner turns into a med-pack launcher.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_partypanzer` | 0 | 0 | 0/1 | Party panzer on |
| `vg_fun_partypanzer_pattern` | `10001/01010/00100/01010/10001` | same | up to 5×5 | Rows of `1`/`0` (also `x` `o` `*` / `.` `-`), top row first, rows separated by `/` (maps: `+`). Default: an X of 9 rockets |
| `vg_fun_partypanzer_spread` | 3 | 3 | 0.5..20 | Degrees between two neighbouring cells |
| `vg_fun_partypanzer_damage` | 1.0 | 1.0 | 0..2 | Damage multiplier of every pattern rocket (0 = harmless fireworks) |
| `vg_fun_partypanzer_max` | 9 | 9 | 1..25 | Rockets per shot at most |
| `vg_fun_partypanzer_maxlive` | 60 | 60 | 10..300 | Rockets alive on the whole map at most (extra cells are skipped) |
| `vg_fun_partypanzer_cooldown` | 0 | 0 | 0..60000 | ms between two patterns of one player (a shot in between is one normal rocket) |
| `vg_fun_partypanzer_teams` | 3 | 3 | 1..3 | 1 Axis, 2 Allies, 3 both |
| `vg_fun_panzer_suicides` | 0 | 0 | 0..50 | After this many panzer self-kills on the map the player's panzer fires med packs (0 = off) |
| `vg_fun_panzer_medpack_count` | 1 | 1 | 1..5 | Med packs per shot (fanned out 6° apart) |
| `vg_fun_panzer_medpack_speed` | 900 | 900 | 200..2500 | Launch speed of the packs in units/s |

- The stock rocket becomes the first rocket of the pattern; the rest
  leave the same muzzle as one volley. Extra rockets cost no ammo. An
  invalid pattern (typo, more than 5 rows/columns) fires one rocket and
  prints one warning in the server console.
- Medpack panzer: the counter is per player and per map (reset on map
  change and reconnect) and only counts while the feature is on. The
  packs are normal medic packs (pick-up, healing, 30 s sink). The
  player gets one centre-print when the switch happens.

### Rocket physics: speed, gravity, guided, homing

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_rocket_speed` | 0 | 0 | 0, 300..6000 | Rocket speed in units/s (0 = stock 2500) |
| `vg_fun_rocket_gravity` | 0 | 0 | 0, 50..3000 | Rockets fall like a mortar shell, units/s² (800 = player gravity; 0 = straight line) |
| `vg_fun_rocket_guided` | 0 | 0 | 0..2 | 1 guided (follows the shooter's crosshair), 2 homing (seeks the nearest visible enemy in front of it) |
| `vg_fun_rocket_guided_speed` | 1200 | 1200 | 0, 300..6000 | Speed of guided/homing rockets (0 = `vg_fun_rocket_speed`) |
| `vg_fun_rocket_turnrate` | 120 | 120 | 10..720 | How fast a steered rocket turns, degrees/s |
| `vg_fun_rocket_steer_delay` | 150 | 150 | 0..2000 | ms of straight flight before steering starts |
| `vg_fun_rocket_homing_range` | 2000 | 2000 | 200..8000 | Seeker range in units |
| `vg_fun_rocket_homing_angle` | 60 | 60 | 5..180 | Seeker cone half-angle in degrees |
| `vg_fun_rocket_homing_warn` | 1 | 1 | 0/1 | Centre-print "Homing rocket locked on you!" to the target (once per rocket) |
| `vg_fun_rocket_maxsteered` | 16 | 16 | 1..64 | Steered rockets on the map at most (more fly straight) |

- Applies to panzerfaust and bazooka rockets, including party-panzer
  rockets. Guided rockets fly straight on when the shooter dies.
  Homing ignores players with the spawn shield and disguised covert
  ops, and keeps its target while it stays visible and in range.
- Gravity and steering are computed on the server every frame and sent
  as a new straight segment; the client draws the curve with its stock
  interpolation, no client change. The rocket keeps the stock 20 s
  lifetime.

### Shootable projectiles

Bullets and explosions can blow up rockets in flight, grenades,
satchels, dynamite and airstrike canisters.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_vulnerable` | 0 | 0 | 0..255 | What can be shot (bitmask): 1 rockets, 2 hand grenades, 4 rifle grenades, 8 airstrike canisters (before the strike is called: cancels it), 16 satchels, 32 unarmed dynamite, 64 armed dynamite, 128 mortar shells |
| `vg_fun_vulnerable_health` | 20 | 20 | 1..500 | Hit points of a projectile |
| `vg_fun_vulnerable_size` | 12 | 12 | 2..64 | Hit radius for bullets in units |
| `vg_fun_vulnerable_splash` | 1 | 1 | 0/1 | Explosions damage projectiles too (linear fall-off, line of sight) |
| `vg_fun_vulnerable_team` | 0 | 0 | 0/1 | 0 only enemies' projectiles can be hit, 1 everyone's |
| `vg_fun_vulnerable_credit` | 0 | 0 | 0/1 | 0 the owner keeps the kills of the explosion, 1 the player who destroyed it takes the projectile over (kills, owner and team, so friendly fire works as if he had thrown it); dynamite always stays with its planter (its team decides which objective it destroys) |
| `vg_fun_vulnerable_delay` | 100 | 100 | 0..2000 | ms from "destroyed" to the explosion |

- A destroyed projectile explodes where it is, with its normal damage
  (planted armed dynamite blown on the objective destroys it — that is
  why armed dynamite is a separate bit).
- Bullets are tested against the projectile where the shooter saw it
  (his command time, up to 400 ms back), so fast rockets can actually
  be hit. The bullet itself is not stopped.
- Log line per destroyed projectile: `Projectile_Destroyed: <by> <entity> <weapon>`.

### Dynamite: fuse and chain reaction

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_dynamite_time` | 0 | 0 | 0, 5..120 | Fuse of armed dynamite in seconds (0 = stock 30) |
| `vg_fun_dynamite_chain` | 0 | 0 | 0..2 | 1 an exploding dynamite sets off other dynamite nearby, 2 any explosion does |
| `vg_fun_dynamite_chain_radius` | 0 | 0 | 0, 32..2000 | Chain radius in units (0 = the blast's own splash radius) |
| `vg_fun_dynamite_chain_delay` | 300 | 300 | 0..5000 | ms between the blast and the chained explosion |
| `vg_fun_dynamite_chain_unarmed` | 0 | 0 | 0/1 | Unarmed dynamite chains too |
| `vg_fun_dynamite_chain_team` | 0 | 0 | 0..2 | 0 any team's dynamite, 1 only the blast's team, 2 only the other team |

- A chained armed dynamite explodes through its normal timer: on an
  objective it destroys it exactly as if its fuse had run out (map
  scripts, announcements, XP). A wall between blocks the chain. The
  stock rule that frees other dynamite on the **same** objective when
  it is destroyed still applies.
- Fuse: the engineer gets "Dynamite is now armed with a N second timer!".
  The dynamite's pulsing light still speeds up as for 30 s (client
  side, cosmetic) and Omni-bot keeps its own 30 s estimate. Map scripts
  that count 30 s themselves are not adjusted.

### Activation (example)

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_kick 15
\rcon vg_fun_partypanzer 1
\rcon vg_fun_rocket_guided 2
\rcon vg_fun_vulnerable 31
\rcon vg_fun_dynamite_time 15
\rcon vg_fun_dynamite_chain 1
```

### Diagnostic

With `developer 1` the server log gets:

```
VG_Kick: nothing kickable in view client=0 at=(790 2184 -519)
VG_Kick: candidate 321 weapon=29 at (817 2181 -544) dist=66 not in cone/range
VG_Panzer: party client=0 rockets=9
VG_Panzer: selfkill client=4 count=1
VG_Panzer: medpacks client=4 count=1
VG_Rocket: homing lock rocket=313 target=9
VG_Vuln: bullet hit missile=301 weapon=5 team=1 owner=3 by=0 byteam=2 damage=18 hp=2
VG_Dyna: chain dynamite=287 armed=1 dist=140 delay=300
```

Always logged (log file): `Kick:`, `Projectile_Destroyed:`, `Dynamite_Chain:`.

## Fun mode: items & classes (v0.13.0)

Six fun features around weapons, packs and classes. Server only (no
cgame change, every client understands what they do); one file per
feature (`src/game/g_vg_fun_drop.c`, `_pickany.c`, `_packthrow.c`,
`_adrenshare.c`, `_classsteal.c`, `_livesteal.c`), the cvars in
`src/game/g_vg_fun_a.c`, the maths (behind cone, pack velocity, charge
bar, hold progress) in the SDK-free `src/game/g_vg_fun_a_core.c`
(unit-tested in `tests/fun_a/`). One-line hooks: `g_items.c`
(`G_CanPickupWeapon`, `G_GetPrimaryWeaponForClient*`, `Touch_Item`;
`G_DropWeapon` now returns the dropped item), `g_weapon.c`
(`Weapon_Medic`, `Weapon_MagicAmmo`, `Weapon_AdrenalineSyringe`),
`g_cmds.c` (`Cmd_Activate2_f`), `g_active.c` (`G_RunClient`),
`g_client.c` (`SetWolfSpawnWeapons`). Same rules as above: every
feature **off by default**, **ignored on cup servers** (`vg_fun 0`),
read once per frame (`vg_FunA_Refresh()`), clamped to its range,
settable by maps ([map settings](#for-mappers)). Only stock models
(the stock weapon, grenade and ammo-pack items).

### Drop and give items (`/vg_drop`)

`/vg_drop weapon` drops the weapon in your hands (like the stock drop
on death: with its loaded clip, the receiver gets it with the stock
pickup), `/vg_drop nade` tosses grenades for a teammate, `/vg_drop clip`
a magazine of the weapon in your hands (taken from your reserve). The
clip lies flat on the ground as VanguardMod's own magazine model (by
wahke) in the dropper's team look: `models/vanguard/clip/clip_axis.md3`
(MP40-style) or `clip_allies.md3` (Thompson-style), sources in
`assets-source/clip/`. It is still the stock ammo-pack item underneath
(`s.modelindex2` only swaps the drawn model), so pickup, item scale and
highlight are unchanged. Without an argument: grenades if a grenade is
in your hand, else the weapon. Short forms `w`, `n`/`g`, `c`/`ammo`.
Binding: Options → Controls → VANGUARDMOD (v0.15.0) has Drop Ammo
(Magazine) = `vg_drop clip`, Drop Weapon and Drop Grenade; by hand e.g.
`bind MOUSE5 "vg_drop clip"` (the old example `g` was the stock command
map key). Suggested keys: `docs/INSTALL_CLIENT.md`, "Key bindings".

Rules: alive, on a team, weapon ready (not while firing, reloading,
switching, on a mounted MG or with a cooked grenade); knife, tools and
class items stay with you. A dropped grenade or clip is picked up like
any item (touch with `cg_autoactivate 1`, else `+activate`); a clip
fits the weapon it came from and its other-team twin (MP40/Thompson
etc.). For `vg_fun_drop_teamonly` seconds only the dropper's team can
take a drop; after `vg_fun_drop_lifetime` seconds it disappears.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_drop` | 0 | 0 | 0..7 | What may be dropped (bitmask): 1 weapon, 2 grenades, 4 clips. `7` = all |
| `vg_fun_drop_weapons` | 1 | 1 | 1..3 | Which weapons: 1 primary, 2 pistol, 3 both |
| `vg_fun_drop_cooldown` | 1500 | 1500 | 250..60000 | ms between two drops of one player |
| `vg_fun_drop_self_grace` | 3000 | 3000 | 0..60000 | ms the dropper cannot re-take his own grenade/clip drop by touch (0 = he may take it back at once; `+activate` always works) |
| `vg_fun_drop_teamonly` | 10 | 10 | 0..60 | Seconds only the dropper's team may pick a drop up (0 = everyone at once) |
| `vg_fun_drop_lifetime` | 30 | 30 | 5..120 | Seconds a dropped grenade/clip stays on the ground |
| `vg_fun_drop_nades` | 1 | 1 | 1..5 | Grenades per `/vg_drop nade` |
| `vg_fun_drop_clips` | 1 | 1 | 1..5 | Magazines per `/vg_drop clip` |
| `vg_fun_drop_max` | 32 | 32 | 1..128 | Dropped grenades/clips on the whole map at once |
| `vg_fun_drop_perplayer` | 4 | 4 | 1..16 | Dropped grenades/clips of one player at once |

### Any class picks up any weapon

With `vg_fun_pickany 1` a medic can take the panzer a soldier dropped
(or any other primary of any class), as long as his class and the
weapon's group are allowed. He swaps it for his own primary, exactly as
in stock. The heavy-weapon caps (`team_maxPanzers` & co.,
`g_heavyWeaponRestriction`) stay in force. At the next spawn the player
gets his class's own weapon back. Kills give the XP of the weapon (a
medic's panzer kill is heavy-weapons XP, as ET routes XP anyway).

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_pickany` | 0 | 0 | 0/1 | On/off |
| `vg_fun_bothsmg` | 0 | 0 | 0/1 | MP40 **and** Thompson: who spawns with one of them gets the other as well, with its own ammo, on the same weapon key. Independent of `vg_fun_pickany`; not in weapon wars and game modes, not for bots. *Deutsch:* MP40 und Thompson gleichzeitig |
| `vg_fun_pickany_classes` | 0 | 0 | 0..31 | Classes that may (bit 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops; 0 = all) |
| `vg_fun_pickany_weapons` | 15 | 15 | 1..15 | Weapon groups: 1 SMGs/rifles, 2 rifle-grenade rifles, 4 scoped rifles, 8 heavy weapons (panzer, MG, mortar, flamethrower) |

### Pack throwing

Throw health and ammo packs further and higher. The stock throw is 75
units/s along the view plus a hop of 50, with the view pitch clamped to
30 degrees. With the stock values (1.0 / 30 / 0) the code is not
touched at all.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_packthrow` | 1.0 | 1.0 | 0.5..10 | Multiplier of the throw speed along the view (1.0 = stock) |
| `vg_fun_packthrow_pitch` | 30 | 30 | 30..89 | Steepest throw angle in degrees (30 = stock; higher = lobs) |
| `vg_fun_packthrow_up` | 0 | 0 | 0..600 | Extra upward speed |
| `vg_fun_packthrow_packs` | 3 | 3 | 1..3 | Which packs: 1 health, 2 ammo, 3 both |

### Medics share adrenaline

A medic with adrenaline can give the dose to the teammate he aims at:
by firing the adrenaline syringe at him (`vg_fun_adrenshare` bit 1),
with the command `/vg_adrenother` (bit 2), or `+activate` with the
syringe in hand (bit 4). Every way costs the same charge as a normal
adrenaline shot. The teammate gets `vg_fun_adrenshare_duration` ms of
adrenaline (a running dose is extended, never stacked).

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_adrenshare` | 0 | 0 | 0..7 | Ways (bitmask): 1 fire the syringe at a teammate, 2 `/vg_adrenother`, 4 `+activate` |
| `vg_fun_adrenshare_range` | 96 | 96 | 32..512 | Reach in units |
| `vg_fun_adrenshare_duration` | 10000 | 10000 | 1000..30000 | Adrenaline time for the teammate in ms |
| `vg_fun_adrenshare_self` | 0 | 0 | 0/1 | The medic also gets a dose |
| `vg_fun_adrenshare_xp` | 1 | 1 | 0..10 | First-aid XP per share |

### Take over the class of a dead teammate

Hold `+activate` on a teammate's body (the body that stays after he
went to limbo, the same bodies covert ops take uniforms from) for
`vg_fun_classsteal_ms`. You then play his class: class tools, model,
abilities and, if your new class may carry it, the primary he had
chosen. The body counts as looted (no second take-over, no uniform for
an enemy covert op). Enemy bodies still work for the stock uniform
steal.

Fairness: the charge bar of the new class starts empty (unless
`vg_fun_classsteal_charge 1`), so a take-over never skips a charge
time; the guns start empty by default (`vg_fun_classsteal_ammo`); the
class limits stay in force (`vg_fun_classsteal_limits`).

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_classsteal` | 0 | 0 | 0/1 | On/off |
| `vg_fun_classsteal_ms` | 2500 | 2500 | 250..10000 | Hold time in ms |
| `vg_fun_classsteal_classes` | 0 | 0 | 0..31 | Classes that can be taken over (bitmask as above, 0 = all) |
| `vg_fun_classsteal_ammo` | 0 | 0 | 0..2 | Loadout: 0 guns empty, 1 one clip per gun, 2 full spawn loadout |
| `vg_fun_classsteal_keep` | 1 | 1 | 0/1 | 1 you respawn as the new class, 0 back to your own class |
| `vg_fun_classsteal_charge` | 0 | 0 | 0/1 | 1 keep your charge bar instead of starting empty |
| `vg_fun_classsteal_limits` | 1 | 1 | 0/1 | Respect `team_maxMedics` & co. |

### Steal a uniform from behind (victim stays alive)

A covert op sneaks up behind a living enemy (within
`vg_fun_livesteal_range` units, inside a cone of
`vg_fun_livesteal_cone` degrees around the direction straight out of
his back), aims at him and holds `+activate` for
`vg_fun_livesteal_ms`. The enemy lives on; the covert op wears his
uniform exactly as after a stock steal from a body. If the victim turns
round, the thief steps out of the cone or reach, or lets go, the steal
starts over ("Uniform steal interrupted"). Not from spawn-shielded
players, not while carrying an objective. The victim is told
("Someone stole your uniform!") without the thief's name.

| Cvar | Cup default | Fun default | Range | Description |
|---|---|---|---|---|
| `vg_fun_livesteal` | 0 | 0 | 0/1 | On/off |
| `vg_fun_livesteal_ms` | 3000 | 3000 | 500..15000 | Hold time in ms |
| `vg_fun_livesteal_range` | 64 | 64 | 32..128 | Reach in units |
| `vg_fun_livesteal_cone` | 90 | 90 | 30..180 | Width of the "behind" cone in degrees |
| `vg_fun_livesteal_cooldown` | 10000 | 10000 | 0..120000 | ms before the same covert op can steal again |
| `vg_fun_livesteal_notify` | 1 | 1 | 0/1 | Tell the victim |
| `vg_fun_livesteal_xp` | 5 | 5 | 0..20 | Covert-ops XP per steal |

### Activation (example)

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_drop 7
\rcon vg_fun_pickany 1
\rcon vg_fun_packthrow 2
\rcon vg_fun_packthrow_pitch 60
\rcon vg_fun_adrenshare 7
\rcon vg_fun_classsteal 1
\rcon vg_fun_livesteal 1
```

### Diagnostic

With `developer 1` the server log gets `VG_FunA:` lines, for example:

```
VG_FunA: drop weapon client=0 weapon=5 clip=4
VG_FunA: drop nade client=0 weapon=4 n=1 left=3
VG_FunA: drop pickup kind=2 client=0 given=1 left=0
VG_FunA: packthrow client=5 pack=2 vel=(128 169 100)
VG_FunA: adrenshare medic=0 target=5 how=activate until=365450
VG_FunA: classsteal client=0 from=3 class=1->3 weapon=3 ammo=0 keep=1
VG_FunA: livesteal thief=0 victim=2 class=2
VG_FunA: pickany spawnfix client=0 weapon=5 -> 3
```

Always logged (log file): `VG_Drop:`, `VG_AdrenShare:`,
`VG_ClassSteal:`, `VG_LiveSteal:`.

## Fun mode: the Venom rotary gun (v0.14.0)

> **Available once the weapon assets are installed.** The code is in the
> mod, but VanguardMod ships **no** model, texture or sound for the
> Venom yet; the owner delivers original or freely licensed ones later.
> Until then the server reports `vg_fun_venom_available 0` and refuses
> every way to hand the gun out ("Venom assets not installed").

The Venom is a heavy gun with rotating barrels: holding fire first
**spins the barrels up** (no shot yet), then it **fires continuously**
while the barrels stay at full speed, and after letting go they **spin
down**. Pressing fire again during the spin-down starts from the
current speed, so short pauses cost little. Optionally it **overheats**
like the mobile MG42. It is a fun-mode weapon only:

- the weapon war **`venom`** (`vg_fun_weaponwar venom`, `!war venom`)
  gives it to everyone as the only firearm;
- **`vg_fun_venom`** (the `!insanity` flag `venom`) replaces the
  soldier's mobile MG with it (1) or gives it to everyone (2: soldiers
  with an MG get it instead, everyone else in addition, in hand).

It is in no class table, so it never shows in the limbo menu, has no
map item, is never dropped and cannot be picked up. On a cup server
(`vg_fun 0`) nothing can hand it out, and anyone who still holds it
(e.g. after a mode change) loses it at once. It sits in weapon bank 9.

Clean-room: only the general idea of a rotary gun was used; all numbers
are our own (derived from ETLegacy's own mobile MG42 row), nothing was
taken from another mod's code, weapon files or assets.

### Settings

| Cvar | Default | Range | What |
|---|---|---|---|
| `vg_fun_venom` | 0 | 0..2 | 0 off, 1 soldiers' mobile MG becomes the Venom, 2 everyone gets it |
| `vg_fun_venom_spinup` | 600 | 0..3000 | ms from still to full barrel speed (0 = fires at once) |
| `vg_fun_venom_spindown` | 1000 | 100..5000 | ms from full speed to still |
| `vg_fun_venom_firerate` | 40 | 25..200 | ms between shots at full speed (40 = 1500 rounds/min; MG42: 50) |
| `vg_fun_venom_damage` | 14 | 1..100 | damage per bullet (MG42: 18), falls off with distance like an SMG |
| `vg_fun_venom_spread` | 900 | 0..4000 | spread (SMG ~400, undeployed MG42 2500); crouch/prone bonus as for the MG |
| `vg_fun_venom_clip` | 150 | 10..500 | rounds per belt |
| `vg_fun_venom_ammo` | 300 | 0..999 | reserve rounds at spawn and maximum carried (at least one belt) |
| `vg_fun_venom_heat` | 1 | 0/1 | overheating on |
| `vg_fun_venom_heat_time` | 4000 | 500..20000 | ms of continuous fire until it overheats (MG42: 1500) |
| `vg_fun_venom_cooldown` | 800 | 100..10000 | heat ms cooled per second (full gun cool after 5 s) |
| `vg_fun_venom_heat_recovery` | 2500 | 500..10000 | ms the overheated gun stays locked (MG42: 2000) |
| `vg_fun_venom_available` | (read-only) | 0/1 | 1 when the asset check at map start found every required file |

Why these defaults: 14 damage every 40 ms is 350 damage per second,
just below the MG42's 360, paid for by the 0.6 s spin-up (the MG42
fires on the first click) and by not having to deploy. Body hits only,
like the mobile MG (no headshot bonus). Kills show "was shredded by
X's Venom" (`MOD_VENOM`, heavy-weapons XP; the weapon statistics count
the Venom under the MG42 because the stats protocol has a fixed weapon
list). Every value is clamped to its range and can be set per map
([map settings](#for-mappers)).

### How it works (netcode)

The spin runs in pmove on the server and in the client's prediction
from the same inputs, so both agree bit for bit. It is stored in
`ps.stats[STAT_VG_VENOM_SPIN]` (slot 10 of the networked stats array,
signed 16 bit, 0..30000 = full speed); no engine change is needed. The
"wants to spin" input is `EF_FIRING` (fire held, ammo, weapon ready,
not leaning or zooming), which other clients also receive, so cgame
simulates other players' barrels and sounds with the same rules. The
settings reach the client as one packed key `vgv` in the `CS_VG_FUN`
configstring and are written into the Venom's weapon-table row on both
sides (fire interval, belt, reserve, heat, damage, spread). An admin's
change can take up to 250 ms to reach the prediction.

While the barrels spin up the weapon stays ready (no shot, no ammo use,
weapon switch allowed; switching stops the barrels). An empty gun does
not spin up: it clicks and reloads at once. The heat uses the stock MG
heat code and HUD bar with the Venom's own numbers.

### Sound and animation

The client plays a small state machine per player: spin-up sound once
when the barrels start, the firing loop while bullets leave the gun
(not while overheated or empty), spin-down sound once on release; a
re-press cuts the spin-down off. Far away the distant loop replaces
the near one when that file exists. Player models use the mobile MG42
animations; the first-person view uses the stock MG42 hands and their
animation table; the muzzle flash and brass are the stock MG ones.

### Asset contract

The code expects exactly these files (in the mod pk3). **Required:**
all must exist, or the gun stays off and the client never loads it.

| File | What |
|---|---|
| `weapons/venom.weap` | weapon definition (ships with the code) |
| `models/weapons2/venom/v_venom.md3` | first-person model, hangs on `tag_weapon` of the stock MG42 hands, carries `tag_barrel` |
| `models/weapons2/venom/venom.md3` | world model, carries `tag_barrel` |
| `sound/weapons/venom/venom_spinup.wav` | barrels spin up |
| `sound/weapons/venom/venom_fire.wav` | firing loop (seamless) |
| `sound/weapons/venom/venom_spindown.wav` | barrels spin down |
| `sound/weapons/venom/venom_reload.wav` | reload |
| `icons/iconw_venom.tga` | HUD / kill feed icon |
| `icons/iconw_venom_1_select.tga` | weapon selection icon |

**Optional** (used when present, silently skipped otherwise):
`models/weapons2/venom/v_venom_barrel.md3` and `venom_barrel.md3`
(rotating barrels, origin on the barrel axis, rolled around +X of
`tag_barrel`; without them the barrels are part of the gun model),
`sound/weapons/venom/venom_fire_far.wav` (distant loop),
`sound/weapons/venom/venom_empty.wav` (own empty click).
**Reserved** (in the wishlist, not loaded): `venom.tga` (loaded through
the models' shaders), `venom_pickup.md3` / `venom_pickup.wav` (no map
item), `gfx/limbo/venom_card.tga` (not in the limbo menu), and own
first-person hands `v_venom_hand.md3` + `weapon.cfg` (then point
`handsModel` and `weaponConfig` in `venom.weap` at them).

The server checks the required list once per map start
(`trap_FS_FOpenFile`); since every client downloads the same mod pk3,
"the server has them" equals "every client has them".

### Bots

Omni-bot only knows its fixed weapon list, so the Venom is reported to
bots as the **Thompson**; a bot that carries the Venom and no real
Thompson uses the Venom for "Thompson" requests (weapon choice, ammo,
heat). Not the mobile MG42, although that would be the obvious match:
the bot scripts rate the mobile MG below the pistols (the bot drew its
pistol in a Venom war) and their mobile-MG map goal waits for a
deployed MG, which the Venom does not have. The SMG behaviour (hold
fire on a target, reload on a low belt) is what a Venom carrier needs.
A bot that carries a real Thompson and the Venom (allied non-soldier
with `vg_fun_venom 2`) keeps using its Thompson.

### Diagnostic

- `vg_fun_venom_available` shows the asset check; with `developer 1`
  the server logs the first missing file once per map
  (`VG_Fun: Venom disabled, assets not installed (first missing: ...)`).
- With `developer 1` the client logs every sound-state change
  (`VG_VENOM snd client N: IDLE -> SPINUP (spin ...)`).
- Rules (spin, sound states, clamping, packing, asset contract, gate)
  are unit-tested in `tests/venom/` (SDK-free `src/game/bg_vg_venom.c`).

## Weapon wars, cameras, `!war` and `!insanity` (v0.14.0)

A community request: "war" and "insanity" settings as other mods have
them, with one admin button per mode. All of it is built on what the
game already has (stock weapons, the stock missile camera, the engine's
PVS portal); the only new things are cvars and two admin commands. Like
every `vg_fun_*` setting it is **off by default and ignored on cup
servers** (`vg_fun 0`).

### Weapon wars v0.14.0

The modes live in one table (`src/game/bg_vg_funwar.c`) that the
server, the client's movement prediction and `!war` all read, so a mode
word means exactly the same everywhere. Mode words are case-insensitive;
a few aliases are accepted (`mp40`/`thompson` = `smg`, `nades` =
`grenade`, `rnade` = `riflenade`, `flame` = `flamethrower`, `syringe` =
`poison`, `arty` = `binoculars`, `luger`/`colt` = `pistol`, `bazooka` =
`panzer`).

| Mode | Weapon (Axis / Allies) | Rules |
|---|---|---|
| `panzer` | Panzerfaust / Bazooka | stays in hand after a shot (v0.10.0) |
| `sniper` | K43 / Garand with scope | (v0.10.0) |
| `rifle` | Kar98 / M1 Carbine **without** rifle grenades | (v0.10.0) |
| `knife` | knife only | (v0.10.0) |
| `grenade` | hand grenades | 4 grenades for **every** class (the soldier's amount, not the class limit), +1 every 5 s up to 4 |
| `riflenade` | GPG40 / M7 rifle grenades | the rifle comes without bullets; 5 grenades, +1 every 5 s up to 5. After the last grenade the stock game switches to the (empty) rifle: press weapon-alt to get the launcher back. Given even with `team_riflegrenades 0` (the admin chose the war) |
| `flamethrower` | flamethrower | 200 fuel (stock) |
| `poison` | syringe | switches [poison syringes](#poison-syringes) on for this war (every other poison setting stays); every class may poison; 11 syringes, +1 every 5 s |
| `smoke` | covert-ops smoke grenade | **choking smoke**: enemies of the thrower inside the cloud lose `vg_fun_weaponwar_smoke_damage` HP per second (wall between = safe); class bar 2x faster |
| `binoculars` | binoculars | **every class** calls artillery with the binoculars (stock: field ops only); class bar 4x faster; the stock team limits (`team_maxArtillery`) stay |
| `pliers` | pliers **instead of** the knife | a pliers hit on an enemy deals `vg_fun_weaponwar_pliers_damage` every `vg_fun_weaponwar_pliers_rate` ms; building, defusing and repairing work as always |
| `mortar` | mortar | stays in hand after a shot (stock: switches away when empty) |
| `smg` | MP40 / Thompson | |
| `mg` | mobile MG42 / Browning | |
| `pistol` | Luger / Colt | covert ops still get the silencer |
| `venom` | Venom rotary gun (both teams) | only with the Venom's assets installed ([the Venom](#fun-mode-the-venom-rotary-gun-v0140)); without them `!war venom` refuses and a `venom` value set through the cvar or a map runs as no war |
| `sten` | MP34 / Sten | also `mp34` |
| `ppsh` | PPSh (both teams) | also without `vg_fun_ppsh`; own settings, see [PPSh](#ppsh) |
| `sten` | MP34 / Sten | silenced, overheats as usual; no button in the admin menu (the row is full) |

Common rules (unchanged from v0.10.0): the change applies at the next
spawn; classes stay selectable and keep health, skills, charge bar and
the class tools that keep a map playable (pliers, dynamite, syringe,
adrenaline, med packs, ammo packs); everything else that kills is
removed. Trip mines, the other kinds of mines and smoke grenades, the
shotgun, Molotov cocktails and bundle grenades go away at once, also from
players who are already alive. `_damage` scales only the war weapon's damage (pliers: the
pliers hit, binoculars: the artillery, smoke: the choking, poison: the
poison ticks), `_reload` its reload time, `_ammo_regen` its refill.

**Why any class can hold any weapon:** in ETLegacy the player
animations are per weapon type in one shared animation script, not per
class, and the charge-bar checks key off the weapon's skill (panzer =
soldier bar, smoke = covert ops bar), not off the class. The three
real class checks a war needs are hooked: binocular artillery (field
ops only in stock), the poison syringe and the pliers damage. Dropped
weapons follow the stock pickup rules (a class may only pick up its own
primary weapons unless `vg_fun_pickany` is on).

**Charge:** `vg_fun_weaponwar_charge` (0 = mode default) makes the class
charge bar fill faster during a war, for every class tool (a medic in a
binocular war gets his med packs back faster too). Server-side, the same
networked value `vg_fun_nocharge` uses, so the client needs no
prediction change.

**Pliers and smoke kills:** the pliers hit is credited as `MOD_KNIFE`
("was stabbed by"), the smoke as `MOD_SMOKEBOMB`: a new means of death
would have to be mirrored in every table of the game (client, Lua,
Omni-bot, stats), the same reason the goomba stomp reuses `MOD_CRUSH`.

**Bots** (Omni-bot 0.9x, oasis, 7 to 11 bots, 120 s per mode on the
test rig, kills counted from `games.log`). Bots fight with what they
hold when Omni-bot treats it as a weapon, and fall back to the knife
(the "bots only knife" effect) when it does not:

| Mode | Bot behaviour | Kills in 120 s |
|------|---------------|----------------|
| `panzer`, `sniper`, `rifle`, `grenade`, `riflenade`, `flamethrower`, `smg`, `mg`, `pistol` | fight normally with the war weapon | 8-17, almost all with the war weapon |
| `knife` | melee and backstabs | 7 |
| `binoculars` | call artillery now and then, otherwise knife | 2 artillery, 5 knife |
| `poison`, `smoke`, `mortar` | do not use syringes, smoke cans or the mortar as weapons (Omni-bot uses them for reviving / cover / map-specific mortar spots): knife only | 3-9, knife |
| `pliers` | hit enemies with the pliers sometimes (the knife is gone), rarely kill | 0 (the only kills came from a mounted MG) |

So `poison`, `smoke`, `mortar` and `pliers` are wars for humans; with
bots only they turn into knife fights (or a quiet map with pliers).
Nothing in the mod can change that: Omni-bot decides which weapon is an
attack weapon in its own scripts.

**Not available:** a shotgun war needs a new weapon (model, sounds,
icons) that ETLegacy does not have. The Venom war exists since v0.14.0
but works only once the Venom's assets are installed (see the Venom
section). Bots see the Venom as a Thompson and fight with it like with
an SMG.

### Missile cam (rocket and mortar)

`vg_fun_missilecam` (bitmask, default 0): **1** rocket (Panzerfaust /
Bazooka), **2** mortar shell, **3** both. While your own rocket or shell
flies, a small picture-in-picture view follows it along its flight path.

- It is ETLegacy's own HUD component **missile camera** (position and
  size in the HUD editor, top left by default). ETLegacy only shows it
  with `sv_cheats 1` or in demos; VanguardMod also shows it when the
  server allows the projectile type. A custom HUD that hides the
  component hides the cam.
- Each player can opt out: `cg_vgMissileCam` (client, default 3, same
  bits; it can only switch off what the server allows).
- The server keeps the projectile and its surroundings in your
  snapshot while it flies (one invisible portal entity per watching
  player, `SVF_PORTAL` + `SVF_SINGLECLIENT`, only while a camera runs
  and only while at least 128 entity slots are free), so the cam does
  not go black when the shell leaves your field of view. Not the
  player flag `SVF_SELF_PORTAL`: the stock engine recurses on it until
  the server crashes.

### Killer cam

`vg_fun_killercam 1` (default 0) with `vg_fun_killercam_time` seconds
(1..10, default 3): after you are killed by another player your view
switches to a chase camera behind and slightly above your killer for
that time, with the banner **KILLER CAM: name**. It ends early when you
are revived, go to limbo or start following someone.

- The server sends you the killer's surroundings during that window
  (same PVS portal as the missile cam), so the killer is visible even
  behind walls.
- **Fallback, decided:** if the killer is not in your snapshot anyway
  (he disconnected, or an older server without the portal), there is
  nothing to film. A frozen picture of where he was a moment ago would
  be a wrong picture, so the normal death view stays and the banner only
  says **Killed by name**.
- Opt-out: `cg_vgKillerCam 0` (client, default 1).
- Fun mode only. While dead you see for a few seconds what your killer
  sees around him; that is the point of a killer cam.

### `!war` and `!insanity`

| Command | Permission (letter) | What it does |
|---|---|---|
| `!war` | `war` (`X`) | shows the running war and all mode words |
| `!war <mode\|off>` | `war` (`X`) | sets `vg_fun_weaponwar` (from the next spawn), announces it |
| `!insanity` | `insanity` (`N`) | lists the switches with their state |
| `!insanity <name>` | `insanity` (`N`) | shows one switch |
| `!insanity <name> <0\|1>` | `insanity` (`N`) | switches it (also `on/off`, `an/aus`), announces it |
| `!insanity firesupport <default\|1-600\|nolimit>` | `insanity` (`N`) | sets `vg_fun_nocharge_firesupport`, the fire-support budget while no charge cost is on (v0.25.0, [above](#fire-support-with-no-charge-cost-v0250)); announces it |

The switches (`!insanity` names; aliases in brackets) and what they set:

| Name | Cvar | On sets |
|---|---|---|
| `instantspawn` (`spawn`) | `vg_fun_instantspawn` | 1 |
| `ammo` (`unlimitedammo`) | `vg_fun_infiniteammo` | 3 (reserve and clip) |
| `nocharge` (`unlimitedcharge`) | `vg_fun_nocharge` | 1 |
| `mortarcam` | `vg_fun_missilecam` | bit 2 |
| `rocketcam` (`panzercam`) | `vg_fun_missilecam` | bit 1 |
| `guided` | `vg_fun_rocket_guided` | 1 (switching it off leaves homing alone) |
| `homing` | `vg_fun_rocket_guided` | 2 |
| `dogtags` | `vg_fun_dogtags` | 1 |
| `poison` | `vg_fun_poison` | 1 |
| `killerhp` (`attackerhealth`) | `vg_fun_killerhp` | bit 1 (the killer's health) |
| `kick` (`kickdynamite`) | `vg_fun_kick` | bits 16 + 64 (unarmed and armed dynamite; the other kick bits stay) |
| `killercam` | `vg_fun_killercam` | 1 |
| `venom` | `vg_fun_venom` | 1 (the soldier's mobile MG becomes the Venom); refused while the Venom's assets are missing, and the listing then says "assets not installed" |
| `tripmines` (`tripmine`, `mines`) | `vg_fun_tripmines` | 1 (v0.15.0, [trip mines](#trip-mines-v0150)); switching it off removes every placed mine |
| `hns` (`hideandseek`, `hidenseek`) | `vg_fun_hns` | 1 (v0.16.0, [Hide 'n Seek](#hide-n-seek-v0160)); also `!hns on/off`; switching it off cancels the round and restores the teams |
| `aircontrol` (`air`, `airaccel`) | `vg_fun_aircontrol` | 1 ([air control](#fun-mode-air-control-and-crouch-slide)); strength stays as configured |
| `slide` (`crouchslide`, `sliding`) | `vg_fun_slide` | 1 ([crouch slide](#fun-mode-air-control-and-crouch-slide)); strength stays as configured |
| `ads` (`aimdownsights`, `ironsights`, `sights`) | `vg_fun_ads` | 1 (v0.25.0, [aim down sights](#fun-mode-aim-down-sights-v0250)); spread, speed, zoom, time and weapons stay as configured |

The announcement does not print the name column: each switch also has
a player label (`label` in `vg_ins_features[]`, `src/game/bg_vg_funwar.c`,
marked `VG_N_`), sent with `vg_TrStr` so every player reads it in their
own language ("switched on: killer cam" / "hat eingeschaltet:
Killerkamera"). Since v0.15.0; v0.14.0 showed the raw command word. A
new switch needs a label and a `de.po` entry (`tests/i18n` and
`tests/funwar` fail otherwise).

- **Whitelist:** the commands can only set the cvars of these two
  tables and `vg_fun_nocharge_firesupport` (values: `default`,
  `1`..`600`, `nolimit`); no cvar name is ever taken from the admin. All other settings
  of a feature (damage, delays, ...) stay as the operator configured
  them.
- **Gates:** the permission; fun mode (`vg_fun 1`, on a cup server the
  command refuses with a message); not during the intermission. No
  `vg_fun_tyranny` needed: these are server settings, like rcon.
- Every change is announced to all players and written to the admin
  log. Neither permission is in a default level below `*`.
- **Map settings:** a change during the map normally replaces the map's
  value. If the map still decides (the admin wrote the value the cvar
  already had), the reply says "this map's settings keep ..." instead of
  pretending success.
- The admin menu (ESC → ADMIN → FUN) has one button per war mode and per
  switch, the active ones highlighted, and the four FIRE SUPPORT buttons
  (v0.25.0).

### Activation (example)

```
\rcon vg_fun 1
\rcon map_restart
\rcon vg_fun_weaponwar smoke
\rcon vg_fun_missilecam 3
\rcon vg_fun_killercam 1
```

### Diagnostic

With `developer 1` the server prints `VG_War: pliers hit ...`,
`VG_War: smoke tick ...` and `VG_Regen: war ammo ...` lines.
`vg_funinfo` lists the war and the cams. Unit tests:
`tests/funwar/run_tests.sh` (mode table, refill/charge maths, the
`!insanity` whitelist, cameras), `tests/admin/run_tests.sh`
(permissions).

## Trip mines (v0.15.0)

An engineer mounts a small mine **on the wall he looks at** (short
reach, 72 units). Since v0.17.0 the placed mine is a **dud until an
engineer of its team arms it with the pliers**, exactly like a stock
landmine (see [Arming with the pliers](#arming-with-the-pliers-v0170);
`vg_fun_tripmines_pliers 0` restores the old automatic arming). Once
armed it **beeps** for `vg_fun_tripmines_arm` ms (default 2 s); then a
thin **wire** spans along the wall's
normal across the corridor to the opposite wall (traced, at most
`vg_fun_tripmines_wire` units, default 512). An **enemy** who touches
the wire gets a short **click**, after `vg_fun_tripmines_delay` ms
(default 0.5 s) the mine **explodes** like a landmine (the stock
landmine blast, `MOD_VG_TRIPMINE` in the kill feed: "X tripped over
Y's trip mine", German "X stolperte über Ys Stolperdraht-Mine").
**Teammates never trigger it.** The **owner** can take it back and an
**enemy engineer** can defuse it with the **pliers** (the stock disarm
cursor and progress bar; the enemy gets the landmine's 4 XP). Once
triggered it can no longer be defused.

- **How to select:** the trip mine is a kind of the landmine (since the
  release after v0.25.8, before it was a weapon of its own): press the
  landmine key `7` again or the Alt Weapon key until it is in your hand,
  see [Kinds of mines](#kinds-of-mines-and-smoke-grenades). The bindable
  command **`vg_tripmine`** jumps to it directly (again switches back;
  without it the server answers why). An engineer without landmines (a
  game mode took them) still gets the trip mine, as the only kind.
- **Limbo panel (v0.16.0):** the engineer's weapon card shows a small
  "+ TRIP MINE" tag (German "+ STOLPERDRAHT-MINE") with the trip mine's
  selection icon while the server hands it out. cgame decides with the
  same `vg_TM_Gate` as qagame, fed from `CS_VG_FUN` (`vg_fun`,
  `vg_fun_tripmines`, `vg_fun_weaponwar`), so it is shown exactly for
  the class and team the panel shows. It is a tag, not a third weapon
  slot: there is nothing to choose (cg_vg_tripmine.c explains why).
- **HUD (v0.16.0):** next to the trip mine icon the HUD shows how many
  more mines you may place right now (the smaller of the player and
  team limits left), like the landmine's count; qagame writes it into
  `stats[STAT_VG_KINDS]` (the weapon uses no ammo).
- **How to place:**
  Aim at a wall and fire. The class charge bar pays for it
  (`vg_fun_tripmines_charge` percent of a full bar, default 50; the
  engineer's level-2 skill makes it cheaper like the landmine). A
  refused placement costs nothing and says why (no wall in reach, floor
  / ceiling, no opposite wall within the wire length, too little room,
  player or team limit).
- **Where it holds:** only on world walls (surface normal at most 0.7
  up or down, so no floors, ceilings or steep slopes), not on sky,
  movers or other entities. It needs an opposite wall at least 16 units
  and at most the wire length away.
- **The blast** is centred on the mine (4 units in front of the wall),
  with `vg_fun_tripmines_damage` / `_radius` (default 250 / 250, the
  landmine's numbers). Someone who touches a long wire far away from
  the mine only gets part of it; cover between him and the mine (a
  crate, a pillar) blocks it as for every explosion.
- **Limits:** `vg_fun_tripmines_per_player` (default 2) and
  `vg_fun_tripmines_per_team` (default 6) placed mines. Unarmed mines
  count too (v0.17.0): they hold their slot until they are armed,
  defused or time out, and the HUD count includes them.
- **Gone when:** an unarmed mine is not armed within 15 s (v0.17.0,
  the owner gets a notice), the owner leaves or changes team, the feature is
  switched off (`vg_fun_tripmines 0` / `!insanity tripmines 0`), the
  map ends. Doors: the wire is re-traced four times a second, a closing
  door shortens it.
- **Who gets it:** living **engineers** in a team, and only engineers
  (owner decision 2026-12-06, v0.16.0). `vg_fun_tripmines_classes` is
  deprecated and ignored: it stays registered (old configs and .vgfun
  files load silently), and a value other than 4 logs
  `VG_Tripmine: vg_fun_tripmines_classes N is deprecated and ignored -
  trip mines are engineer-only` once per map while the feature is on. Not during a weapon war, never on a cup
  server, never bots (Omni-bot ignores the mine, it does not know it).
- **Seeing the wire:** the own team and spectators always see the wire
  (after arming); enemies only with `vg_fun_tripmines_wire_visible 1`
  (default), with 0 they have to spot the mine on the wall.
- **Pause:** a paused match freezes arming, the 15 s unarmed timeout
  and a running trigger delay (the remaining time continues after the
  pause).

### Arming with the pliers (v0.17.0)

Owner request 2026-12-06: "der Stolperdraht-Mine muss man wie eine Mine
auch mit der Zange bearbeiten". With `vg_fun_tripmines_pliers 1` (the
default) a trip mine follows the stock landmine's rules:

| State | What you see | Teammate's pliers (owner included) | Enemy's pliers | Triggers? |
|---|---|---|---|---|
| **unarmed** (just placed) | the mine on the wall, **no wire**, no beep; centre print "Trip mine placed - arm it with your pliers." for the placer | **arm** it: stock pliers cursor, progress bar, "Arming trip mine..." | defuse it (4 XP) | no |
| **arming** (pliers done) | "Trip mine armed.", the beep for `vg_fun_tripmines_arm` ms | owner: take it back (after 1 s); others: refused | defuse it | no |
| **live** | the wire | owner: take it back; others: refused | defuse it | yes |
| **triggered** | click, blast after `vg_fun_tripmines_delay` | too late | too late | - |

- **Numbers (stock landmine, `g_weapon.c`):** 12 progress per pliers
  hit, armed at 250, i.e. about one second of holding fire (21 hits);
  the engineer's explosives skill level 3 doubles the speed (11 hits).
  No XP for arming, like the stock landmine (the kill pays).
- **Every teammate may arm it**, not only the owner: stock
  `G_ArmLandmine` only checks the team. The kill still belongs to the
  owner.
- **The arm delay stays:** `vg_fun_tripmines_arm` now runs after the
  pliers are done, like the stock landmine's two seconds between "armed"
  and live (`G_LandminePrime`). It gives the engineer time to step out
  of the wire's path and keeps the familiar beep.
- **One-second guard:** right after arming nobody can defuse it for
  1 s (stock `G_DisarmLandmine` does the same), so the owner who keeps
  holding fire does not start taking his mine back at once.
- **Unarmed timeout:** a mine nobody arms is removed after 15 s, the
  time after which a stock landmine nobody arms sinks into the ground.
  No charge refund (stock gives none either). Without the timeout a
  forgotten dud would block a slot of the limits for the whole map.
- **Why no wire while unarmed:** a strung wire means "live or about to
  be". The own team always sees live wires, so "mine without wire" reads
  as "not armed yet", and the pliers cursor on it says "arm me". A drawn
  slack wire was considered and rejected: from most angles it looks like
  the live one, and enemies (who may see live wires) should learn no
  more about a dud than about an unarmed stock landmine.
- **Sounds:** while arming you hear the stock pliers working (the
  normal pliers fire sound, as for a landmine); when the pliers are
  done the trip mine's arm beep starts.
- **`vg_fun_tripmines_pliers 0`:** the v0.15.0 / v0.16.0 behaviour, the
  mine arms itself `vg_fun_tripmines_arm` ms after placing. A change
  applies to mines placed afterwards.
- **Server log (developer 1):** `VG_Tripmine: place ... pliers=1`,
  `VG_Tripmine: arm mine=N by=C owner=O live_in=Mms`,
  `VG_Tripmine: expire mine=N owner=O (not armed within 15000ms)`,
  `VG_Tripmine: defuse mine=N by=C owner=O armed=0|1`.

Clean-room: only the general idea of a wall-mounted trip-wire mine was
used; numbers, rules and the weapon file are our own, no code, weapon
file or asset of another mod.

### Settings

| Cvar | Default | Range | What |
|---|---|---|---|
| `vg_fun_tripmines` | 0 | 0/1 | master switch (needs `vg_fun 1`); `!insanity tripmines` |
| `vg_fun_tripmines_classes` | 4 | 0..31 | **deprecated since v0.16.0, ignored**: trip mines are engineer-only (was the class bitmask) |
| `vg_fun_tripmines_arm` | 2000 | 0..10000 | ms from arming to live (beeping meanwhile): from the end of the pliers arming, or with `_pliers 0` from placing |
| `vg_fun_tripmines_wire` | 512 | 16..2048 | longest wire in units (the opposite wall must be closer) |
| `vg_fun_tripmines_damage` | 250 | 1..1000 | blast damage at the mine (landmine: 250) |
| `vg_fun_tripmines_radius` | 250 | 16..1000 | blast radius (landmine: 250) |
| `vg_fun_tripmines_delay` | 500 | 0..5000 | ms from the click to the blast |
| `vg_fun_tripmines_per_player` | 2 | 1..20 | placed mines per player (unarmed ones count) |
| `vg_fun_tripmines_per_team` | 6 | 1..64 | placed mines per team (unarmed ones count) |
| `vg_fun_tripmines_wire_visible` | 1 | 0/1 | enemies see the wire (own team and spectators always do) |
| `vg_fun_tripmines_charge` | 50 | 0..100 | percent of the class charge bar one mine costs (0 = free) |
| `vg_fun_tripmines_pliers` | 1 | 0/1 | 1 = a placed mine must be armed with the pliers by an engineer of its team, like a landmine; 0 = it arms itself (before v0.17.0). New in v0.17.0 |
| `vg_fun_tripmines_assets` | (read-only) | text | own asset files found at map start, `have/total` of the required ones |

All are clamped to their range and can be set per map
([map settings](#for-mappers)).

### Assets and stand-ins (per piece)

Every piece has its own fallback, so the feature works on every
install today and gets nicer piece by piece as own files arrive
(server and client check them separately at map start; the client
uses whatever its mod pk3 contains):

| Piece | Own file (wishlist 3.5) | Stand-in while missing |
|---|---|---|
| world model | `models/vanguard/tripmine/tripmine.md3` + texture `s-mine.jpg` (**shipped** since v0.16.0; a later model may carry `tag_wire` = where the wire leaves; frame below) | stock landmine model, standing on the wall (also when the file is there but does not load) |
| first-person model | `models/vanguard/tripmine/v_tripmine.md3` with the team skins `tripmine_axis.skin` / `tripmine_allied.skin` (**shipped** since v0.16.0) | stock landmine in the landmine hands |
| wire | `gfx/vanguard/tripwire.tga` (one neutral wire) | the team-coloured rope pair `tripwire_axis.tga` / `tripwire_allies.tga` (**shipped**), else the stock thin rail beam tinted steel grey |
| sounds | `sound/vanguard/tripmine/tripmine_place.wav`, `_arm.wav`, `_trigger.wav`, optional `_defuse.wav` | stock W:ET sounds: door lock clunk, grenade timer tick, dry-fire click, item pickup |
| HUD / kill feed icon | `icons/iconw_tripmine.tga` | the selection icon below, else the landmine icon |
| selection icon | `icons/iconw_tripmine_1_select.tga` (**shipped**) | landmine selection icon |
| explosion | (none planned) | stock landmine blast |

**Model frame (v0.16.0, both the delivered model and the stand-in):**
local **+X** points out of the wall along its normal, local **+Z** is
"up" along the wall (world up projected into the wall; on a floor or
ceiling world +X instead), local +Y completes a right-handed frame
(`vg_TM_AxisFromNormal` in `src/game/bg_vg_tripmine.c`, shared by
qagame and cgame). Both models were built for this frame: the stock
landmine has its cylinder axis on +X from x = 0 (fuse at x = 12..15.3);
the delivered `tripmine.md3` (measured from its vertices: one frame,
one surface `s-mine`, no tags) has its square mounting block at
x = -1.17..2.69, the body up to x = 8.6, the fuse neck with two flat
levers in its x/z plane (so they stand upright on the wall) and the
igniter whose tip at x = 16 carries three trip prongs (to x = 16.97).
cgame therefore draws the delivered model 1.17 units further out of the
wall (`VG_TM_OWN_BASE_X`), so the block's back face lies flush on the
wall. The **emitter**, where the wire leaves, is the igniter tip:
17.17 units out of the wall, centred (`VG_TM_EMIT_*`). The server
traces the wire from that point and cgame draws it from there, so the
visible wire is the wire that triggers. With the landmine stand-in
(model failed to load) the drawn wire starts at the landmine's fuse
(14, 0, 1.5) and runs parallel to the server's line. The entity box
for the pliers covers both models (x 0..18.5 out of the wall, +-5
across). Before v0.16.0 the landmine was drawn with +Z out of the wall:
it lay on its side, half inside the wall, at a random roll, with the
wire leaving from inside its body.

**Texture path:** both delivered md3 files name their texture
`models/weapons2/tripmine/s-mine.jpg` (a path of the mod they were
made for). A shader of that name in `scripts/vanguard_tripmine.shader`
points it at `models/vanguard/tripmine/s-mine.jpg`, so all trip mine
files stay under `models/vanguard/` (nothing that could collide with a
same-named file in another pk3 under the stock `models/weapons2/`)
and the md3 files stay byte-identical to the delivery. The delivery's
`trip_grip.jpg` is referenced by neither model and is not shipped.

**First person (v0.16.0):** `v_tripmine.md3` is the stock
`v_landmine.md3` with the mine swapped (one static frame of hand and
mine, no tags), so it hangs on `tag_weapon` of the stock landmine
hands and moves with them: raise, idle, placing (attack) and drop come
from ETLegacy's `models/multiplayer/landmine/weapon.cfg`. The
`weapon.cfg` of the delivery is not used: it is the 2003 W:ET landmine
file with 12 rows, which ETLegacy's cgame refuses ("Error parsing
weapon animation file", ETLegacy reads 13 rows), and its placing
animation runs past the hands' 17 frames; ETLegacy's copy is the
corrected version of the same file. The model's `hand` surface names
the stock Axis sleeve; like the stock pliers, knife or syringe, a pair
of team skins puts the Allied sleeve on Allied players
(`tripmine_axis.skin` / `tripmine_allied.skin`, set by cgame only
together with `v_tripmine.md3`).

Shipped today (owner's deliveries of 2026-12-06): the world and
first-person models with their texture, the rope wire pair and the
selection icon. Their source / author is still to be supplied by the
owner (`NOTICE`, `ACKNOWLEDGEMENTS.md`). Sounds and the HUD icon are
still stand-ins from the stock game.

### Netcode

The mine is a stationary `ET_MISSILE` with `s.weapon WP_VG_TRIPMINE`
(a row of the weapon tables behind the numbers a player can carry; he
carries the mine as a kind of the landmine, see
[Kinds of mines](#kinds-of-mines-and-smoke-grenades)). Everything the client needs travels in the entity state:
wall point, normal (`angles2`), wire end (`origin2`), team, owner,
placed / armed / triggered / defused times and the wire visibility.
cgame plays all sounds from those time stamps, so there are no server
sound events. The charge cost is in pmove (key `vg_fun_tripmines_charge`
of the `CS_VG_FUN` configstring), so the prediction agrees with the
server. Clients without the trip mine (older VanguardMod versions)
never see it: it is only handed out on servers that run this version,
and every client there downloads the same pk3.

### Diagnostic

- With `developer 1` the server logs `VG_Tripmine: place ...` (wall
  point, wire end, limits), `refuse client=N reason=R`, `trigger`,
  `explode`, `defuse`, `remove` and once per map the asset summary;
  the client logs which own pieces it found.
- `vg_fun_tripmines_assets` shows the server's asset count.
- `vg_funtest tp <slot> <x> <y> <z> [yaw] [pitch]` (rcon, `sv_cheats 1`)
  teleports a player, for testing a wire with bots.
- Rules are unit-tested in `tests/tripmine/` (SDK-free
  `src/game/bg_vg_tripmine.c`): gate, wall and wire verdicts, limits,
  the segment/box test, who triggers and who may defuse, defuse steps,
  charge cost, asset list, and the model frame (walls in four
  directions, floor, ceiling, 45 degree slope and overhang, emitter,
  box, drawn wire end), and since v0.16.0 the delivered model: flush on
  four walls, a tilted wall and an overhang, every corner of its vertex
  box inside the entity box, the emitter on the drawn igniter tip, the
  landmine fallback's parallel wire.

## Hide 'n Seek (v0.16.0)

A game mode for fun servers, asked for by the community: **one team
hides, the other seeks**. German name in the game: "Verstecken".

**Since v0.18.0** Hide 'n Seek is the first mode of the game-mode
framework ([GAME_MODES.md](GAME_MODES.md)): `vg_mode hns`, `!mode hns`
and `callvote mode hns` switch it on, and `vg_fun_hns 1`, `!hns` and
every `vg_fun_hns_*` cvar keep working exactly as described below
(`vg_fun_hns 1` is the mode's old switch). The round rules, the HUD and
the `VG_HnS:` log lines are unchanged; new are the map result bar at the
intermission and the `VG_Mode:` stats line.

A round has three phases:

1. **Hide** (`vg_fun_hns_hidetime`, default 60 s): everybody is
   respawned, the hiders run off with a **knife** (default) and 10 %
   more speed. The seekers are **frozen** (no movement, no view turning,
   no weapon, like the stock match pause) and **blind**: a black screen
   with the countdown, and the server does not even send them the
   hiders' positions (a modified client that removes the black screen
   still sees nobody). Nobody can hurt anybody in this phase.
2. **Seek** (`vg_fun_hns_seektime`, default 300 s): the seekers hunt
   with a **pistol** (Luger for Axis, Colt for Allies, one clip plus
   three in reserve) and their knife, `vg_fun_hns_seeker_weapon`
   (default `pistol` since v0.19.3, player feedback:
   machine guns and grenades made seeking a spray-down; `class` gives the
   normal class weapons back; a server that ran an older version keeps
   `class` from its `etconfig_server.cfg`, where the engine stores every
   archived cvar with its value, defaults included - set it in
   `server.cfg` to switch). Seekers keep their class tools, so a
   field ops seeker hands out ammo packs and a medic health packs; a
   seeker who dies respawns with full ammo. No grenades. A hider who dies is **found** (after
   `vg_fun_hns_found_delay`, 2 s, so a medic hider with
   `vg_fun_hns_hider_tools 1` can still revive him). With **infection**
   (`vg_fun_hns_infect 1`, default) a found hider joins the seekers and
   respawns after `vg_fun_hns_seeker_respawn` ms; with 0 he stays in
   limbo until the round ends. Dead seekers respawn after the same
   delay. Friendly fire is off during a round. Hiders can fight back
   with their knife, but cannot pick up weapons.
3. **End** (`vg_fun_hns_endtime`, default 8 s): a big banner shows who
   won. **The seekers win** when every hider is found, **the hiders
   win** when the seek time runs out with at least one of them alive.
   The next round starts by itself.

Every player sees one status bar at the top: a coloured tag (HIDE!
green, SEEK! red, HIDE 'N SEEK yellow), the countdown, the hiders and a
line that runs out with the phase. Spectators see it too, never the
black screen. Since the menu/UI redesign (stage 3) the round result is a
panel in the middle of a dimmed screen: "HIDE 'N SEEK // ROUND n", the
winner, how, and "next round in n". The stock
announcer says "prepare" at the hide and "fight" at the seek phase,
the stock tick counts the last five seconds of hiding.

**Who seeks.** Roles are teams. The seeking team starts as
`vg_fun_hns_seekerteam` (1 Axis) and alternates every round with
`vg_fun_hns_swap 1`.

- **Pick mode** (`vg_fun_hns_seekers N`, default 2): at every round
  start N players are moved to the seeking team, everybody else hides.
  Who seeks rotates: the players who sought least often on this map are
  picked first (random among equals). At least one hider is always
  kept.
- **Team mode** (`vg_fun_hns_seekers 0`): everybody keeps his team; the
  seeking team seeks. Players moved by infection go back to their own
  team for the next round.

A round needs `vg_fun_hns_minplayers` players (default 2) with at least
one hider and one seeker; until then everybody plays freely and the
status line says "waiting for players". During a round nobody can
switch between Axis and Allies (spectator is always allowed); a new
player joins the hiders while the hiders hide, the seekers afterwards
(pick mode). In team mode he picks a team as usual; a hider who joins
during the seek phase waits for the next round.

**Anti-camping taunt** (`vg_fun_hns_taunt`, bitmask, default 1): after
`vg_fun_hns_taunt_start` seconds of seeking (60) and then every
`vg_fun_hns_taunt_interval` seconds (30) every hidden hider gives
himself away:

- bit 1 **sound**: a sound at the hider's position that everybody hears
  with direction and distance (default the stock rooster,
  `vg_fun_hns_taunt_sound`, any `.wav`/`.ogg` under `sound/` that the
  clients have);
- bit 2 **radar ping**: the seekers see a pulsing red marker with the
  distance at every hider for `vg_fun_hns_ping_time` ms (3 s), and hear
  the stock beeper.

**XP** (battle sense, so seekers do not get better guns from it):
`vg_fun_hns_xp_find` (5) per found hider for the seeker who found him,
`vg_fun_hns_xp_survive` (1) per `vg_fun_hns_survive_interval` (30 s) of
seeking a hider survives, `vg_fun_hns_xp_round` (10) for every hider
alive when the hiders win, `vg_fun_hns_xp_seekwin` (2) for every
seeker when all are found. 0 switches a reward off.

**The map.** Objectives cannot end the map while the mode runs
(`wm_endround` and `wm_setwinner` of the map script are ignored and
logged). Since v0.22.0 the map ends after `vg_fun_hns_maxrounds`
rounds (default **8**; rounds are counted per map) and the map's own
**timelimit does not apply** while Hide 'n Seek runs
(`vg_fun_hns_maptime 0`, the owner's wish: "the rounds are decided by
Hide 'n Seek"). The HUD clock then counts the time played. With
`vg_fun_hns_maptime -1` the map's timelimit applies as before v0.22.0 (a
seek phase that is running when it runs out counts as a hiders' win, a
hide phase is cancelled), with `N` the map ends N minutes after Hide 'n
Seek started. `maptime 0` together with `maxrounds 0` would never end
the map: the server then keeps the map's timelimit and warns (log,
console, admins). Switched off mid-map, the map clock restarts with the
map's full timelimit. Details for every mode: docs/GAME_MODES.md
"Map time". The team with more round wins is the map winner; a tie
keeps the map's own winner. Map rotation and campaigns go on as usual.

Why 8 rounds: a round takes at most hidetime + seektime + endtime
(60 + 300 + 8 s, about 6 minutes) and usually less, because it ends when
every hider is found, so 8 rounds fill about one map slot (30-50
minutes); an even number, so with `vg_fun_hns_swap 1` both teams seek
four times. Before v0.22.0 the default was 0 (no own limit), because the
map's timelimit ended the map.

**Switching off** (`vg_fun_hns 0`, `!hns off`, `!insanity hns off`):
the running round is cancelled, every player goes back to the team he
had before the first round (players who joined later keep theirs), and
the knife-only hiders respawn with their class weapons. Hide 'n Seek
never writes another cvar: friendly fire, respawn waves and the
objective win are overridden in code while it runs, so there is
nothing to restore (class limits stay as configured). At the map's end the teams are not moved back
(admins can `!shuffle`).

Not supported: **Last Man Standing** (it ends rounds by itself;
`!hns on` refuses there and the mode stays idle).

Clean-room: Hide 'n Seek existed in other ET mods. None of their code,
configs, map scripts or texts was looked at; the rules come from the
playground game and the community's wish, built on the stock ETLegacy
team, respawn and damage code and our fun-mode framework.

### Settings

| Cvar | Default | Range | What |
|---|---|---|---|
| `vg_fun_hns` | 0 | 0/1 | master switch (needs `vg_fun 1`); `!hns`, `!insanity hns` |
| `vg_fun_hns_hidetime` | 60 | 5..600 | seconds of the hide phase |
| `vg_fun_hns_seektime` | 300 | 30..3600 | seconds of the seek phase |
| `vg_fun_hns_endtime` | 8 | 3..60 | seconds between two rounds (banner) |
| `vg_fun_hns_maxrounds` | 8 | 0..100 | end the map after N rounds (0 = no own limit; default 0 before v0.22.0) |
| `vg_fun_hns_maptime` | 0 | -1..1440 | map clock while Hide 'n Seek runs (v0.22.0): -1 the map's timelimit, 0 none (the round limit ends the map), N minutes from the start of the mode |
| `vg_fun_hns_minplayers` | 2 | 2..64 | players needed for a round |
| `vg_fun_hns_seekers` | 2 | 0..32 | seekers per round (pick mode); 0 = team mode |
| `vg_fun_hns_seekerteam` | 1 | 1..2 | team that seeks first (1 Axis, 2 Allies) |
| `vg_fun_hns_swap` | 1 | 0/1 | the seeking team alternates every round |
| `vg_fun_hns_infect` | 1 | 0/1 | found hiders become seekers (0: they wait for the next round) |
| `vg_fun_hns_found_delay` | 2000 | 0..10000 | ms from a hider's death to "found" (a revive in time saves him) |
| `vg_fun_hns_seeker_respawn` | 3000 | 0..30000 | ms a dead seeker (or an infected hider) waits |
| `vg_fun_hns_blind` | 1 | 0/1 | seekers see nothing during the hide phase (0: frozen only) |
| `vg_fun_hns_hider_speed` | 110 | 50..200 | hiders' speed in percent |
| `vg_fun_hns_seeker_speed` | 100 | 50..200 | seekers' speed in percent |
| `vg_fun_hns_hider_tools` | 0 | 0/1 | hiders keep their class tools (syringe, pliers, ...) with the hider weapon |
| `vg_fun_hns_hider_weapon` | `knife` | word | hiders' loadout: a weapon-war mode word (`knife`, `pistol`, `smg`, ...) or `class`; an unknown word means knife |
| `vg_fun_hns_seeker_weapon` | `pistol` | word | seekers' loadout: a weapon-war mode word (default `pistol`: Luger / Colt + knife, class tools kept, no grenades) or `class` (normal class weapons, a running weapon war included); an unknown word means pistol |
| `vg_fun_hns_taunt` | 1 | 0..3 | taunt bitmask: 1 sound, 2 radar ping for the seekers |
| `vg_fun_hns_taunt_interval` | 30 | 5..300 | seconds between two taunts |
| `vg_fun_hns_taunt_start` | 60 | 0..3600 | seconds of seeking before the first taunt |
| `vg_fun_hns_taunt_sound` | `sound/world/rooster.wav` | path | taunt sound (operator only, not a map setting) |
| `vg_fun_hns_ping_time` | 3000 | 500..10000 | ms a radar ping stays on the seekers' screens |
| `vg_fun_hns_xp_find` | 5 | 0..100 | XP for the seeker per found hider |
| `vg_fun_hns_xp_survive` | 1 | 0..100 | XP per survived interval of seeking |
| `vg_fun_hns_survive_interval` | 30 | 5..600 | seconds per survive interval |
| `vg_fun_hns_xp_round` | 10 | 0..100 | XP for every surviving hider when the hiders win |
| `vg_fun_hns_xp_seekwin` | 2 | 0..100 | XP for every seeker when all hiders are found |
| `vg_fun_hns_bots` | 1 | 0..2 | Omni-bots: 0 kicked, 1 always seekers, 2 both roles |
| `vg_fun_hns_hidecam` | 1 | 0..2 | hider cam (v0.17.1): 0 off, 1 hiders during the hide phase, 2 hiders all round with time limit and cooldown, see [Hider cam](#hider-cam-and-visibility-meter-v0171) |
| `vg_fun_hns_hidecam_cooldown` | 30 | 0..600 | mode 2: seconds after a use before the next one |
| `vg_fun_hns_hidecam_time` | 5 | 1..60 | mode 2: max seconds per use |

Changes apply at once (times from the next phase, loadouts from the
next spawn). On a cup server everything stays off.

### Hider cam and visibility meter (v0.17.1)

Owner request: the hiders need a key, F5, to see whether they are well
hidden.

**Hider cam.** `/vg_hidecam` (default key **F5**, see below) asks the
server for a third-person orbit camera around the own body. The mouse
turns it, the mouse wheel zooms it (64..240 units, starts at 120;
`vg_hidecam in` / `vg_hidecam out` for other keys), and it is traced
against the world like the stock third-person camera: it stops in front
of the first wall (and lifts over the head when the hider stands with
his back to one), so it never shows what lies behind a wall. While it
runs the body is frozen (`PM_FREEZE`, the same as the seekers in the
hide phase) and the own model is drawn exactly like the other players
see it. The key again, walking, strafing, jumping or firing ends it;
holding crouch does not (check the spot crouched).

Third person is normally a cheat (`cg_thirdPerson` needs `sv_cheats`)
because it looks around corners. So the server decides every single
use and ends the cam the moment a rule stops holding; cgame only shows
it between the server's `vghc 1` and `vghc 0`:

| `vg_fun_hns_hidecam` | Who / when |
|---|---|
| 0 | nobody |
| 1 (default) | hiders, only during the hide phase: the seekers are frozen and blind then, so peeking reveals nothing about them; the cam ends when seeking starts |
| 2 | hiders during hide and seek phase; one use lasts at most `vg_fun_hns_hidecam_time` s, the next one is possible `vg_fun_hns_hidecam_cooldown` s after it ended |

Seekers never get it (also not an infected hider: he loses it with the
team change); spectators are not affected. The body must be alive, on
the ground, not playing dead, not on a mounted gun or ladder, and the
match must not be paused. Refusals are answered with a translated line
("The hider cam is for hiders only.", "Hider cam ready again in 12 s.",
...). The setting is the 11th field of the `vgh` configstring key, so
cgame shows the key hint ("F5: look at your hiding spot") only where
the cam is allowed.

**Default key.** F5 is free in both stock layouts. cgame binds it to
`vg_hidecam` once, only when F5 is unbound and `vg_hidecam` has no key
yet; the archived client cvar `cg_vgHideCamBind` records that it tried,
so a player who unbinds it is never bound again. Options -> Controls ->
VANGUARDMOD has the line "Hider Cam (Hide 'n Seek)", and its DEFAULT
button restores F5 (the one VanguardMod command with a default key).

**Visibility meter.** A small line low in the middle of the HUD:
"Visibility: low / medium / high" (German "Sichtbarkeit: niedrig /
mittel / hoch"), for hiders only; client cvar `cg_vgHideMeter` 0 = off,
1 = while the hider cam runs (default), 2 = always while hiding. It is
an **estimate** computed by the client alone, from things it knows
anyway, never from the seekers (no positions, no lines of sight):

- the light at the body: the map's baked light grid (the one the
  renderer lights player models with), read from the `.bsp` at the
  first Hide 'n Seek frame and interpolated between the eight grid
  points around the body; scaled to the map's own range (its 5th to
  95th percentile), because a night map's "bright" is a desert map's
  "shadow";
- the posture: standing counts the full light, crouching 75 %, prone
  50 %;
- movement: +20 above 30 u/s (walking), +40 above 200 u/s (running).

Score below 34 is low, below 67 medium, else high: still in the shadow
is low, standing in full sun high, prone in full sun medium. Not part
of it: dynamic lights (muzzle flashes, fires), smoke, foliage, the
uniform's colours and how far away the seekers are. Maps without a
light grid show "unknown (no light data)".

### Bots

Omni-bot does not know the game: a bot cannot decide to hide, it runs
its map goals. As a seeker it does exactly the right thing (attack
every enemy it sees). Therefore:

- `vg_fun_hns_bots 1` (default): bots **always seek** and count towards
  `vg_fun_hns_seekers`. A server with bots and few humans: the humans
  hide, the bots hunt.
- `0`: every bot is **kicked** while the mode runs (Omni-bot's
  `minbots`/`maxbots` are set to -1 so it does not refill; a bot added
  later is kicked again).
- `2`: bots play **both roles** (tests and bot-only servers; bot hiders
  run around instead of hiding).

In every mode Omni-bot's own team balancing is off while the mode runs
(pick mode makes the teams uneven on purpose). The old
`minbots`/`maxbots`/`balanceteams` are kept in the temporary cvar
`vg_hns_botstate` and restored when the mode ends or the setting
changes, also across map changes. A copy in
`vgstate/botstate_hns_<port>.txt` brings them back after a server crash
(`g_vg_botstate.c`). Since v0.22.0 a switch straight to or from another
mode that manages Omni-bot (Duel, Zombie, One in the Chamber,
Trickjump) hands the saved values over instead of saving the
switched-off ones (`... (taken over from oitc)` in the log), and the
restore sends `maxbots` before `minbots` (Omni-bot refuses a `minbots`
above the current `maxbots`; with `vg_fun_hns_bots 0` `minbots` used to
stay at -1).

Bots need waypoints for the map. The Hide & Seek map **adlernest_hns**
(FastDL) has them in the server ZIP since v0.17.1
(`vanguard/omni-bot/et/nav/`, see `docs/INSTALL_SERVER.md`, "Waypoints
for extra maps"); tested there with `vg_fun_hns_bots` 1 (bots seek)
and 2 (bots in both roles: full rounds, hiders found). A map
without waypoints still runs Hide 'n Seek, but its bots stand still.
The official fun server turns the mode on for this map with a map
sidecar (`maps/adlernest_hns.vgfun`, server-tools).

### Admin

| Command | Permission (letter) | What it does |
|---|---|---|
| `!hns` | `insanity` (`N`) | state: switch, round, phase, time left, seeking team, hiders left, round wins |
| `!hns on\|off` | `insanity` (`N`) | switches `vg_fun_hns` (same as `!insanity hns 1/0`), announced |
| `!hns restart` | `insanity` (`N`) | cancels the running round (logged as aborted); the next starts after the pause |

The admin menu (ESC → ADMIN → FUN) has a **HIDE+SEEK** button in the
weapon-war row (green while on). `vg_funinfo` lists the mode with its
seekers and hide time.

### Log lines (`games.log`)

All lines start with `VG_HnS:`; slots map to GUIDs through the
`VG_Player:` lines (see [Stats separation](#stats-separation)). Fixed
words and integers only, never a player name.

```
VG_HnS: begin seekers=2 seekteam=axis swap=1 infect=1 bots=1 hide=60 seek=300
VG_HnS: round=1 start seekteam=axis hiders=5 seekers=2 hide=60 seek=300
VG_HnS: round=1 seek hiders=5 seekers=2
VG_HnS: round=1 taunt hiders=4 mode=1
VG_HnS: round=1 found hider=4 seeker=1 mod=8 t=97 infect=1
VG_HnS: round=1 left client=6
VG_HnS: round=1 revived client=3
VG_HnS: round=1 end winner=hiders reason=time hiders=5 survivors=2 duration=360 axiswins=0 allieswins=1
VG_HnS: round=1 score client=1 role=seeker found=0 infected=0 finds=2 alive=360 xp=12
VG_HnS: round=1 score client=4 role=seeker found=1 infected=1 finds=0 alive=97 xp=3
VG_HnS: stop rounds=4 axiswins=2 allieswins=1
VG_HnS: maxrounds=6 reached, map ends
VG_HnS: wm_endround ignored (Hide 'n Seek runs)
VG_HnS: bots mode=1 saved minbots=-1 maxbots=8 balance=1
VG_HnS: bots restore minbots=-1 maxbots=8 balance=1
VG_HnS: round=1 move client=3 team=allies refused
VG_HnS: round=1 hidecam client=3 on mode=1 until=0
VG_HnS: round=1 hidecam client=3 off reason=move
VG_HnS: round=1 hidecam client=5 denied reason=role
```

- `found`: `seeker` is the slot of the seeker who gets the find, -1
  when nobody does (suicide, fall, world); `mod` the means of death
  (the number of the `Kill:` line); `t` seconds since the round start.
- `end`: `winner` `hiders|seekers|none`, `reason`
  `time|allfound|abort|maptime`; `hiders` = hiders at round start (plus
  late joiners), `duration` in seconds; the round wins so far.
- `score`: one line per participant at the round end: final `role`,
  whether he was `found` / `infected`, his `finds`, seconds `alive` in
  the round, the Hide 'n Seek `xp` of this round. The stats shipper can
  sum these per GUID.
- `hidecam` (v0.17.1): `on` with the mode and the level time the use
  must end (`until=0`: with the hide phase); `off` with the reason
  `key|move|time|phase|dead|state` (`state`: playing dead, mounted,
  ladder, pause, in the air); `denied reason=role` when a seeker
  tries (other refusals are not logged).
- `Kill:` lines stay as they are (`mode=fun`).

### Map settings

All numeric `vg_fun_hns*` settings and the two loadout words are
allowed in `.vgfun` files and worldspawn keys (see [For
mappers](#for-mappers)), e.g. a small map with a shorter hide phase:

```
vg_fun_hns 1
vg_fun_hns_hidetime 30
vg_fun_hns_seekers 1
```

`vg_fun_hns_taunt_sound` is the operator's choice and not a map setting.

### Diagnostic

`tests/hns/run_tests.sh` (state machine, team assignment, respawn and
damage rules, XP and taunt ticks, map winner, loadout words, the
configstring), `tests/funmap` (map whitelist), `tests/funwar` (the
`!insanity` row). In game: `!hns`, `vg_funinfo`, the `VG_HnS:` lines.
With `sv_cheats 1`, `vg_funtest hurt <victim> <attacker> <damage>` finds
a hider on demand. The round state reaches the clients in `CS_VG_FUN`
key `vgh` (11 integers: phase, round, phase end, seeking team, hiders
left, hiders total, winner, reason, blind, infection and, since
v0.17.1, `vg_fun_hns_hidecam`; cgame still reads the ten-field value of
older demos). With `developer 1` the client prints one
`VG_HnS meter:` line per meter update (luminance, the map's range,
posture, speed, level) for tuning.

## Fun mode: air control and crouch slide

Two movement options for fun servers (owner-approved concept "fun
movement options"). Both are **off by default**, work only with
`vg_fun 1`, and are **off while the game mode Trickjump runs**: a course
record must not depend on whether a server had them on, so Trickjump
always uses stock movement and its records stay comparable. Cup servers
(`vg_fun 0`) never see them: their movement is stock ETLegacy, byte for
byte (the configstring key below is not even sent).

**Air control** (`vg_fun_aircontrol 1`): in the air your movement keys
steer. Two parts: the air acceleration is `vg_fun_aircontrol_accel`
instead of the stock 1.0 (so strafing in the air has a real effect), and
the flight direction turns towards the direction your keys point at
`vg_fun_aircontrol_turn` per second, without changing the speed. Keys
that point against the flight (backwards) do nothing: air control steers,
it never brakes in mid-air. Works for every jump, fall, double jump and
rocket jump.

**Crouch slide** (`vg_fun_slide 1`): sprint forward and press crouch.
If you are on the ground and at least `vg_fun_slide_minspeed` fast (the
default needs a real sprint; plain running is not enough), you slide:
the speed jumps up by `vg_fun_slide_boost` and for `vg_fun_slide_time`
ms the ground friction is only `vg_fun_slide_friction` of the normal
one, so the speed fades slowly. The slide ends early when you stand up,
jump (the jump keeps the slide's speed, the landing does not slide on),
go prone, climb a ladder or swim. A short hop over a bump does not end
it. Landing from a jump while sprinting forward with crouch held also
starts a slide.

No chaining: after a slide `vg_fun_slide_cooldown` ms must pass, and you
must stand up in between - holding crouch never starts the next slide.
The boost is capped: the speed after the start is at most sprint speed
+ boost, so speed from a landing, a rocket or air control cannot be
stacked by sliding.

### Settings

| Cvar | Default | Range | What it does |
|---|---|---|---|
| `vg_fun_aircontrol` | `0` | 0/1 | air control on |
| `vg_fun_aircontrol_accel` | `4.0` | 1.0-20.0 | air acceleration (stock 1.0) |
| `vg_fun_aircontrol_turn` | `2.0` | 0.0-20.0 | turn rate of the flight path towards the keys, per second (0 = only the extra acceleration) |
| `vg_fun_slide` | `0` | 0/1 | crouch slide on |
| `vg_fun_slide_boost` | `150` | 0-600 | speed added at the start (units/s) |
| `vg_fun_slide_time` | `800` | 100-3000 | slide length (ms) |
| `vg_fun_slide_friction` | `0.2` | 0.0-1.0 | ground friction while sliding (1.0 = stock) |
| `vg_fun_slide_cooldown` | `1500` | 0-10000 | time from the end of a slide to the next one (ms) |
| `vg_fun_slide_minspeed` | `280` | 0-1000 | horizontal speed needed to start (units/s; stock run is about 256, sprint about 350) |

All are archived fun cvars: `vg_status` lists them, a map can set them
([For mappers](#for-mappers)), and `!insanity aircontrol` / `!insanity
slide` (FUN panel: AIR CONTROL / CROUCH SLIDE, third insanity row)
switch the two toggles. `vg_funinfo` lists "air control" / "crouch
slide" while they are active. Values outside the range are clamped.

### Netcode

Both options change player movement, which the client predicts. The
server decides everything once per frame and sends it as one packed
integer key `vgmv` in `CS_VG_FUN` (floats are sent x100); the server's
own movement code decodes exactly the string it sent
(`src/game/bg_vg_funmove.c`, unit test `tests/funmove/`). The slide
state (sliding / cooldown / waiting for the stand-up) is
`stats[STAT_VG_SLIDE]` in the player state, counted with the command
time, so the client replays it exactly. Rig test (oasis, `g_antiwarp 0`,
`cg_showmiss 1`): no prediction error and no stats mismatch with either
option. With `g_antiwarp 1` a client with a very irregular frame rate
gets the usual antiwarp corrections in stock movement too; air control
makes those somewhat larger, because a stronger air acceleration turns
the same timing difference into a longer distance.

### Diagnostic

- `\rcon vg_fun_aircontrol` / `vg_fun_slide`: the operator's values.
- Client `\configstrings`, index 45: the `vgmv` key the server sends
  (`air accel turn slide boost time friction cooldown minspeed`); absent
  = both off (or `vg_fun 0`, or Trickjump runs).
- Client `\cg_showmiss 1`: prediction errors, if any.

## Fun mode: aim down sights (v0.25.0)

Players raise their iron sights with a key: the weapon slides from the
hip to the eye, the view zooms in a little and the shots get more
accurate, in exchange for walking slower and not sprinting. **Off by
default** (`vg_fun_ads 0`), works only with `vg_fun 1`, and is **off
while the game mode Trickjump runs** (same rule as the movement options
above). Cup servers (`vg_fun 0`) never see it: no key, no effect, stock
ETLegacy, the configstring key below is not even sent.

**Keys.** Two ways, both work at the same time:

- **The Alt Weapon key aims too** (since the owner's decision of
  2026-12-13, nothing to bind): the stock `weapalt` - the right mouse
  button (MOUSE2) in both stock layouts, "Switch to Alternate" in
  Options → Controls - aims down the sights **on weapons without an alt
  function the player can use**, and stays the stock alt everywhere
  else. Like the fun-mode knife throw it rides on `weapalt` itself
  (`src/cgame/cg_vg_adsalt.c`, hooked into `CG_AltWeapon_f`). See
  [The Alt Weapon key aims too](#the-alt-weapon-key-aims-too) below.
- **A key of its own:** bind `+vg_ads` in **Options → Controls →
  VANGUARDMOD → Aim Down Sights**, or `bind MOUSE4 +vg_ads` in the
  console. It aims on every ADS weapon, also on those whose alt
  function the Alt Weapon key keeps (e.g. a covert ops' pistol). No
  default bind: MOUSE4 / MOUSE5 are already the suggestions of other
  VanguardMod keys.

**Hold or toggle** (both keys). `cg_vgAdsToggle 0` (default): aim while
the key is held. `cg_vgAdsToggle 1`: one press up, one press down (menu:
"Aim: Toggle Instead of Hold"). A toggled aim drops by itself when it
can no longer apply: weapon changed, sprint pressed while moving, death,
limbo, spectating, a demo, or the server switching the feature off.

**Weapons** (`vg_fun_ads_weapons`, a bit mask, default **`23`** = bits
1 + 2 + 4 + 16: everything but the sniper rifles and the FG42):

| Bit | Group | Weapons | Default |
|---|---|---|---|
| 1 | pistols | Luger, Colt, silenced Luger, silenced Colt (not the akimbo pairs: two pistols have no sight line) | on |
| 2 | SMGs | MP40, Thompson, Sten, MP34 | on |
| 4 | engineer rifles | Kar98, Carbine (their rifle-grenade mode has no sights) | on |
| 8 | - | **retired** (was the FG42 until v0.25.0); ignored | - |
| 16 | carried MGs | MG42 and Browning **while carried**; a set (deployed) MG has its own aim | on |
| 32 | sniper rifles | the covert ops' K43 and Garand **unscoped** (their scope mode is still `weapalt`) | **off** |
| 64 | FG42 | unscoped | **off** |

**Sniper weapons are off by default** (owner, 2026-12-13: "with sniper
weapons it must be off"): their scope already is their aim, and a second,
faster one would make the long-range class stronger still. An admin can
switch them back on: `vg_fun_ads_weapons 55` (+ sniper rifles), `87`
(+ FG42) or `119` (every group). Up to v0.25.0 bit 4 also held the
K43 and Garand and bit 8 was the FG42, default `31`. Bit 8 is retired
rather than reused because every server that ran dev3 saved
`vg_fun_ads_weapons 31` in its `etconfig.cfg` (archived cvars are written
out): with bit 8 dead that stored 31 means exactly the new default 23,
so no operator has to touch a config. The server drops bit 8 before it
publishes the mask, so `/configstrings` shows 23 for a stored 31.

Not in any group: knife, grenades, panzerfaust / bazooka, flamethrower,
mortar, rifle grenades, scoped modes, binoculars, the Venom, tools.

**When the sights cannot come up** (they go down at the same speed,
or drop at once when the weapon changed): weapon being switched or
reloaded, on a ladder, swimming (water above the waist), mounted on an
MG / AA gun / tank, binoculars or a scope up, dead, in limbo, playing
dead. **Prone is allowed** - lying down and aiming through the sights is
the most natural aim there is, and a crawl is slow anyway. Crouching is
allowed too. **Aiming stops the sprint**: while the key is wanted the
sprint button is ignored (no sprint speed, no stamina drain, no slide
start).

**Bots never aim down sights**: Omni-bot does not know the feature, and
the server clears the ADS input from every bot command before movement
and shooting see it.

### The Alt Weapon key aims too

Owner decisions 2026-12-13: "It must be possible to put two functions on
MOUSE2", smart by weapon, and "like the knife throw, it should simply be
bound directly to the alt function". So there is no new key and no new
bind: `weapalt` decides on each press, and never does both.

| Weapon in hand (default server, `vg_fun_ads_weapons 23`) | `weapalt` does |
|---|---|
| MP40, Thompson, Sten, MP34 (every class) | **aim down sights** |
| Luger / Colt / silenced pistol, **every class** (covert ops too) | **aim down sights** (since 2026-12-20; before, covert ops screwed the silencer on / off. Want that back: `cg_vgAdsOnAlt 0`) |
| Kar98 / Carbine **with a rifle grenade loaded** | stock: rifle grenade |
| Kar98 / Carbine **without a rifle grenade** (none left, or a picked-up rifle that came empty) | **aim down sights** |
| K43 / Garand / FG42 (sniper rifles; not in the default mask, and the scope is their alt anyway) | stock: scope |
| carried MG42 / Browning | stock: set the bipod |
| rifle-grenade mode, a scoped or set-up weapon | stock: back to the plain weapon |
| knife (fun mode: throw), akimbo pistols, panzer / bazooka, flamethrower, mortar, grenades, binoculars, tools, the Venom | stock (knife throw, binocular zoom, `cg_weapaltReloads`, quick chat, ...) |
| any weapon on a cup server (`vg_fun 0`), with `vg_fun_ads 0`, in Trickjump, or a group not in `vg_fun_ads_weapons` | stock |
| spectating, following, in limbo, dead, mounted on an MG / AA gun / tank | stock ("follow the previous player", or nothing) |

How it decides (`src/game/bg_vg_ads.c` `vg_ADS_AltBranch`, unit test
`tests/ads/test_vg_adsalt.c`):

1. `cg_vgAdsOnAlt 0` (menu "Aim: Also on Alt Weapon Key: No"): stock.
2. Not an alive player in the game: stock.
3. No ADS on this server for this weapon (no `vgads` key, or the
   weapon's group not in `vg_fun_ads_weapons`): stock.
4. The weapon has an alt function the player can use: stock. "Usable"
   is the structural part of the stock alt switch's own test: the
   weapon table's alt weapon, owned by the player, and for a rifle
   grenade a loaded one. The silencer on / off of the pistols never
   counts (owner decision 2026-12-20): the pistols always aim. Momentary states
   (switch delay, a reload, a switch in progress) are not part of it: a
   press then is the stock alt, which ignores it as always - it never
   turns into an aim on a weapon whose key means alt.
5. Otherwise: aim down sights. Whether the sights may come up right now
   (reload, a weapon still being raised, ladder, swimming, binoculars,
   play dead) is pmove's rule for both keys; a key held through such a
   moment raises the sights as soon as it ends - the press right after
   a weapon switch is not lost.

**Hold on a press-only key.** `weapalt` is a plain command: the engine
sends no key-up for it (only `+commands` get one). In hold mode cgame
therefore watches the key(s) bound to `weapalt` (`trap_Key_IsDown`, a
stock 2.60b syscall like the `trap_Key_KeysForBinding` that finds them)
and lifts the sights when they come up. The aim also ends at once when
the press no longer applies: a switch to a weapon whose press would be
the stock alt (MP40 → a covert ops' K43), death, limbo, mounting a gun,
the server switching ADS off or the player setting `cg_vgAdsOnAlt 0`;
opening the console or a menu releases every key and so the aim too. A
switch to another ADS weapon (MP40 → Luger) keeps aiming. The alt
function itself is never started by a switch, only by a new press. A
`weapalt` from the console or a script (no bound key down) is the stock
alt. In toggle mode the press simply toggles, exactly like `+vg_ads`.

**What changes for a player who used to press MOUSE2 on an SMG:** with
`cg_weapaltReloads 1` the key reloaded weapons without an alt function;
on a fun server with ADS it aims instead on the ADS weapons (SMGs,
non-covert pistols, an empty Kar98 / Carbine). Reload with the reload
key, or set `cg_vgAdsOnAlt 0` to keep the old key. Cup servers and
servers without ADS are unchanged.

### Settings

| Cvar | Default | Range | What it does |
|---|---|---|---|
| `vg_fun_ads` | `0` | 0/1 | aim down sights on |
| `vg_fun_ads_spread` | `0.6` | 0.1-1.0 | bullet spread at full aim (x stock; 0.6 = 40 % less). Applied after every stock modifier (air, skill, crouched MG), so it always means "this much of the same shot from the hip" |
| `vg_fun_ads_speed` | `0.6` | 0.2-1.0 | movement speed at full aim (x stock) |
| `vg_fun_ads_zoom` | `1.2` | 1.0-2.0 | view zoom at full aim (1.0 = none) |
| `vg_fun_ads_time` | `200` | 0-1000 | time for the sights to come up (and down), ms; 0 = instant |
| `vg_fun_ads_weapons` | `23` | 0-127 | weapon groups (table above; 0 = no weapon, bit 8 retired); a fraction is cut off, never rounded up into another group |

All six are archived fun cvars: `vg_status` lists them, a map can set
them ([For mappers](#for-mappers)), `!insanity ads` (FUN panel: AIM DOWN
SIGHTS, fourth insanity row) switches `vg_fun_ads`, and `/vg_funinfo`
lists "aim down sights" while it is on - "aim down sights, also sniper
rifles" / "..., also FG42" / "..., also sniper rifles and FG42" while
the server has those groups switched back on. Values outside the range
are clamped.

**Why a ramp and not a switch.** Spread, speed and zoom scale with the
aim fraction, which rises from 0 to 1 within `vg_fun_ads_time`. With a
switch a player could tap the key for every shot and get the full bonus
at no cost; with the ramp the bonus needs exactly the time the sights
need to come up - what you see is what you get.

**Player options** (archived, Options menu or console):

| Cvar | Default | What it does |
|---|---|---|
| `cg_vgAdsToggle` | `0` | 0 = hold, 1 = toggle |
| `cg_vgAdsSensitivity` | `0` | 0 = automatic: the mouse slows by the zoom, so the aim crosses the screen at the same speed as from the hip; > 0 = own factor at full aim (0.1-2 sensible) |
| `cg_vgAdsCrosshair` | `0` | 0 = the crosshair hides once the sights are half way up (the sights are the crosshair); 1 = keep it |
| `cg_vgAdsOnAlt` | `1` | 1 = the Alt Weapon key (`weapalt`, MOUSE2) aims down the sights on weapons without a usable alt function; 0 = `weapalt` fully stock (menu: "Aim: Also on Alt Weapon Key") |

### Netcode

- **Input.** `+vg_ads` (and `weapalt` on a weapon without an alt
  function) presses the engine's own `+useitem` button, a
  usercmd bit that ETLegacy and 2.60b clients already send and that no
  stock code uses. So the server's movement code and the client's
  prediction see the same input in the same command; no new engine
  feature, nothing for old clients to misread.
- **State.** The aim fraction is `stats[STAT_VG_ADS]` in the player
  state (0..30000, advanced with the command time), so it is predicted,
  sent to spectators and followers, interpolated between snapshots for
  them, and recorded in demos.
- **Settings.** The server decides once per frame and sends one packed
  key `vgads` in `CS_VG_FUN` (`on spread speed zoom time weapons`,
  floats x100); its own movement code decodes exactly the string it sent
  (`src/game/bg_vg_ads.c`, unit test `tests/ads/`). Absent = off.
- **Spread** is the server's: `Bullet_Fire` multiplies with the shooter's
  aim fraction from the same player state. The client only draws.

### Sight poses

*(v0.25.0: rebuilt from the owner's dev3 screenshots - the Sten's
receiver end cap covered the aim point, the Thompson's and the M1
Garand's sleeve and the Colt's forearm filled the lower corners.)*

**What a row is.** Every ADS weapon has one row in
`src/cgame/cg_vg_adssights.h`: its **rear sight** and **front sight**
(model vertices of the first-person gun model: notch bottom, post tip),
which way is **up** on that model, and the **eye relief** - how far the
eye stays behind the rear sight. The game *solves* the weapon's place in
front of the eye from that (`src/cgame/cg_vg_adspose.c`): the eye sits
on the sight line, the view looks along it. So rear and front sight are
on the screen centre - where the bullets go - **at every `cg_fov`, every
aspect ratio and every view angle**; a higher `cg_fov` only makes the
gun smaller, exactly like the stock weapon at the hip. The unit test
(`tests/ads/test_vg_adspose.c`) checks this for every row at 9 view
angles, `cg_fov` 75-160 and 16:9 / 16:10 / 4:3 / 21:9.

**How the numbers were found.** On the models, not by eye: an offline
tool read the stock models (read only - nothing is changed or
re-exported), placed them exactly like the game (hand model,
`tag_weapon`, the parts, the `.weap` skins) and rendered the
first-person picture with the game's projection, including the near
plane (`r_znear 3`). The relief was chosen per weapon on renders at
`cg_fov` 90 / 110 / 120 in 16:10 and 4:3: short enough that the arms
stay out of the picture (the dev3 poses had the eye 26-33 units back,
which put sleeve and forearm between eye and gun), long enough that the
receiver is not cut by the near plane. Then checked in the game.

| Weapons | Sight picture | Relief |
|---|---|---|
| Luger, silenced Luger, Colt, silenced Colt | rear notch, front post | 18 |
| MP40, Thompson | rear notch, hooded front post | 14, 10 |
| Sten | front post **over** the rear disc (the model's peep has no hole), eye above the end cap | 14 |
| MP34 | rear notch, front post | 16 |
| Kar98 | rear V, front post | 26 |
| K43 (Kar98 gun model + scope) | **stays without ADS** (owner, 2026-12-13): the row exists only for a server that switches the sniper rifles on (group 32); there the stalk of the stock scope mount stands on the screen centre - checked in the game - so it is not a usable sight picture | 26 |
| M1 Garand, scoped Garand (same gun model) | rear peep, front post (the scoped Garand only with group 32; its scope sits up and left, the sights stay clear) | 14 |
| FG42 (only with group 64) | front post over the receiver flat, eye in front of the built-in scope mount | 0 |
| MG42 (carried) | rear V, front post | 32 |
| Browning (carried) | eye on the rear leaf, front sight ring (the leaf has no aperture) | 0 |

**Sleeve fade.** Seen from the eye, the left sleeve of the two-handed
weapons hangs in the lower part of the picture. While the sights come
up it fades out (from 25 % to 75 % of the way, smoothly): the MP40,
Thompson, Kar98 / K43, both M1 Garands, MG42 and Browning sleeves, and
for the FG42 the whole left hand. Text assets only: twin skins in
`models/vanguard/ads/` list the same surfaces with the same textures as
the stock skins, only the sleeve on a fading shader
(`scripts/vanguard_ads.shader`). From the hip nothing changes.

**Recoil.** A shot animates the hand model (the Colt's hand jumps 8.7
units, a bolt rifle's 9.8). With the eye this close that would throw the
rear sight into the camera, so at full aim a quarter of that animation
stays (`VG_ADS_ANIM_KEEP`): every shot still pushes the gun, the sights
stay on the target. The view kick stays whole: the sights dip under the
centre and come back.

**Model limits** (a true fix needs an edited model, which needs a
licence decision first - the stock models are not ours to change):
the Sten's rear peep is a solid disc, the Browning's rear leaf has no
aperture, the FG42's scope mount stands where its rear sight would be.
The K43 is the reason it stays without ADS: its scope mount covers the
aim point, and the owner chose to keep the K43 off ADS (the sniper
rifles are off by default anyway) rather than hide the scope in code.

### Diagnostic

- `\rcon vg_fun_ads`: the operator's value.
- Client `\configstrings`, index 45: the `vgads` key (`1 60 60 120 200
  23` with the defaults); absent = off (or `vg_fun 0`, or Trickjump).
- Client `\cg_showmiss 1`: prediction errors, if any.

### Deutsch (Kurzfassung)

**Zielen über Kimme und Korn** (`vg_fun_ads`, Standard aus, nur mit
`vg_fun 1`, aus während Trickjump; Cup-Server sehen nichts davon).
**Die Alt-Waffe-Taste zielt mit** (rechte Maustaste, `weapalt`,
„Schalte zur Alternative“; Entscheidung des Owners vom 13.12.2026, wie
das Messerwerfen direkt auf `weapalt`): bei Waffen **ohne nutzbare
Alt-Funktion** (MPs, Pistolen aller Klassen außer Covert Ops, Kar98 /
Carbine ohne geladene Gewehrgranate) hebt sie die Visierung, sonst
bleibt sie original (Zielfernrohr, Gewehrgranate, Schalldämpfer,
MG-Zweibein, Messerwurf, Fernglas). Im Halten-Modus beobachtet cgame die
auf `weapalt` gelegte Taste und senkt die Visierung beim Loslassen; ein
Waffenwechsel zu einer Alt-Waffe, Tod, Limbo oder ein Server ohne ADS
beenden das Zielen sofort. Abschalten: `cg_vgAdsOnAlt 0` bzw. „Zielen:
auch mit Alt-Waffe-Taste: Nein“. Zusätzlich eine eigene Taste: `+vg_ads`
unter **Optionen → Steuerung → VANGUARDMOD → Über Kimme und Korn
zielen** (keine Standardtaste). `cg_vgAdsToggle 1` = Umschalten statt
Halten (für beide Tasten). Die
Waffe kommt zum Auge, die Sicht zoomt leicht (`vg_fun_ads_zoom` 1.2), die
Streuung sinkt (`vg_fun_ads_spread` 0.6 = 40 % weniger), man läuft
langsamer (`vg_fun_ads_speed` 0.6) und kann nicht sprinten. Dauer
`vg_fun_ads_time` (200 ms), Waffengruppen `vg_fun_ads_weapons` (**23** =
1 Pistolen + 2 MPs + 4 Kar98 / Carbine + 16 getragene MGs;
**Scharfschützenwaffen sind standardmäßig aus**: 32 = K43 / Garand ohne
Zielfernrohr, 64 = FG42; Bit 8 war bis dev3 das FG42 und ist
stillgelegt, damit ein von dev3 gespeichertes 31 genau wie der neue
Standard 23 wirkt - kein Admin muss etwas ändern). Nicht
beim Waffenwechsel und Nachladen, auf Leitern, beim Schwimmen, an MG /
Flak / Panzer, mit Fernglas oder Zielfernrohr, tot, im Limbo oder beim
Totstellen; liegend geht es. Bots zielen nie über Kimme und Korn. Admins:
`!insanity ads` oder AIM DOWN SIGHTS im FUN-Menü. Spieler-Optionen:
`cg_vgAdsSensitivity` (0 = Maus passend zum Zoom), `cg_vgAdsCrosshair`
(0 = Fadenkreuz aus, sobald die Visierung halb oben ist). Seit v0.25.0
liegen Kimme und Korn bei jeder Waffe auf der Bildmitte - berechnet aus
Kimme, Korn und Augenabstand der Waffe (`cg_vg_adssights.h`), bei jedem
`cg_fov`, Seitenverhältnis und Blickwinkel; der Ärmel blendet beim
Anlegen aus, der Rückstoß der Hand bleibt zu einem Viertel sichtbar.
Grenzen der Original-Modelle: Sten-Diopter ohne Loch, Browning-Klappe
ohne Öffnung, FG42-Zielfernrohrmontage auf der Kimme. Die K43 bleibt
ohne Kimme und Korn (Owner-Entscheidung): der Stiel ihrer
Zielfernrohrmontage stünde auf der Bildmitte.

## Weapon damage, medics, cabinets, team damage (tuning)

The server's own numbers for things the stock game has fixed. Every default
is the stock value, and with `vg_fun 0` all of them are ignored. A map can
set them for itself like every other fun cvar.

### Damage and blast radius

`-1` = stock, `0` = none, up to 1000. A full hit does exactly the number;
distance, armour, hit region and the covert ops' double stab work on it as
usual.

| Cvar | Weapons | Stock |
|---|---|---|
| `vg_fun_dmg_knife` | knife from the front (not the backstab, not thrown knives) | 10 |
| `vg_fun_dmg_sten` | Sten, MP34 | 14 |
| `vg_fun_dmg_fg42` / `vg_fun_dmg_fg42scope` | FG42 / through the scope | 16 / 30 |
| `vg_fun_dmg_pistol` | Luger, Colt, silenced, akimbo | 18 |
| `vg_fun_dmg_smg` | MP40, Thompson | 18 |
| `vg_fun_dmg_mg` | mobile MG42, Browning | 18 |
| `vg_fun_dmg_emplaced` | fixed and tank MGs (a map's own value is scaled) | 20 |
| `vg_fun_dmg_rifle` / `vg_fun_dmg_sniper` | K43, Garand, Kar98, Carbine / through the scope | 34 / 50 |
| `vg_fun_dmg_flamer` | flamethrower and burning, per tick | 5 |
| `vg_fun_dmg_grenade`, `vg_fun_radius_grenade` | hand grenades | 250, 250 |
| `vg_fun_dmg_riflenade`, `vg_fun_radius_riflenade` | rifle grenades | 250, 250 |
| `vg_fun_dmg_landmine`, `vg_fun_radius_landmine` | landmines | 250, 250 |
| `vg_fun_dmg_satchel`, `vg_fun_radius_satchel` | satchel charge | 250, 250 |
| `vg_fun_dmg_panzer`, `vg_fun_radius_panzer` | Panzerfaust, Bazooka | 400, 300 |
| `vg_fun_dmg_mortar`, `vg_fun_radius_mortar` | mortar | 400, 400 |
| `vg_fun_dmg_dynamite`, `vg_fun_radius_dynamite` | dynamite | 400, 400 |
| `vg_fun_dmg_airstrike`, `vg_fun_radius_airstrike` | airstrike, per bomb | 400, 400 |
| `vg_fun_dmg_artillery`, `vg_fun_radius_artillery` | artillery, per shell | 400, 400 |

**Players only.** Tanks, barriers, command posts and other objectives take
the stock damage in the stock radius, so a map plays as it was built: a
dynamite with damage 0 still blows up the wall. The Venom, trip mines,
thrown knives, poison and the bundle grenade have settings of their own;
`vg_fun_dmg_ppsh` belongs to the PPSh (see there).

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_headshot_min` | 0 | 0..500 | A headshot does at least this much (0 = stock: 50 with `vanguard_hitbox_mode 0`, no minimum with the hit regions). The headshot multiplier is `vanguard_dmg_head` |
| `vg_fun_adrenaline_damage` | 50 | 0..100 | Percent of the damage that gets through adrenaline |

*Deutsch:* `vg_fun_headshot_min` ist der Mindestschaden eines Kopftreffers
(0 = unverändert). Den Kopfschuss-Faktor stellt man wie bisher mit
`vanguard_dmg_head` ein.

### Medics, cabinets, stamina

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_medicregen` | 3 | 0..50 | HP a medic heals himself per second up to 90 % |
| `vg_fun_medicregen_high` | 2 | 0..50 | the same above 90 % |
| `vg_fun_medicregen_pause` | 0 | 0..60000 | ms after a hit in which a medic heals himself neither by himself nor with his own packs |
| `vg_fun_cabinet_health` | 10 | 1..600 | seconds between two refills of a health cabinet |
| `vg_fun_cabinet_ammo` | 60 | 1..600 | seconds between two refills of an ammo cabinet (a change counts after the running interval) |
| `vg_fun_stamina` | 1.0 | 0..10 | how fast stamina comes back; 0 = only with adrenaline. Not in Trickjump |

### Team damage that hits back

- `vg_fun_reflect` (0, 0..5): this share of the damage to a team mate also
  hits the shooter. 1 = the full damage, 0.5 = half. Works with friendly
  fire on and off; with it off the team mate is unhurt and the plain weapon
  damage counts. Never in modes where everybody is an enemy.
- `vg_fun_reflect_weapons` (31): which weapons, add up: 1 guns, 2 grenades,
  4 knives, 8 Panzerfaust, 16 flamethrower, 32 mortar, 64 satchel,
  128 airstrike and artillery, 256 dynamite, 512 mines.

### Hit sound

`vg_fun_hitvolume 1` makes the hit sound louder the more damage the hit did.
A player can switch it off for himself with `cg_vgHitVolume 0`. Off by
default, because the volume tells the shooter something the stock game does
not.

### Diagnostic

`developer 1`: `VG_Reflect: shooter=2 target=4 damage=60 back=30 mod=MOD_MP40`.
With `sv_cheats 1`, `rcon vg_funtest blast <attacker> <mod> <damage> <radius>
<x> <y> <z>` sets off an explosion at a point.

## PPSh and bundle grenade

Two extra weapons, both off by default. With both switched off, and always
on a cup server (`vg_fun 0`), nothing of them exists: not in the limbo menu,
not in the class lists, not in what the server sends.

The mod has no models of its own for them yet. Until then the PPSh looks and
sounds like the Sten and the bundle grenade like the stick grenade.

### PPSh

A sub-machine gun that both teams can choose in the limbo menu as the last
primary weapon of the class (also with `/class`, e.g. `/class s 6`). It can be
dropped and picked up, counts for light weapons XP and has its own line in
the weapon statistics (`PPSH`). Our hit regions and `vanguard_dmg_*` work with
it like with every other gun.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_ppsh` | 0 | 0, 1 | 1 = it can be chosen |
| `vg_fun_ppsh_classes` | 13 | 0..31 | who: 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops |
| `vg_fun_ppsh_teams` | 3 | 0..3 | 1 Axis, 2 Allies |
| `vg_fun_ppsh_clip` | 35 | 5..100 | rounds in the magazine (71 = the drum) |
| `vg_fun_ppsh_ammo` | 70 | 0..500 | rounds in reserve at spawn; he can carry three magazines, or this when it is more |
| `vg_fun_ppsh_rate` | 140 | 50..1000 | ms between two shots (MP40: 150) |
| `vg_fun_dmg_ppsh` | -1 | -1..1000 | damage; -1 = 19 (MP40: 18) |

`!war ppsh` gives it to everybody, also with `vg_fun_ppsh 0`. A change of
the settings reaches the menu at once and a player at his next spawn. A
soldier who has earned the second sub-machine gun can carry the MP40 or
Thompson beside it. Aiming down sights does not work with it yet: that needs
the final model. Bots use it when they get it (weapon war), but do not choose
it.

### Bundle grenade

Six heads tied around a stick grenade, thrown by a soldier who knows
explosives. It is there for trucks and other light vehicles.

- **Who:** by default a soldier with engineering level 3 and heavy weapons
  level 4. He finds it on the grenade key (4), behind the hand grenades, as
  soon as he has the levels. Bots do not get it.
- **How many:** `vg_fun_bundle_count`; one comes back
  `vg_fun_bundle_cooldown` seconds after a throw. Ammo packs and cabinets do
  not refill it, and a revive does not give a new one.
- **Throw:** like a hand grenade with the same 4 second fuse, but not as far.
- **Players** take `vg_fun_bundle_damage` within `vg_fun_bundle_radius`.
- **Vehicles** take `vg_fun_bundle_vehicledamage` (the Gold Rush truck has
  1050). A vehicle with a mounted gun is a tank and takes
  `vg_fun_bundle_tankdamage`, by default no more than from a hand grenade.
  Never the own team's vehicle.
- **Every other objective** is hurt exactly as by a hand grenade: what needs
  a satchel charge or dynamite does not react to it, so a map plays as it
  was built.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_bundle` | 0 | 0, 1 | 1 = on |
| `vg_fun_bundle_classes` | 1 | 0..31 | who: 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops |
| `vg_fun_bundle_engineer` | 3 | 0.. | engineering level needed, 0 = none |
| `vg_fun_bundle_heavy` | 4 | 0.. | heavy weapons level needed, 0 = none |
| `vg_fun_bundle_count` | 1 | 1..10 | how many he carries |
| `vg_fun_bundle_cooldown` | 60 | 0..600 | seconds until the next one, 0 = only at spawn |
| `vg_fun_bundle_damage` | 400 | 0..1000 | damage to players at the centre |
| `vg_fun_bundle_radius` | 300 | 1..1000 | radius for players |
| `vg_fun_bundle_vehicledamage` | 600 | 0..10000 | damage to trucks and the like at the centre |
| `vg_fun_bundle_tankdamage` | 250 | 0..10000 | the same for tanks (hand grenade: 250) |

It is not handed out in a weapon war, a knife round or a game mode that has
weapons of its own.

### Own models

A pk3 with own models brings `weapons/vg_ppsh_own.weap` or
`weapons/vg_bundle_own.weap` along; the client loads that file instead of the
stand-in `weapons/vg_ppsh.weap` / `weapons/vg_bundle.weap`. Server and client
need the same pk3.

### Diagnostic

`developer 1`: `VG_Bundle: client=0 thrown, left=0 next in 60 s` and
`VG_Bundle: target=145 kind=1 damage 230 -> 552` (kind 0 player, 1 vehicle,
2 tank).

### Deutsch (Kurzfassung)

**PPSh** (`vg_fun_ppsh`): Maschinenpistole für beide Teams, im Limbo-Menü als
letzte Hauptwaffe der Klasse. Einstellbar sind Klassen, Teams, Magazin,
Reserve, Feuertempo und Schaden. `!war ppsh` gibt sie allen.
**Geballte Ladung** (`vg_fun_bundle`): Granatenbündel gegen Laster und andere
leichte Fahrzeuge für Soldaten mit Pionier-Stufe 3 und Schwere-Waffen-Stufe 4,
auf der Granatentaste (4). Nach einem Wurf kommt nach
`vg_fun_bundle_cooldown` Sekunden die nächste. Panzer und alle anderen
Missionsziele nehmen nur so viel Schaden wie von einer Handgranate; was
Sprengladung oder Dynamit braucht, reagiert nicht. Beide sind ab Werk aus und
auf Cup-Servern nie da. Eigene Modelle fehlen noch: bis dahin sieht die PPSh
aus wie die Sten und die Ladung wie eine Stielhandgranate.

## Shotgun and Molotov cocktail

Two more weapons, both off by default and never there on a cup server
(`vg_fun 0`). No own models yet: the shotgun looks like the K43 (its sounds
are our own), the Molotov cocktail like the smoke marker with a burning rag.

### Shotgun

A pump gun that both teams can choose in the limbo menu, behind all other
primary weapons of the class. One shot is several pellets, and every pellet is
a bullet like any other: same trace, same hit regions and `vanguard_dmg_*`,
same loss over distance. Deadly close up, weak from afar.

It is loaded **shell by shell**. The fire button ends the loading after the
shell at hand, so a half full gun can shoot at once.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_shotgun` | 0 | 0, 1 | 1 = it can be chosen |
| `vg_fun_shotgun_classes` | 13 | 0..31 | who: 1 soldier, 2 medic, 4 engineer, 8 field ops, 16 covert ops |
| `vg_fun_shotgun_teams` | 3 | 0..3 | 1 Axis, 2 Allies |
| `vg_fun_shotgun_pellets` | 8 | 1..16 | pellets per shot |
| `vg_fun_shotgun_damage` | 12 | 0..500 | damage of one pellet, before hit region and distance |
| `vg_fun_shotgun_spread` | 900 | 0..4000 | spread (MP40: up to 400); it does not depend on moving |
| `vg_fun_shotgun_clip` | 5 | 1..20 | shells in the gun |
| `vg_fun_shotgun_ammo` | 15 | 0..200 | shells in reserve at spawn; he can carry three fillings, or this when it is more |
| `vg_fun_shotgun_rate` | 900 | 200..5000 | ms between two shots |
| `vg_fun_shotgun_reload` | 550 | 100..5000 | ms to load one shell |

With `vanguard_hitbox_mode 0` the stock rule "a headshot does at least 50"
counts for each pellet. In the statistics (`SHTG`) shots and hits are counted
in pellets. Bots shoot with it when they pick one up, but do not choose it.

### Molotov cocktail

A bottle on the grenade key (4) that breaks on the first thing it hits and
burns on the floor below for a while. The fire hurts players only, the thrower
too, and team mates by the friendly fire rules; objectives and vehicles do not
care. It does not burn in water. One comes back some time after a throw; ammo
packs and cabinets do not refill it. Bots do not get it.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_molotov` | 0 | 0, 1 | 1 = on |
| `vg_fun_molotov_classes` | 5 | 0..31 | who, bits as above (soldier and engineer) |
| `vg_fun_molotov_count` | 1 | 1..10 | how many he carries |
| `vg_fun_molotov_cooldown` | 45 | 0..600 | seconds until the next one, 0 = only at spawn |
| `vg_fun_molotov_damage` | 25 | 0..500 | health points per second in the fire |
| `vg_fun_molotov_radius` | 110 | 32..400 | radius of the fire |
| `vg_fun_molotov_duration` | 8 | 1..60 | seconds it burns |

### Guns that stay cool

`vg_fun_noheat` (default 0): 1 = Sten and MP34 do not overheat, 2 = the
soldier's machine gun does not, 3 = both. Mounted guns are not affected.

### Own models

As for the PPSh: `weapons/vg_shotgun_own.weap` and
`weapons/vg_molotov_own.weap` in a pk3 replace the stand-ins.

### Diagnostic

`developer 1`: `VG_Molotov: fire=314 owner=0 at=(...) radius=110 duration=8000`
and `VG_Molotov: burn fire=314 victim=1 damage=13 health=83`.

### Deutsch (Kurzfassung)

**Schrotflinte** (`vg_fun_shotgun`): für beide Teams, im Limbo-Menü als letzte
Hauptwaffe. Jedes Schrotkorn zählt wie eine eigene Kugel, auch bei unseren
Trefferzonen. Geladen wird Patrone für Patrone; die Feuertaste bricht das Laden
ab. Einstellbar: Klassen, Teams, Zahl der Körner, Schaden, Streuung, Magazin,
Reserve, Tempo und Ladezeit. **Molotow-Cocktail** (`vg_fun_molotov`): auf der
Granatentaste (4), zerbricht beim Aufprall und brennt am Boden. Schadet nur
Spielern, auch dem Werfer. Einstellbar: Klassen, Anzahl, Wartezeit, Schaden pro
Sekunde, Radius und Brenndauer. **`vg_fun_noheat`**: 1 = Sten/MP34, 2 = MG des
Soldaten, 3 = beide überhitzen nicht mehr. Alles ab Werk aus, auf Cup-Servern
nie da. Eigene Modelle fehlen noch.

## Kinds of mines and smoke grenades

The game knows 64 weapon numbers, and nearly all of them are taken. So a new
mine is no new weapon: it is a **kind** of the landmine, and the gas grenade is
a kind of the covert ops' smoke grenade. All kinds share the charge bar and
the place on the number key.

| Kind | Switch | What it does |
|---|---|---|
| Bouncing mine | `vg_fun_bouncemine` | jumps up before it explodes and reaches further |
| Gas mine | `vg_fun_gasmine` | no blast; lets out a cloud of poison gas |
| Trip mine | `vg_fun_tripmines` | on a wall, with a wire: [Trip mines](#trip-mines-v0150) |
| Gas grenade | `vg_fun_gasnade` | the smoke grenade with poison gas |

### Choosing a kind

With the mine or smoke grenade in hand:

- **the same number key again** (`7`, covert ops `5`): landmine -> bouncing
  -> gas -> trip mine -> from the start. Only what the server offers is in the
  round. If the player has something else on that key (the adrenaline of
  `vg_fun_classmod_carry 8`), it comes behind the last kind.
- **the Alt Weapon key** (right mouse button): the next kind.
- **`/vg_nextkind`**, for a key of your own (Options -> Controls ->
  VanguardMod); `vg_tripmine` goes straight to the trip mine.

Each player can switch off the first two: `cg_vgKindKey 0` and `cg_vgKindAlt 0`
(Options -> Game, page 2). Then those keys do what they always did. The choice
lasts until the end of the map. On a server without kinds nothing changes.

### Mines

Bouncing and gas mines are landmines in every other way: thrown and armed the
same, spotted, flagged and defused the same, under the same team limit, the
same friendly fire rules and `vg_fun_landmine_team`. The own team reads the kind
under the crosshair. A game mode without landmines has none of them either.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_bouncemine` | 0 | 0, 1 | 1 = on |
| `vg_fun_bouncemine_classes` | 4 | 0..31 | who, of those who have landmines (4 engineer) |
| `vg_fun_bouncemine_max` | 0 | 0..64 | armed ones per player, 0 = only the team's limit |
| `vg_fun_bouncemine_damage` | 250 | 0..1000 | damage to players at the centre |
| `vg_fun_bouncemine_radius` | 320 | 16..1000 | radius for players (landmine: 250) |
| `vg_fun_bouncemine_height` | 48 | 0..256 | how high it jumps, less under a low ceiling |
| `vg_fun_gasmine` | 0 | 0, 1 | 1 = on |
| `vg_fun_gasmine_classes` | 4 | 0..31 | who |
| `vg_fun_gasmine_max` | 0 | 0..64 | armed ones per player, 0 = only the team's limit |
| `vg_fun_gasmine_damage` | 10 | 0..500 | health points per second |
| `vg_fun_gasmine_radius` | 200 | 32..800 | radius of the cloud |
| `vg_fun_gasmine_duration` | 10 | 1..60 | seconds the cloud stays |
| `vg_fun_gasmine_linger` | 3 | 0..60 | seconds the poison goes on outside of it |

Everything but players takes a landmine's damage from a bouncing mine, so
objectives stay as they are.

### Gas grenade

`vg_fun_gasnade` (0), `_classes` (16), `_damage` (10), `_radius` (250),
`_duration` (12), `_linger` (3); meaning and ranges as for the gas mine.

**The gas** is green, blocks the view a little like smoke and poisons enemies
who stand in it, not through walls, and not the thrower's team. It is the
poison of the [poison syringes](#poison-syringes): the same green edge of the
screen, and a health pack, a cabinet or adrenaline cure it
(`vg_fun_poison_cure`), but it needs no `vg_fun_poison`. Kills read "was gassed
by". When the thrower leaves or changes teams the rest is only fog.

### Poisoned throwing knives

`vg_fun_throwknives_poison` (0..100, default 0) = health points per second a
[thrown knife](#throwing-knives-v090) takes after the hit,
`vg_fun_throwknives_poison_time` (1..60, default 5) = for how many seconds.

### The weapon list on the screen

On servers with kinds a small list appears at the left edge when a player
presses a number key or changes the kind (same key again, Alt Weapon,
`vg_nextkind`), and fades out after a moment: one narrow row per key with the
pictures of the weapons on it. For the mine or smoke grenade in the hand the
row shows its kinds, the chosen one marked. The mouse wheel, a spawn, a pickup
or an empty gun do not bring it up. It keeps clear of the fireteam list and the
messages and gets smaller when there is little room. Nothing is shown to
spectators and in demos.

| Cvar (player) | Default | Meaning |
|---|---|---|
| `cg_vgWeaponList` | -1 | -1 = after a number key or a change of the kind, where the server has kinds; 0 = never; 1 = the same on every server; 2 = after every change of the weapon, on every server; 3 = always |
| `cg_vgWeaponListTime` | 1500 | ms it is shown, the last 300 fading |
| `cg_vgWeaponListSide` | 0 | 0 left, 1 right |
| `cg_vgWeaponListX`, `cg_vgWeaponListY` | 0 | moves it by so many units (the screen is 480 high) |
| `cg_vgWeaponListSize` | 1 | 0.5..2 |
| `cg_vgWeaponListNames` | 0 | 1 = with names, a row for each weapon |
| `cg_vgWeaponListAmmo` | 0 | 1 = with ammunition, a row for each weapon |

The six pictures of the kinds (`icons/vg_kind_*`) are our own, drawn by
`assets-source/kindicons/make.py`.

All of it is in Options -> Game, page 2.

### For developers

- The kind and the allowed kinds are one playerState slot,
  `stats[STAT_VG_KINDS]` (layout in `src/game/bg_vg_kinds.h`), always 0 in cup
  mode. The client asks with `vgkind <0 mine, 1 smoke> <kind>`.
- On a placed mine or a cloud `s.dmgFlags` is the kind.
- **`WP_VG_TRIPMINE` is no weapon number any more.** Up to v0.25.8 the trip mine
  was weapon 57; that is the shotgun now. A player with a trip mine holds
  `WP_LANDMINE`; `vg_BG_HeldWeapon(ps)` gives the table row. Lua scripts that
  asked for weapon 57 have to look at the kind. The weapon statistics never had
  a trip mine of their own (they count as landmines), so saved ones stay right.
  A demo recorded with v0.25.8 or older shows a carried trip mine wrongly.
- Weapon numbers in use: 61 of 64 (0..60).

`developer 1`: `VG_Kinds: client=0 throws weapon=26 kind=1 ent=314`,
`VG_Kinds: mine=314 jumps 48 in 346 ms`, `VG_Gas: cloud=317 owner=0 ...`,
`VG_Poison: infect attacker=0 victim=1 source=1 damage=10 ms=4000`.

### Deutsch (Kurzfassung)

Neue Minen sind **Sorten der Landmine**, die Gasgranate ist eine Sorte der
Rauchgranate des Covert Ops. Alle Sorten teilen sich Ladebalken und Taste.
**Springmine** (`vg_fun_bouncemine`): springt hoch und explodiert mit größerem
Radius. **Gasmine** (`vg_fun_gasmine`): statt der Explosion kommt eine Giftwolke.
**Stolperdraht-Mine** (`vg_fun_tripmines`): wie bisher an der Wand.
**Gasgranate** (`vg_fun_gasnade`): Rauchgranate mit Giftgas.

**Wechseln** mit der Mine oder Granate in der Hand: dieselbe Zifferntaste noch
einmal (`7`, Covert Ops `5`), Rechtsklick (Alt-Waffe) oder `/vg_nextkind` auf
einer eigenen Taste. Die ersten beiden kann jeder für sich abschalten
(`cg_vgKindKey 0`, `cg_vgKindAlt 0`; Optionen -> Spiel, Seite 2).

Das **Gas** vergiftet nur Gegner, nicht durch Wände, und wirkt noch kurz nach.
Medipack, Schrank oder Adrenalin heilen. Einstellbar sind Klassen, Schaden,
Radius, Dauer, Nachwirkung und Höchstzahl pro Spieler. **Wurfmesser** können
auch vergiften (`vg_fun_throwknives_poison`, `_poison_time`).

**Waffenliste:** Auf Servern mit Sorten erscheint beim Drücken einer
Zifferntaste oder beim Wechsel der Sorte kurz links eine kleine Liste: Taste und
Bild, bei der gewählten Mine oder Granate ihre Sorten. Mausrad, Spawn und
Aufheben zeigen sie nicht. Einstellbar mit `cg_vgWeaponList` (nie, Zifferntaste,
jeder Wechsel, immer), Dauer, Seite, Lage, Größe, Namen und Munition. Ab Werk ist alles aus; auf Cup-Servern gibt es keine Sorten.

## Small play rules

About eighty small switches for the rules of the game, each with a setting of
its own. **Every default is the stock game**, and on a cup server
(`vg_fun 0`) none of them does anything. They work next to each other and
with the wars and game modes; a mapper may set them for his map.

None of them touches the hit regions or `vanguard_dmg_*`: they work on the
damage that came out of those, or on something else altogether.

### Damage

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_ff_landmines` | 0 | 0, 1 | 1 = landmines hurt team mates also with friendly fire off |
| `vg_fun_ff_tripmines` | 0 | 0, 1 | the same for trip mines |
| `vg_fun_ff_boost` | 0 | 0, 1 | 1 = with friendly fire off a team mate's grenade still pushes (grenade boost) without hurting |
| `vg_fun_selfdamage` | 1 | 0, 1 | 0 = your own weapons do not hurt you, but still push (falls still hurt) |
| `vg_fun_playerdamage` | 1 | 0, 1 | 0 = players cannot hurt each other |
| `vg_fun_instagib_damage` | 0 | 0..1000 | with `vg_fun_instagib`: 0 = just lethal, 160 = down but can be revived, 400 = gone |
| `vg_fun_knife_gib` | 0 | 0, 1 | 1 = one stab ends a player who lies on the ground |
| `vg_fun_gib_damage` | 113 | 1..174 | bullet damage a player on the ground takes before he has to go to limbo |
| `vg_fun_goomba_team` | 0 | 0, 1 | with `vg_fun_goomba`: 1 = stomping hurts team mates (when friendly fire is on) |
| `vg_fun_goomba_self` | 100 | 0..100 | percent of his own fall damage for a stomper who lands on a head |
| `vg_fun_goomba_gib` | 0 | 0, 1 | 1 = a stomp always gibs |
| `vg_fun_hitsound_wounded` | 1 | 0, 1 | 0 = no hit sound for shots at a player on the ground |
| `vg_fun_hitsound_blast` | 1 | 0, 1 | 0 = no hit sound for explosives |
| `vg_fun_hitsound_team` | 1 | 0, 1 | 0 = no warning sound for hitting team mates |
| `vg_fun_kill_health` | 0 | 0..200 | health points for killing an enemy, up to full health |
| `vg_fun_deathnade` | 0 | 0..100 | chance in percent that a killed player drops a live hand grenade; not after `/kill`. It counts as his grenade |

### Mines and dynamite

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_landmine_team` | 0 | 0..2 | who sets off his own team's landmines: 0 everybody, 1 only engineers, 2 only the one who planted it (and only he can defuse it) |
| `vg_fun_tripmine_team` | 0 | 0, 1 | 1 = team mates and the owner trip them too; what the blast does to them follows friendly fire |
| `vg_fun_dynamite_defuse` | 1 | 0, 1 | 0 = only the enemy can defuse a dynamite |
| `vg_fun_dynamite_timer` | 0 | 0..2 | 1 = the team sees every dynamite of its own on an objective with the seconds left; 2 = the enemy sees that there is one, without the time |
| `vg_fun_minespot` | 0 | 0..2048 | battle sense 4 reveals landmines for the whole team by looking at them from this close (units); 0 = off |

Every player can hide the dynamite list with `cg_vgDynamite 0`.

### Medics and field ops

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_medic_ownpacks` | 1 | 0..2 | 0 = no healing with his own packs, 2 = they heal but do not cure poison |
| `vg_fun_medic_fullrevive` | 0 | 0, 1 | 1 = a medic with that skill is always revived with full health |
| `vg_fun_medic_akimbo` | 1 | 0, 1 | 0 = one pistol only |
| `vg_fun_medic_smg` | 1 | 0, 1 | 0 = pistol only, and he picks no sub-machine gun up |
| `vg_fun_medic_adrenaline` | 1 | 0, 1 | 0 = no adrenaline syringe |
| `vg_fun_adrenaline_charge` | 100 | 0..100 | percent of the charge bar an adrenaline shot costs |
| `vg_fun_revive_notice` | 0 | 0, 1 | 1 = everybody reads who revived whom |
| `vg_fun_deathpack_speed` | 100 | 0..1000 | how far the packs of `g_dropHealth` / `g_dropAmmo` fly |
| `vg_fun_ammopack_helmet` | 0 | 0, 1 | 1 = an ammo pack gives a lost helmet back |
| `vg_fun_airstrike_refund` | 0 | 0..100 | percent of the charge a field ops gets back when the pilot aborts |
| `vg_fun_airstrike_teamblock` | 1 | 0, 1 | 0 = his own team standing over the smoke does not block it |
| `vg_fun_airstrike_skill` | 0 | 0..4 | signals level from which no player blocks his strikes, 0 = none |
| `vg_fun_airstrike_notice` | 0 | 0, 1 | 1 = everybody reads who blocked it |
| `vg_fun_airstrike_xp` | 0 | 0..50 | battle sense XP for the enemy who blocked it |
| `vg_fun_artillery_warn` | 0 | 0, 1 | 1 = "Get out!" for a player who stands where his own team's airstrike or artillery comes down |
| `vg_fun_cabinet_refill` | 0 | 0..100 | a health or ammo pack thrown at a cabinet fills this much of it, in percent. Cabinets that never run empty take none |
| `vg_fun_ammo_view` | 0 | 0, 1 | 1 = a field ops who aims at a team mate reads his ammunition above the name |
| `vg_fun_wounded_names` | 0 | 0, 1 | 1 = medics read the names of wounded team mates they can see (`cg_vgWoundedNames 0` hides them) |

### All classes

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_health_soldier`, `_medic`, `_engineer`, `_fieldops`, `_covertops` | 0 | 0..500 | full health of the class. 0 = stock: 100, 10 more for each medic in the team, more with battle sense. A number replaces all of that; medics still spawn a little below and heal up to it |
| `vg_fun_revive_all` | 0 | 0..30 | seconds in which everybody helps a wounded team mate up: stand next to him, look at him, hold the activate key. 0 = medics only. No XP for it |
| `vg_fun_revive_all_health` | 25 | 1..100 | percent of full health he then has |
| `vg_fun_breath` | 12 | 1..30 | seconds of air under water |
| `vg_fun_tank_wait` | 0 | 0..60 | seconds before a player can man a tank gun again after getting off |

**A charge bar for each class:** changing the class does not have to be a way
to a full bar. ET: Legacy has that already: with `g_stickyCharge 2` every class
keeps its own bar over deaths and class changes (1 = only after `/kill`, 0 =
always full). It works on cup servers too, so there is no `vg_fun_*` for it.

### Weapons

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_smg_choice` | 0 | 0, 1 | 1 = MP40 and Thompson in the limbo menu of both teams (`vg_fun_bothsmg` hands out both at once) |
| `vg_fun_smg_rate` | 100 | 25..400 | fire rate of MP40, Thompson, Sten, MP34 and PPSh in percent |
| `vg_fun_soldier_smg` | 1 | 0, 1 | 0 = no MP40 / Thompson as a soldier's main weapon, he needs a heavy one |
| `vg_fun_soldier_pistol` | 0 | 0, 1 | 1 = a soldier with the sub-machine gun as side arm keeps his pistol |
| `vg_fun_mortar_size` | 0 | 0..32 | half the width of a mortar shell; 8 and it no longer fits through slits |
| `vg_fun_weapon_dropammo` | 0 | 0, 1 | 1 = a dropped weapon keeps its spare ammo |
| `vg_fun_weapon_ammohint` | 0 | 0, 1 | 1 = a bar shows how full a weapon on the ground is |
| `vg_fun_switch_speed` | 100 | 25..400 | how fast weapons are changed, in percent; scope, silencer and rifle grenade keep their time |
| `vg_fun_grenade_warn` | 0 | 0..1000 | a live grenade closer than this (units) shows as a red picture around the crosshair, in its direction: up = in front, down = behind. 0 = off; `cg_vgGrenadeWarning 0` hides it |

After the panzerfaust, a smoke grenade or the adrenaline the game takes the
main weapon, else the pistol. Every player can choose with `cg_vgNextWeapon`: 0
that order, 1 knife, 2 pistol, 3 main weapon, 4 grenade, 5 the weapon he held
before.

### Covert ops

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_covert_spread` | 100 | 0..100 | spread through the scope in percent for level 4 |
| `vg_fun_satchel_switch` | 0 | 0, 1 | 1 = back to the main weapon after the blast instead of the next satchel |
| `vg_fun_disguise_damage` | 100 | 0..100 | percent of the damage he takes in disguise |
| `vg_fun_disguise_splash` | 100 | 0..100 | the same for explosions |
| `vg_fun_disguise_seen` | 1 | 0, 1 | 0 = silent shots an enemy sees do not cost the uniform |
| `vg_fun_disguise_loud` | 1 | 0, 1 | 0 = loud weapons do not cost it |
| `vg_fun_disguise_mg` | 1 | 0, 1 | 0 = a mounted gun does not cost it, neither manning it nor firing |
| `vg_fun_disguise_any` | 0 | 0, 1 | 1 = any weapon, the knife too, costs it when an enemy looks |
| `vg_fun_disguise_voice` | 0 | 0, 1 | 1 = in disguise his "Need a medic!" and "I need ammo!" to the team go to the enemy, under the name on his uniform. His own team hears nothing then |
| `vg_fun_smoke_xp` | 0 | 0..50 | XP when his smoke covers a team mate who revives or arms dynamite on an objective |

### `/kill`, spawn, teams, movement

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_kill_max` | -1 | -1..1000 | how often `/kill` works per map, 0 = never, -1 = no limit |
| `vg_fun_kill_charge` | -1 | -1..100 | charge bar after `/kill` in percent, -1 = stock (full). To keep the bar as it was: `g_stickyCharge 1` |
| `vg_fun_kill_poisoned` | 1 | 0, 1 | 0 = not while poisoned, by a medic or by `!poison` |
| `vg_fun_spawnshield` | 3 | 0..30 | seconds of protection after a spawn |
| `vg_fun_spawnshield_fire` | 1 | 0, 1 | 0 = the first shot ends it |
| `vg_fun_teamchange_free` | 0 | 0, 1 | 1 = once per life a player changes teams without dying (not with limited lives or in a game mode) |
| `vg_fun_objective_drops` | 0 | 0..100 | how often he can drop the objective per life, 0 = no limit |
| `vg_fun_jump_stamina` | 0 | 0..100 | percent of stamina needed for a jump |
| `vg_fun_spawntime_players` | 0 | 0..64 | so many players (bots too) for the map's full respawn time; with fewer it gets shorter. 0 = off |
| `vg_fun_spawntime_min` | 50 | 10..100 | percent of the respawn time on an empty server; in between it grows evenly, in whole seconds |

`!insanity` and the in-game information say how many of these rules a server
changed. Diagnostic: `vg_funtest weapons <slot>` (rcon, `sv_cheats 1`) lists
what a player carries.

### Deutsch (Kurzfassung)

Rund achtzig kleine Schalter für die Spielregeln. **Ab Werk ist alles wie im
normalen Spiel**, und auf Cup-Servern (`vg_fun 0`) wirkt keiner davon. Die
Trefferzonen und `vanguard_dmg_*` bleiben unberührt.

- **Schaden:** Minen und Tripminen gegen das eigene Team, Granatensprung ohne
  Schaden, kein Eigenschaden, kein Schaden zwischen Spielern, Messer beendet
  Verwundete, Kopfsprung (Goomba) auch bei Mitspielern, Treffertöne einzeln
  abschaltbar.
- **Minen und Dynamit:** wer eigene Minen auslöst, ob das eigene Team Dynamit
  entschärfen darf, Dynamit-Anzeige mit Restzeit (`cg_vgDynamite 0` blendet
  sie aus), Minen aufdecken mit Kampfgeist 4.
- **Sanitäter und Feldoffizier:** eigene Packs, volle Heilung beim
  Wiederbeleben, Waffen, Adrenalin-Kosten, blockierte Luftangriffe mit Meldung,
  XP und Rückgabe der Ladung, Helm durch Munitionspack.
- **Waffen:** beide Maschinenpistolen zur Wahl, Feuertempo, Waffen von
  Soldaten, Mörser passt nicht mehr durch Schlitze, liegende Waffen behalten
  ihre Munition und zeigen, wie voll sie sind.
- **Verdeckter Ermittler:** weniger Streuung, zurück zur Hauptwaffe nach der
  Sprengladung, Schaden in Verkleidung, wann die Uniform weg ist, XP für
  nützlichen Rauch.
- **`/kill` und Spawn:** Anzahl pro Map, Ladebalken danach, Schutz nach dem
  Spawn, Teamwechsel ohne Tod, Missionsziel fallen lassen, Springen nur mit
  Ausdauer, kürzere Wartezeit bis zum Spawn bei wenigen Spielern.
- **Alle Klassen:** höchste Gesundheit pro Klasse, jeder kann Verwundeten
  langsam aufhelfen (Aktivieren-Taste halten), Luft unter Wasser, Wartezeit
  für das Panzer-MG, Gesundheit für Abschüsse, scharfe Granate beim Tod,
  Waffen schneller wechseln. Eigene Ladeleiste je Klasse: `g_stickyCharge 2`.
- **Anzeigen:** Warnung vor Granaten mit Richtung und vor den Bomben des
  eigenen Teams, Namen über Verwundeten für Medics, Munition eines Mitspielers
  für Field Ops. Schränke lassen sich mit Päckchen auffüllen. Im Funk des
  Gegners kann ein getarnter Covert Ops Medic und Munition rufen.
- **Spieler:** `cg_vgNextWeapon` wählt die Waffe nach Panzerfaust oder
  Rauchgranate, `cg_vgGrenadeWarning` und `cg_vgWoundedNames` blenden die
  Anzeigen aus.

## Danger zones

A covert ops looks through his binoculars and presses attack: the place he
looks at becomes a danger zone for his team, e.g. a mined road or a window
with a sniper. Attack inside one of his own zones removes it again.

- **Command map and compass:** the own team sees a red ring. The enemy's
  client is never told, and neither are spectators.
- **Warning:** a team mate who walks in gets "DANGER ZONE" and a sound, at
  most every 3 seconds and not again until he has left the zone. With
  `vg_fun_dangerzones_compost 1` only while his team has a Command Post. Who
  marked the zone is not warned.
- **Gone** after `vg_fun_dangerzones_time`, when the covert ops changes the
  team or leaves, and at the end of the map. At his limit, a new mark
  replaces his oldest one.
- Finding landmines with the binoculars works as before (it needs no
  button), and field ops call artillery as before. In the binoculars weapon
  war attack calls artillery for every class, so nothing can be marked
  there. Bots do not mark and are not warned.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_fun_dangerzones` | 0 | 0..16 | zones per covert ops, 0 = off |
| `vg_fun_dangerzones_team` | 6 | 1..16 | zones per team |
| `vg_fun_dangerzones_time` | 120 | 0..3600 | seconds a zone stays, 0 = until the map ends |
| `vg_fun_dangerzones_radius` | 400 | 100..2000 | size in units; as high above and below the mark |
| `vg_fun_dangerzones_compost` | 1 | 0, 1 | 1 = warnings need the own Command Post, 0 = always |

Player side: `cg_vgDangerZones` (7) adds up 1 the rings, 2 the text, 4 the
sound; 0 = nothing. Log line: `VG_Zone: mark client=3 team=2 at=1200,-340,64
radius=400`. Code: `src/game/bg_vg_zones.{c,h}` (test `tests/zones/`),
`g_vg_fun_zones.c`, `src/cgame/cg_vg_zones.c`.

*Deutsch:* Ein Covert Ops markiert mit Fernglas und Feuertaste eine
Gefahrenzone; noch einmal in die eigene Zone = weg damit. Das eigene Team
sieht einen roten Ring auf der Karte, und wer hineinläuft, bekommt Text und
Ton, solange das Team einen Kommandoposten hat
(`vg_fun_dangerzones_compost 0` = immer). `vg_fun_dangerzones` ist die Zahl
der Zonen pro Covert Ops (0 = aus). Der Spieler stellt mit
`cg_vgDangerZones` ein, was er haben will: 1 Ringe, 2 Text, 4 Ton.

## For mappers

A map can choose its own fun settings: a weapon-war map that is always
`sniper`, a moon map with low gravity, a knife arena with instagib. The
server applies them automatically in fun mode; cup servers ignore them.
Code: `src/game/g_vg_funmap.c` (game glue) and
`src/game/g_vg_funmap_core.c` (whitelist and parser, unit-tested in
`tests/funmap/`).

### Option 1: worldspawn keys (in the .bsp)

Add keys to the map's **worldspawn** entity in your editor
(Radiant: select the world, Entity window), then compile as usual:

```
"vg_fun_weaponwar" "sniper"
"vg_fun_gravity"   "400"
```

Every other mod and stock ETLegacy ignore unknown worldspawn keys, so
the map stays fully playable everywhere.

### Option 2: sidecar file `maps/<mapname>.vgfun` (no recompile)

For maps you cannot or do not want to recompile, put a small text file
next to the .bsp **inside the map's pk3**, named after the map (lower
case, like the .bsp): `maps/<mapname>.vgfun`, e.g. `maps/oasis.vgfun`:

```
# moon arena: low gravity, snipers only
vg_fun_weaponwar sniper
vg_fun_gravity   200     // half of the moon would be ~130, 200 plays better
vg_fun_infinitesprint 1
```

Format: one `key value` per line (value may be in double quotes),
blank lines and `#` / `//` comments allowed, also after the value. A
line that is not accepted is skipped and logged with its line number;
the other lines still apply. Max. 8 KB.

If the .bsp has worldspawn keys **and** a sidecar sets the same key,
the **sidecar wins** (so a sidecar can correct a shipped map). Server
operators can also drop their own sidecar into a pk3 (or into
`<fs_homepath>/vanguard/maps/`) to give a map fun settings.

### Which keys are allowed

Only the fun-mode gameplay settings: every `vg_fun_*` cvar in the
tables of this document (falldamage, double jump, fast reload, throwing
knives, the whole feature pack including `vg_fun_gravity`, and the
v0.13.0 group-C features except the `vg_fun_sprees_sound_*` paths:
which sound files play is the operator's choice). Values
must be 1..31 characters of `A-Z a-z 0-9 . + -`; numeric values are
clamped to the same ranges as the cvars. To switch a weapon war off
for your map, write `vg_fun_weaponwar off` (empty values are refused).
The explosives & projectiles settings (v0.13.0) are allowed too; write
the party-panzer pattern with `+` between the rows, because `/` is not
a legal value character: `vg_fun_partypanzer_pattern 010+111+010`.
The items & classes settings (v0.13.0, `vg_fun_drop*`, `vg_fun_pickany*`,
`vg_fun_packthrow*`, `vg_fun_adrenshare*`, `vg_fun_classsteal*`,
`vg_fun_livesteal*`) are allowed as well, and so are the Venom settings
(v0.14.0, `vg_fun_venom*`; the gun still only works when the server has
its assets, `vg_fun_venom_available` itself is not a setting), and the
trip mine settings (v0.15.0, `vg_fun_tripmines*` except the read-only
`vg_fun_tripmines_assets`), and the Hide 'n Seek settings (v0.16.0,
`vg_fun_hns*` except `vg_fun_hns_taunt_sound`), and the movement
options (`vg_fun_aircontrol*`, `vg_fun_slide*`), and aim down sights
(v0.25.0, `vg_fun_ads*`), the danger zones (`vg_fun_dangerzones*`), the PPSh and the bundle grenade
(`vg_fun_ppsh*`, `vg_fun_bundle*`).
The game modes are map settings too
(not `vg_fun_*` names, listed separately in `g_vg_funmap_core.c`): the
selector `vg_mode` and every setting of a built-in mode
(`vg_mode_gungame_*`, `vg_mode_zombie_*`, ..., since v0.25.0
`vg_mode_jug_*`, `vg_mode_tdm_*`, Freeze Tag's `vg_mode_ft_*` and Blueprint's
`vg_mode_bp_*`), see [GAME_MODES.md](GAME_MODES.md). Blueprint's
positions (Foundry, build sites, bases) are not map settings: they live
in the layout file `blueprint/<map>.vgbp`, because the `.vgfun` value
rules (under 32 characters of `[A-Za-z0-9.+-]`) fit tuning values, not
coordinates.

**Never allowed** (refused and logged): `vg_fun` itself (a map can never
turn a cup server into a fun server), `vg_fun_mapsettings` (the
operator's switch) and every non-fun cvar (`g_*`, `sv_*`, passwords,
...). Keys are case-insensitive.

### What the server does with them

- **Only in fun mode** (`vg_fun 1`). On cup servers (`vg_fun 0`) map
  settings are ignored completely; the log says so.
- **Temporary, for this map only.** The map's values are overrides
  that the game reads instead of the cvars; the operator's own
  (archived) cvars are **never written**, nothing lands in
  `etconfig_server.cfg`. On the next map (or `map_restart`) the table is
  rebuilt from that map's keys, so nothing has to be restored.
- **The operator decides.** `vg_fun_mapsettings 0` ignores all map
  settings (takes effect on the next frame, no restart). And if the
  operator changes one of the overridden cvars during the map
  (`rcon vg_fun_weaponwar panzer`), his value wins for the rest of that
  map; the other map settings stay.
- **Logged.** At map start one line in the console and the game log:

  ```
  VG_FunMap: map oasis settings applied for this map: vg_fun_weaponwar=sniper vg_fun_gravity=400 (from worldspawn + maps/oasis.vgfun)
  VG_FunMap: map oasis suggests vg_fun_weaponwar=sniper (from maps/oasis.vgfun) - ignored: cup mode (vg_fun 0)
  VG_FunMap: maps/oasis.vgfun line 5: "vg_fun" ignored: not a map-settable fun setting
  VG_FunMap: vg_fun_gravity changed by the operator ("900"), map setting "400" no longer applies on this map
  ```

- **Visible to players** in the join line, `/vg_funinfo` and
  `vg_status` (see [Information for players and admins](#information-for-players-and-admins)).
- **Client prediction** works as for operator values: the map values
  are part of `CS_VG_FUN` and `ps.gravity` like any other.

| Cvar | Default | Description |
|---|---|---|
| `vg_fun_mapsettings` | 1 | 1 = apply map settings in fun mode, 0 = ignore them. `CVAR_ARCHIVE`, not latched. No effect with `vg_fun 0`. |

### Why there is no mapscript command

A `.script` action such as `vg_fun weaponwar sniper` was considered and
left out on purpose: ETLegacy's script parser stops loading the map
with an "unknown action" error for any action it does not know, so a
map using it would no longer start on stock ETLegacy or any other mod.
Worldspawn keys and the sidecar file are silently ignored there, which
is what a map shipped to every server needs.

### Testing your map

Run a local server with `vg_fun 1`, load the map and look for the
`VG_FunMap:` line in the console, or type `/vg_funinfo` in the client.
Tip: the stock ETLegacy entity override `maps/<mapname>.ent` (a copy of
the map's entity lump next to the .bsp) lets you try worldspawn keys
without recompiling; `tests/funmap/smoke.sh` uses exactly that.

