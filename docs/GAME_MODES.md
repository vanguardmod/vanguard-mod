# Game modes (v0.18.0)

A **game mode** replaces how a map is won: Hide 'n Seek is the first
one (`hns`), Gun Game the second (`gungame`), Zombie the third
(`zombie`, infection), Trickjump the fourth (`trickjump`, timed jump
courses, since v0.21.0), Last Man Standing the fifth (`lms`), 1v1
Duel the sixth (`duel`, both since v0.21.0) and One in the Chamber the
seventh (`oitc`, since v0.22.0); since v0.25.0 Juggernaut is the
eighth (`juggernaut`), Freeze Tag the ninth
(`freezetag`, team rounds in which killed players freeze and team mates
thaw them) and Blueprint the tenth (`blueprint`, a race to build a
structure from salvage that only the contested Foundry produces). The
next release adds Team Deathmatch (`tdm`) and Deathmatch (`dm`). Modes
written in Lua (since v0.21.0)
are further modes of the same framework
(owner decision 2026-12-07: "Fun-modes as plugins — Gun Game, LMS,
Zombie, Trickjump, plus custom modes via Lua API"). Fun features
(`vg_fun_*`: double jump, weapon wars, dog tags, ...) are add-ons that
combine with any mode; the mode is the one thing that decides rounds
and the winner.

Exactly one mode (or none = the normal objective game) runs at a time.
Modes are **fun-mode only**: on a cup server (`vg_fun 0`) no mode ever
runs, whatever the cvars or the map say.

Contents:

- [Choosing a mode](#choosing-a-mode)
- [Which mode runs (precedence)](#which-mode-runs-precedence)
- [Old switches (Hide 'n Seek)](#old-switches-hide-n-seek)
- [Voting](#voting)
- [What players see](#what-players-see)
- [games.log](#gameslog)
- [Gun Game](#gun-game)
- [Zombie](#zombie)
- [Trickjump](#trickjump)
- [Last Man Standing](#last-man-standing)
- [1v1 Duel](#1v1-duel)
- [One in the Chamber](#one-in-the-chamber)
- [Team Deathmatch](#team-deathmatch)
- [Deathmatch](#deathmatch)
- [Juggernaut](#juggernaut)
- [Freeze Tag](#freeze-tag)
- [Blueprint](#blueprint)
- [Writing a new mode](#writing-a-new-mode)
- [Files](#files)

## Choosing a mode

| Way | Example | Notes |
|---|---|---|
| Server cvar | `set vg_mode hns` | Archived. `""` = not chosen (old switches decide), `none` / `off` / `0` / `normal` = the normal game. |
| Map setting | `vg_mode hns` in `maps/<map>.vgfun` or the worldspawn | For this map only; beats the server cvar (like every map setting, see `VG_FUN_MODE.md` "For mappers"). |
| Admin | `!mode hns`, `!mode none`, `!mode restart` | Permission `mode` (letter `g`, part of `*`). See `ADMIN.md`. |
| Vote | `/callvote mode hns`, `/callvote mode gungame`, `/callvote mode zombie`, `/callvote mode trickjump`, `/callvote mode lms`, `/callvote mode duel`, `/callvote mode oitc`, `/callvote mode juggernaut`, `/callvote mode freezetag`, `/callvote mode blueprint`, `/callvote mode tdm`, `/callvote mode none`, or ESC → VOTE → MISC → GAME MODE | `vg_vote_allow_mode` (default 1), `vg_vote_modes` (default `""` = every mode). |
| Old switch | `set vg_fun_hns 1`, `!hns on`, `!insanity hns 1` | Unchanged since v0.16.0, see below. |

Mode names are lower case `[a-z0-9-]`, at most 23 characters (so they
are legal map values and safe in log lines). An unknown name plays the
normal game and logs one warning
(`VG_Mode: unknown mode "x" (known: hns gungame zombie trickjump lms duel oitc juggernaut freezetag blueprint tdm none), playing the normal game`;
the list is built from the mode registry, so it always names the modes
of the running build).

Cvars:

| Cvar | Default | Meaning |
|---|---|---|
| `vg_mode` | `""` | The selected mode; `""` lets the old switches decide, `none` forces the normal game. |
| `vg_vote_allow_mode` | `1` | `0` refuses `callvote mode` (referees may still). |
| `vg_vote_modes` | `""` | Modes a vote may pick, separated by blanks or commas; `""` or `*` = all. `none` can always be voted. |
| `cg_vgModeHud` (client) | `1` | `0` hides the shared mode HUD line and the intermission result bar (a mode's own HUD such as Hide 'n Seek's countdown stays). |

A switch takes effect at once (within 250 ms): the old mode ends its
round and restores what it changed (Hide 'n Seek: teams, Omni-bot
settings), the new one starts after its own countdown. Every map start
and `map_restart` begins with a clean state of every mode; the
selection is re-read and logged.

## Which mode runs (precedence)

Decided in `src/game/bg_vg_mode.c` (`vg_Mode_Select`, unit test
`tests/modes/`):

1. the map's `vg_mode` (worldspawn / `.vgfun`), when set (`none` too);
2. a map's old switch set to 1 (`adlernest_hns.vgfun`: `vg_fun_hns 1`);
3. the server's `vg_mode`, when not `""`;
4. the server's old switches (`vg_fun_hns 1`);
5. otherwise the normal game.

A map that sets an old switch to 0 (`vg_fun_hns 0`) vetoes that mode
for the map, unless the same map names it in `vg_mode`. Map settings
beat the operator like every other fun map setting; the operator can
switch them off with `vg_fun_mapsettings 0`, or drop one for the rest of
the map by changing that cvar by hand (`g_vg_funmap.c`). A mode with the
"no LMS" flag (Hide 'n Seek) never runs under the Last Man Standing
gametype.

## Old switches (Hide 'n Seek)

Everything from v0.16.0 / v0.17.x keeps working unchanged:

- `vg_fun_hns 1` in a server config or a map's `.vgfun` selects `hns`
  (rules 2 and 4 above); every `vg_fun_hns_*` tunable, the hider cam
  (`vg_hidecam`, F5, `vg_fun_hns_hidecam*`), the visibility meter
  (`cg_vgHideMeter`), the Omni-bot waypoints and the `VG_HnS:` log
  lines are those of the mode `hns`.
- `!hns on|off|restart` and `!insanity hns 1|0` switch `vg_fun_hns` as
  before **and** keep `vg_mode` in line: "on" also selects `hns` when
  `vg_mode` named another mode or `none`; "off" also clears a
  `vg_mode hns`, so it really ends the mode. They keep the `insanity`
  permission.
- `vg_mode hns` alone (with `vg_fun_hns 0`) is the same as
  `vg_fun_hns 1`; the FUN panel's Hide 'n Seek frame and `!insanity`
  show the mode as on.

## Voting

`/callvote mode <name|none>` (also `\ref mode ...` for referees). The
request is refused at once, with a reason in the player's language,
when: the server is a cup server; `vg_vote_allow_mode 0` (not for
referees); the name is unknown; `vg_vote_modes` does not list it (not
for referees); the gametype is LMS and the mode refuses LMS; the mode
already runs. A passed vote sets `vg_mode` (or, for `none`, `vg_mode ""`
plus every old switch 0), prints "Game mode: Hide 'n Seek" and logs
`VG_Mode: vote passed mode=hns`. If a map setting keeps another mode,
the vote applies from the next map and the players are told so.

The vote menu has the entry: **ESC → VOTE → MISC → GAME MODE** shows one
button per mode (NORMAL GAME = `none`, HIDE 'N SEEK = `hns`, GUN GAME =
`gungame`, ZOMBIE = `zombie`, TRICKJUMP, LAST MAN STANDING, 1V1 DUEL,
and since v0.22.0 ONE IN THE CHAMBER = `oitc`, which fills the eighth
and last cell of the two grid rows; since v0.25.0 a third row with
JUGGERNAUT = `juggernaut`, FREEZE TAG = `freezetag`, BLUEPRINT =
`blueprint` and TEAM DEATHMATCH = `tdm`) that runs
`callvote mode <name>` (`ref mode <name>` on the referee page). The
buttons are greyed when the server refuses mode votes: the vote flag
`CV_SVF_MODE` (`etmain/ui/menudef.h`) is set by `G_voteFlags` for
`vg_vote_allow_mode 0` and on cup servers. A new mode is one more row
of `MODES` in the vote page (see `docs/INGAME_MENU.md`); three grid rows
fit 12 buttons (NORMAL GAME included) and are full now. Blueprint's vote is also refused on a map without a
Blueprint layout (the mode's `voteCheck` hook, see [Blueprint](#blueprint));
the button cannot know that in advance and stays live.

Gun Game is the third button of that row (German label "GUN GAME" as
well; the menu files are generated, so the button is one `MODES` row of
the page generator). The admin panel (ESC → ADMIN → FUN) has its own
GAME MODE row since the menu redesign (stage 3): one button per mode
(`!mode <name>`, permission `mode`), see `docs/ADMIN.md`; on the dev
line it holds all eight built-in modes besides Hide 'n Seek (which stays
the `!insanity hns` toggle) plus NORMAL GAME in its first row, which is
full; BLUEPRINT and TEAM DEATHMATCH open a second row.

## What players see

- **Mode HUD**: modes without their own HUD get a line at the top
  (`GUNGAME  round 3 of 10  Axis 2 : 1 Allies  1:23`), "waiting for
  players" / "round N starts in S" between rounds and the **round
  winner banner** ("THE AXIS WIN THE ROUND", round wins, "next round in
  N"). Hide 'n Seek keeps its own countdown, blindfold and banner; its
  banner is now drawn by the same shared code (same look as before).
- **Map result**: at the intermission a slim bar between the stock
  "<TEAM> WIN!" flags and the team lists shows the mode and the round wins
  ("Hide 'n Seek: the Axis win the map  3 : 2"; on a tie "round wins
  tied", because the mode then leaves the map's own winner in place and
  the stock debriefing may still name a team), and every player gets
  the same line in the console. Only when the mode played at least one
  round.
- All texts are English and German (`assets/locale/de.po`).

## Map time (v0.22.0)

Owner wish (2026-12-08): with Hide 'n Seek on, the map's normal time
(e.g. 30 minutes on oasis) must not apply - "unlimited, because the
rounds are decided by Hide 'n Seek". Every built-in mode has a map-time
setting:

| Mode | Cvar | Default | Round limit that ends the map |
|---|---|---|---|
| Hide 'n Seek | `vg_fun_hns_maptime` | `0` | `vg_fun_hns_maxrounds` (default 8 since v0.22.0, was 0) |
| Gun Game | `vg_mode_gungame_maptime` | `-1` | `vg_mode_gungame_rounds` |
| Zombie | `vg_mode_zombie_maptime` | `-1` | `vg_mode_zombie_rounds` |
| Last Man Standing | `vg_mode_lms_maptime` | `-1` | `vg_mode_lms_rounds` |
| 1v1 Duel | `vg_mode_duel_maptime` | `-1` | `vg_mode_duel_matches` |
| One in the Chamber | `vg_mode_oitc_maptime` | `-1` | `vg_mode_oitc_rounds` |
| Juggernaut (dev) | `vg_mode_jug_maptime` | `-1` | `vg_mode_jug_winscore` (a score, not rounds) |
| Freeze Tag (dev) | `vg_mode_ft_maptime` | `-1` | `vg_mode_ft_rounds`; `vg_mode_ft_wins` ends it earlier |
| Blueprint (dev) | `vg_mode_bp_maptime` | `0` | `vg_mode_bp_rounds` (races, default 1); `vg_mode_bp_wins` ends it earlier |
| Team Deathmatch | `vg_mode_tdm_maptime` | `-1` | `vg_mode_tdm_score` (a score, not rounds); `vg_mode_tdm_type 3` always plays without a clock |
| Deathmatch | `vg_mode_dm_maptime` | `-1` | `vg_mode_dm_score` (kills, not rounds) |
| Trickjump | `vg_mode_trickjump_maptime` | `-1` | none (no rounds) |

Values (range -1..1440, map-settable like every mode setting):

- `-1` - keep the map's own timelimit (the behaviour before v0.22.0;
  the default of every mode except Hide 'n Seek and Blueprint, so
  nothing changes unless an admin opts in; Blueprint's race has its own
  20-minute clock and one race ends the map).
- `0` - no map clock while the mode runs: the map ends when the mode's
  round limit is reached. **Safety:** 0 together with a round limit of 0
  (or Trickjump, which has no rounds) would never end the map; the
  server then keeps the map's timelimit, writes
  `VG_Mode: maptime 0 needs a round limit, mode=<name> has none - using the map's timelimit`
  to the log and the console and tells connected admins (permission
  `mode`) and referees once.
- `N` - the map ends N minutes after the mode started: the map start, or
  the moment `!mode`, a vote, `!hns on` or the cvar switched it on
  mid-map.

**Switching mid-map.** When a mode that had taken the clock (0 or N)
ends - `!mode none`, `!hns off`, `/callvote mode none`, the cvar, a
changed setting - the map clock **restarts from that moment with the
map's full timelimit**: the players were playing the mode, not the map,
so they get the whole map time for the objective game (decided rule;
"restore the remaining time" could end the map at once after a long
mode session). A direct switch to another mode (Hide 'n Seek → Zombie)
applies the new mode's setting, its N counted from the switch; with -1
the map clock restarts as above. A mode with -1 never touches the
clock. `map_restart`, the end of the warmup (which restarts the map)
and a new map start clean.

**How.** The `timelimit` cvar is never written. The framework computes
the effective limit (ms since the level start) every frame
(`vg_Mode_ClockFrame` in `g_vg_mode.c`, rules in `bg_vg_mode.c`,
pinned by `tests/modes`), and the exit check (`CheckExitRules`), the
vote timing, the max-lives scaling and Omni-bot's time left read it
through `vg_Mode_MapTimelimit()`. A crash, a map change or a server
restart therefore leaves nothing behind, and map scripts
(`wm_set_round_timelimit`), Stopwatch and votes keep writing the cvar
as before: a `timelimit` changed while the clock is off counts once the
clock is given back. Server browsers keep showing the map's timelimit.
Stopwatch and the stock Last Man Standing gametype ignore the setting
(their timelimit is the round clock). Lua modes have no setting (they
keep the map's timelimit).

**What players see.** cgame gets the effective limit in `CS_VG_FUN`
key `vgt` (ms since the level start, `0` = no clock; absent = the
serverinfo timelimit) and uses it as its timelimit, so every clock
follows: with the clock off the HUD clock and the ESC menu count the
time played, the scoreboard's MISSION TIME shows the time played
without "/ total" (`--:--` in the warmup), no "5 minutes left"
warnings; with N or a restarted clock they count down to the real end.

**Log.** One line per change of the effective clock:

```
VG_Mode: mapclock mode=hns maptime=0 limit=off
VG_Mode: mapclock mode=none maptime=-1 limit=4500s
VG_Mode: mapclock mode=zombie maptime=10 limit=1320s
```

`limit` = `map` (the cvar applies), `off` (no clock) or seconds since
the level start.

## games.log

The framework adds two kinds of lines; every existing line (`VG_Match`,
`VG_Player`, `VG_HnS`) is unchanged.

```
VG_Mode: select mode=hns prev=none source=map-legacy
VG_Mode: vote passed mode=none
VG_Mode: mode=hns rounds=6 axiswins=4 allieswins=2 winner=axis found=17 survived=5
```

- `select` — every change of the selection (`source` = `cvar`, `map`,
  `map-legacy`, `legacy`, or `none`).
- The stats line — written once at the start of the intermission, next
  to `VG_Match`, only when a mode is selected:
  `mode`, `rounds` (rounds started), `axiswins` / `allieswins` (round
  wins), `winner` (`axis|allies|draw|player|none`, `none` when no round
  was played), then the mode's own `key=value` fields (Hide 'n Seek:
  `found` hiders found and `survived` hiders who survived a round on
  this map).

`winner` is the round-wins result of the mode. `VG_Match` keeps
reporting the map winner as ETLegacy decided it (Hide 'n Seek sets it
from the round wins, but on a tie leaves the map's own winner), so on a
tie the two lines may differ (`winner=draw` vs `winner=allies`).

Why a new line instead of a field on `VG_Match`: the stats shipper
matches `VG_Match: winner=...` with an anchored pattern, so an extra
field would make every shipper released so far drop the winner. Readers
that do not know `VG_Mode` ignore it.

## Gun Game

`vg_mode gungame` (or `!mode gungame`, `/callvote mode gungame`, or
`vg_mode gungame` in a map's `.vgfun`). Fun servers only, not under the
Last Man Standing gametype. Our own rules (clean-room).

**The race.** Every player walks a weapon ladder. He holds only the
weapon of his step plus the knife (on the knife step only the knife).
Each enemy kill with the step weapon counts; after
`vg_mode_gungame_killsperstep` kills he gets the next weapon at once,
without a respawn. The last step always needs one kill. The first player
who finishes the last step (the knife in the default ladder) wins the
round. Teams stay as in normal ET (Axis against Allies); only kills of
enemies count, so Omni-bots and every stock team rule keep working.

**Rules in detail**

- A kill counts when the means of death belongs to the step weapon
  (either team's variant, the scope or the set MG included). Kills with a
  mounted MG, a tank, map artillery, a shove or falling damage do not.
- **Knife steal** (`_knifesteal 1`): a knife kill (stab, backstab,
  thrown knife) moves the killer up one whole step and the victim down
  one step (never below step 1). On the last step a knife kill only
  steals: the last step must be won with its own weapon (in the default
  ladder that is the knife, so there it is simply the win).
- **Demotion** (`_suicidedemote 1`): a suicide (`/kill`, own explosive,
  a fall, the world) or a teamkill costs one step (the killer's for a
  teamkill). On step 1 only the kills on that step are lost. A team
  switch is no suicide.
- **Loadout:** no grenades, pistol, binoculars or class items unless
  `_classtools 1`. Weapons on the ground cannot be picked up, and any
  other weapon a player gets (another fun feature, `/give`) is taken
  away again within a frame. A step change swaps the weapons at once.
- **Ammo:** `_refill 1` gives a full load (clip plus full reserve) at
  each spawn and step-up; `0` the stock starting ammo of the class that
  normally carries the weapon. `_ammoregen N` refills an empty step
  weapon (also thrown-away grenades) after N seconds.
- `_freecharge 1`: the panzer / bazooka and the rifle grenades ignore
  the class charge bar (else a panzer step allows one shot per ~20 s).
- **Spawn protection** `_spawnprotect N` replaces the stock 3 s spawn
  invulnerability with N seconds (0 = none); it ends when the player
  fires.
- **Respawn** `_respawn N`: a dead player is back after N seconds (no
  waves, nobody can revive him without class tools); `-1` keeps the
  stock reinforcement waves.
- New players start on step 1; a team switch keeps the step; a
  disconnect forgets it.
- **Rounds:** `_preptime` s countdown (everybody respawns on step 1, no
  damage between players), the race, then the winner banner for
  `_endtime` s. `_rounds 1` (default): the first finished ladder ends
  the map; `N`: the map ends after N rounds; `0`: rounds until the
  timelimit. `_minplayers` players on Axis / Allies (bots count) are
  needed to start.
- **Timelimit** during a race: the leader (highest step, then most kills
  on it) wins the round; a tie at the top is a draw.
- `_teamwin 1` (default): the winner's team gets the round win, and the
  round wins decide the map (the stock debriefing names that team; on a
  tie the map's own winner stays). `_teamwin 0`: player scoring, no team
  round wins (`VG_Mode ... winner=player`, the intermission bar names the
  player).
- Objectives cannot end the map while Gun Game runs.

**Ladder** (`vg_mode_gungame_ladder`, 1..32 words separated by blanks,
commas or `+`; a map's `.vgfun` must use `+`, at most 31 characters,
e.g. `vg_mode_gungame_ladder mp40+thompson+knife`). Unknown words are
skipped with one `VG_GunGame: ladder unknown weapon(s) ...` warning; a
ladder without one known word plays the default. Default (16 steps):
`thompson mp40 sten fg42 garand k43 carbine kar98 mg panzer flamer
riflenade akimbo pistol grenade knife`.

| Word | Weapon |
|---|---|
| `pistol`, `akimbo`, `smg`, `rifle`, `sniper`, `mg`, `panzer`, `riflenade`, `grenade` | team words: Axis / Allies each get their own (Luger / Colt, Akimbo Lugers / Colts, MP40 / Thompson, Kar98 / M1 Garand, K43 / Garand sniper, MG42 / Browning, Panzerfaust / Bazooka, GPG40 / M7, stick grenade / pineapple) |
| `knife`, `luger`, `colt`, `akimbo-luger`, `akimbo-colt`, `mp40`, `thompson`, `sten`, `mp34`, `fg42`, `kar98`, `carbine`, `k43`, `garand`, `mg42`, `browning`, `panzerfaust`, `bazooka`, `flamer`, `gpg40`, `m7` | that exact weapon for both teams |
| aliases | `flamethrower`, `akimbos`, `grenades`, `nade`, `rifle-grenade`, `kabar` |

ETLegacy's ids: `carbine` is the Allied engineer rifle ("M1 Garand"),
`garand` the scoped covert-ops rifle ("Garand sniper"). `kar98` and
`carbine` come without rifle grenades (`riflenade` is a step of its own),
`k43`, `garand` and `fg42` with their scope, `mg` with its set mode.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_gungame.c`):

| Cvar | Default | Range |
|---|---|---|
| `vg_mode_gungame_ladder` | see above | 1..32 words |
| `vg_mode_gungame_killsperstep` | `1` | 1..10 |
| `vg_mode_gungame_knifesteal` | `1` | 0/1 |
| `vg_mode_gungame_suicidedemote` | `1` | 0/1 |
| `vg_mode_gungame_spawnprotect` | `2` | 0..10 s |
| `vg_mode_gungame_refill` | `1` | 0/1 |
| `vg_mode_gungame_ammoregen` | `3` | 0..60 s |
| `vg_mode_gungame_freecharge` | `1` | 0/1 |
| `vg_mode_gungame_classtools` | `0` | 0/1 |
| `vg_mode_gungame_teamwin` | `1` | 0/1 |
| `vg_mode_gungame_rounds` | `1` | 0..100 |
| `vg_mode_gungame_respawn` | `2` | -1..30 s |
| `vg_mode_gungame_preptime` | `5` | 0..60 s |
| `vg_mode_gungame_endtime` | `6` | 3..60 s |
| `vg_mode_gungame_minplayers` | `2` | 1..64 |
| `vg_mode_gungame_maptime` | `-1` | -1..1440 (v0.22.0, see [Map time](#map-time-v0220)) |

**What players see** (English and German): the shared mode line, and
under it `Step 5/16  FG42  next: Garand sniper     Leader: <name> 12/16`
(the followed player's step for spectators; `cg_vgModeHud 0` hides
both). Messages for a step-up, a steal, a demotion, a centre print for
everybody when someone reaches the last step, the round banner
"<NAME> WINS THE ROUND" ("map ends in N" after the last round) and the
intermission bar "Gun Game: the Allies win the map 0 : 1 (<name>)".

**games.log**

```
VG_GunGame: ladder steps=16 ladder=thompson,mp40,...,knife
VG_GunGame: ladder unknown weapon(s) "bfg" ignored (see docs/GAME_MODES.md for the names)
VG_GunGame: begin steps=16
VG_GunGame: round=1 start players=8 steps=16
VG_GunGame: round=1 step client=3 from=4 to=5 weapon=fg42 why=kill|steal|stolen|suicide|teamkill|finish
VG_GunGame: round=1 laststep client=3
VG_GunGame: round=1 end winner=3 team=axis reason=ladder|time|abort duration=245 axiswins=1 allieswins=0
VG_GunGame: rounds=1 reached, map ends
VG_Mode: mode=gungame rounds=1 axiswins=1 allieswins=0 winner=axis winnerclient=3 steps=16 steals=4 demotions=2
```

`from` / `to` are 1-based steps, `weapon` the ladder word of the new
step. `winner=-1` = draw or cancelled round. With `_teamwin 0` the
`VG_Mode` line has `axiswins=0 allieswins=0 winner=player`.

**Bots:** Omni-Bot plays Gun Game: bots get the step weapon through the
normal "weapon added / removed" events and fight with what they hold,
knife included (backstabs too). See the rig notes in the PR for how fast
a ladder goes with bots only. Omni-Bot's weapon scripts give the
flamethrower, the grenades and the mortar no default (idle)
desirability, the knife 0.01: without an enemy in reach such a bot
would carry the knife. The Omni-bot interface therefore replaces a
knife request by the step weapon while it has fuel or ammo
(`vg_GG_BotWeapon`; since v0.22.0 the rule is the framework's
`vg_Mode_BotWeapon` in `bg_vg_mode.c`, called through the mode hook
`botWeapon` from `vg_Mode_BotCmdWeapon`, so One in the Chamber shares
it); with an empty step weapon
the knife stays until the `_ammoregen` refill, and a knife request with
attack pressed (a knife fight, e.g. the grenade ties with the knife at
melee range) is honoured for 1.5 s (that memory lives in the framework
since v0.22.0), so a bot never throws a grenade at
its own feet because of the swap. The flamethrower's fuel
sits in the reserve (`ps.ammo`) until its first auto-reload, so "has
fuel" counts reserve plus clip.

**Code:** rules `src/game/bg_vg_gungame.{c,h}` (unit test
`tests/gungame/`), glue `src/game/g_vg_mode_gungame.c`, HUD line
`src/cgame/cg_vg_gungame.c`.

## Zombie

`vg_mode zombie` (or `!mode zombie`, `/callvote mode zombie`, or
`vg_mode zombie` in a map's `.vgfun`). Fun servers only, not under the
Last Man Standing gametype. Our own rules (clean-room; the team move on
death is the one of Hide 'n Seek's infection option).

**The round.** Everybody starts a round as a **human** on the human
team. During the countdown (`_preptime`, default 10 s) nobody can hurt
another player: spread out. Then **patient zero** is picked: the larger
of `_first` (default 1) and `_firstpct` percent (default 10) of the
players, never everybody. The pick rotates: whoever was patient zero
least often on this map goes first (bots and humans alike). Patient
zero moves to the **zombie team** (`_team`, 1 = Axis by default, 2 =
Allies) and spawns at once at that team's spawn.

- **Zombies** hold only the knife ("claws"; the class knife, Ka-Bar for
  the Allies). Anything else they get (another fun feature, `/give`)
  is taken away within a frame, and they cannot pick weapons up. They
  have `_health` health (default 250, also their max health, so medic
  regeneration, health packs and the HUD bar use it), run at `_speed`
  percent (125) and jump `_jump` percent (130) as high as a human. A
  zombie knife hit on a human deals at least `_damage` (35; the stock
  stab is 10, a backstab keeps its stock damage when higher). A dead
  zombie rises again after `_respawn` seconds (3) at the zombie spawn.
- **Humans** keep the class loadout (`_humanweapon class`, a running
  weapon war included) or a weapon-war loadout word (`smg`, `pistol`,
  `rifle`, ... the words of `vg_fun_hns_seeker_weapon`; class tools
  stay, so medics revive). Humans **never respawn**: a human who goes
  down (any death: a zombie, a fall, his own grenade) and is not revived
  by a medic within `_infectdelay` seconds (2) - or taps out, or is
  gibbed - **turns into a zombie** (moved to the zombie team, rises after
  `_respawn` seconds). The zombie whose hit downed him gets the
  infection.
- **Last human:** when one human is left (in a round that began with
  at least two), everybody gets a centre print "<name> is the LAST
  HUMAN!" and the HUD names him.
- **Round end:** no human left = **the zombies win** the round; the round
  clock (`_roundtime`, 180 s) runs out with a human alive = **the humans
  win**. When every zombie leaves during a round, a living human becomes
  the new patient zero. Too few players (`_minplayers`, 2; bots count)
  cancels the round. The map's own timelimit during a round counts as
  the humans holding out.
- **Teams:** during a round a joiner comes in as a zombie (a fresh human
  would dodge the infection), zombies cannot switch to the humans, a
  human may join the zombies himself. During the countdown everybody is
  human. A class change on the own team always works.
- **Rounds:** `_rounds` per map (5; 0 = until the timelimit), the
  winner banner shows for `_endtime` s (6). The round wins go to the
  zombie team or the human team and decide the map (the stock
  debriefing names that team; on a tie the map's own winner stays).
- **XP** (battle sense): `_xp_survive` (15) for every human alive when
  the humans win, `_xp_infect` (5) per infection for the zombie,
  `_xp_zombiewin` (3) for every zombie when the zombies win. The stock
  kill XP is unchanged.
- **Look:** zombies are drawn with a pale green tint (`_tint 1`; the
  uniform stays readable). Stock assets only: a multiplied second pass
  with the renderer's built-in white image
  (`etmain/scripts/vanguard_zombie.shader`).
- Objectives cannot end the map while Zombie runs. When the mode ends
  (another mode, `!mode none`), everybody goes back to the team he had
  before it began and gets a normal spawn.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_zombie.c`):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_zombie_first` | `1` | 1..16 | patient zeros per round, at least |
| `vg_mode_zombie_firstpct` | `10` | 0..90 | ... or this percent of the players when more (0 = off) |
| `vg_mode_zombie_team` | `1` | 1..2 | zombie team: 1 Axis, 2 Allies |
| `vg_mode_zombie_health` | `250` | 50..999 | zombie health and max health |
| `vg_mode_zombie_speed` | `125` | 50..250 | zombie run speed, percent |
| `vg_mode_zombie_jump` | `130` | 50..300 | zombie jump height, percent of the stock jump velocity |
| `vg_mode_zombie_damage` | `35` | 0..200 | least damage of a zombie knife hit on a human (0 = stock knife) |
| `vg_mode_zombie_respawn` | `3` | 0..30 s | zombie respawn delay |
| `vg_mode_zombie_infectdelay` | `2` | 0..10 s | time a medic has to revive a downed human |
| `vg_mode_zombie_roundtime` | `180` | 30..1800 s | round length; the humans win at the end |
| `vg_mode_zombie_rounds` | `5` | 0..100 | rounds per map, 0 = until the timelimit |
| `vg_mode_zombie_preptime` | `10` | 3..60 s | countdown before patient zero |
| `vg_mode_zombie_endtime` | `6` | 3..60 s | winner banner |
| `vg_mode_zombie_minplayers` | `2` | 2..64 | players on Axis / Allies needed (bots count) |
| `vg_mode_zombie_tint` | `1` | 0/1 | green tint on zombies |
| `vg_mode_zombie_xp_survive` | `15` | 0..100 | XP per surviving human when the humans win |
| `vg_mode_zombie_xp_infect` | `5` | 0..100 | XP per infection |
| `vg_mode_zombie_xp_zombiewin` | `3` | 0..100 | XP per zombie when the zombies win |
| `vg_mode_zombie_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (the round limit ends the map), N minutes ([Map time](#map-time-v0220), v0.22.0) |
| `vg_mode_zombie_humanweapon` | `class` | word | human loadout: `class` or a weapon-war word (`smg`, `pistol`, `rifle`, `sniper`, `mg`, `knife`, ...); a typo means `class` |

**What players see** (English and German): the shared mode line
(`Zombie  round 2 of 5  Axis 1 : 0 Allies  2:31`), under it
`Humans 5 : 3 Zombies     you are HUMAN: survive!` (or "you are a
ZOMBIE: infect them!"; the followed player's role for spectators), in
the countdown "Everybody is human: spread out before patient zero is
picked!", and `LAST HUMAN: <name>` in red. The round banner says "THE
ZOMBIES WIN THE ROUND" or "THE HUMANS SURVIVE" with "N of M survived"
and the round wins (zombies : humans); the intermission bar "Zombie: the
zombies win the map 3 : 2". `cg_vgModeHud 0` hides the lines and the
bar, not the tint.

**games.log**

```
VG_Zombie: begin zteam=axis first=1 firstpct=10 health=250 speed=125 jump=130 damage=35 respawn=3 roundtime=180 rounds=5
VG_Zombie: round=1 first client=3
VG_Zombie: round=1 start zteam=axis humans=7 first=1 roundtime=180
VG_Zombie: round=1 infect victim=5 zombie=3 mod=5 t=34
VG_Zombie: round=1 revived client=6
VG_Zombie: round=1 repick
VG_Zombie: round=1 left client=6 role=human|zombie
VG_Zombie: round=1 lasthuman client=4 t=95
VG_Zombie: round=1 end winner=zombies|humans|none reason=allinfected|time|maptime|abort humans=7 survivors=0 duration=120 axiswins=1 allieswins=0
VG_Zombie: round=1 score client=3 role=zombie first=1 infections=3 alive=0 xp=18
VG_Zombie: round=1 move client=9 team=axis refused
VG_Zombie: rounds=5 reached, map ends
VG_Zombie: stop rounds=5 axiswins=3 allieswins=2
VG_Zombie: bots saved balance=1
VG_Zombie: bots saved balance=1 (taken over from duel)
VG_Zombie: bots saved balance=1 (restored by the previous mode a moment ago)
VG_Zombie: bots restore balance=1
VG_Mode: mode=zombie rounds=5 axiswins=3 allieswins=2 winner=axis zteam=axis infections=23 survivors=4 zombiewins=3 humanwins=2
```

- `bots saved` has a suffix when an admin switched straight from
  another mode that manages Omni-bot (Duel, One in the Chamber, Hide 'n
  Seek, Trickjump; since v0.22.0): the saved Omni-bot value was handed
  over instead of read back (the other mode had switched balancing
  off). Duel and One in the Chamber log the same suffixes; Hide 'n Seek
  and Trickjump add them to their `bots ... saved` lines, and their
  `bots restore` line says `(balance handed over to the next mode)` when
  a mode took the balance out of their state.
- `first` comes before `start` (the start line counts the humans after
  the pick); `zombie=-1` in `infect` = no zombie to credit (a fall, the
  world, a human's own grenade); `mod` is the means of death number;
  `t` / `alive` / `duration` are seconds into the round. In `score`,
  `role` is the team at the round end, `alive` the seconds he lived as a
  human (the whole round for a survivor, 0 for patient zero).
- `end`: `humans` = humans at the start, `survivors` = humans alive at
  the end. `axiswins` / `allieswins` are the round wins so far.
- `VG_Mode`: `zteam` the zombie team, `infections` and `survivors` map
  totals (survivors only of rounds the humans won), `zombiewins` /
  `humanwins` the round wins by side.

**Bots:** Omni-Bot plays Zombie without any extra setup: bot zombies hold
only the knife and run at the humans they see, bot humans shoot the
zombies. The mode switches Omni-Bot's team balancing off while it runs
(`bot balanceteams 0`, the old value comes back when it ends; logged),
because the balancing "team" commands would only be refused. Bots are
picked as patient zero like everybody else.

**Code:** rules `src/game/bg_vg_zombie.{c,h}` (unit test
`tests/zombie/`), glue `src/game/g_vg_mode_zombie.c`, HUD, banner and
tint `src/cgame/cg_vg_zombie.c`, jump prediction in `bg_pmove.c`
(`vg_pm_zombie_jump`), tint shader `etmain/scripts/vanguard_zombie.shader`.
Two framework hooks came with it: `damageScale` (G_Damage) and
`maxHealth` (AddMedicTeamBonus).

## Trickjump

`vg_mode trickjump` (or `!mode trickjump`, `/callvote mode trickjump`,
or `vg_mode trickjump` in a map's `.vgfun`). Since v0.21.0. Fun servers
only, not under the Last Man Standing gametype. Our own rules, code and
file formats (clean-room: no code, data or design document of another
trickjump mod was used).

**The rules.** Nobody can hurt anybody: shots, knives and explosives of
other players do no damage, falls and your own explosives only when
`_falldamage` / `_selfdamage` are 1. Both teams are free, spawning is
instant, there are no objectives and no rounds: the map runs until its
timelimit (an objective can not end it either). Everybody spawns with
the `_loadout` weapons (default: the knife only) and cannot pick up
others. With `_stamina 1` the sprint bar never runs out.
The fun movement options air control and crouch slide
(`vg_fun_aircontrol`, `vg_fun_slide`) are switched off while the mode
runs, whatever the server set: a record must not depend on them, so
every course is run with stock movement (docs/VG_FUN_MODE.md, "Fun
mode: air control and crouch slide"). Aim down sights (`vg_fun_ads`,
v0.25.0) is off for the same reason: it slows the runner
(docs/VG_FUN_MODE.md, "Fun mode: aim down sights").

**The course.** A course is a **start** zone, a **finish** zone and up
to 16 numbered **checkpoints**, all boxes. Leaving the start zone starts
the timer, touching the finish stops it. The time is measured per user
command and the crossing point inside the command is interpolated
(the movement is swept against the zone box), so the frame rate of the
client does not round the time to its frames. With `_cporder 1` the
checkpoints count only in their order, with `_cprequired 1` the finish
counts only when every checkpoint was touched (a missing one is named).
`/load`, `/tjreset`, death, a team change and leaving stop a running
timer. The HUD shows the timer, the speed and, at every checkpoint, the
split with its difference to your personal best and to the server
record (green faster, red slower).

**Zones.** The course of a map is the file `trickjump/<map>.vgtj`,
read from `fs_homepath` first and then from the pk3s (a mapper can ship
one). Plain text, one zone per line, two opposite corners:

```
// VanguardMod Trickjump zones for oasis (vgtj 1)
start -1234 512 -96 -1106 640 32
cp 1 200 300 0 328 428 128
finish 2048 -512 64 2176 -384 192
```

Admins with the permission `mode` (the one `!mode` needs; referees too)
place zones in game while the mode runs; every change writes the file
at once:

| Command | What |
|---|---|
| `/vg_tj_zone start [size]` | a start zone around you: `size` (default `_zonesize`) to each side, from your feet up by `_zoneheight` |
| `/vg_tj_zone finish [size]` | the finish, the same way |
| `/vg_tj_zone cp <n> [size]` | checkpoint `n` (1..16) |
| `/vg_tj_zone mark` then `/vg_tj_zone <zone> box` | a box spanned by the marked spot and where you stand now (for long or odd-shaped zones) |
| `/vg_tj_zone del <zone>` / `del all` | remove a zone / all zones |
| `/vg_tj_zone list` | the zones of this map |
| `/vg_tj_zone reload` | read the file again (after editing it by hand) |

`<zone>` is `start`, `finish` or `cp <n>`. Placing a zone that exists
moves it. The zones are drawn as glowing outlines (green start, red
finish, yellow checkpoints; the stock `railCore` shader, no new asset)
while `_markers` is 1 and the player's `cg_vgTjHud` has bit 8.

**Records.** Best times are kept per **course**: the course hash (8 hex
digits) covers every zone, so a changed course starts a fresh table and
an old table is never compared with a different course. The file is
`trickjump/<map>.<hash>.vgtjr` in `fs_homepath`, written atomically
(temporary file + rename) after every new personal best:

```
// VanguardMod Trickjump records (vgtjr 1)
course 1a2b3c4d
rec 83412 1796745600 2 20133 51208 <guid sha256> ^1Name
```

`rec <ms> <date (Unix seconds)> <number of splits> <splits ms...> <player id> <name>`.
The player id is the same as the admin system's (`sha256` of the
`cl_guid`), so a rename keeps the record; a client without a valid
`cl_guid` gets a time but no entry. With `sv_cheats 1` no time is
stored at all (`/noclip`, `/setviewpos`). At most 512 players per
course. A server record is announced to everybody (`_announce` 1), a
personal best to the player, with `_announce 2` every finish to
everybody. `/tjtop [n]` lists the top `_toplist` (or `n`, at most 50).

**Practice.** `/save [slot]` stores your position and view (slot 1..
`_saveslots`, default 1), `/load [slot]` puts you back with the speed
set to zero, `/tjreset` puts you into the start zone. Both teleports
stop a running timer, so a loaded position never counts towards a time.
`/save` waits `_savecooldown` ms, `/load` and `/tjreset` `_loadcooldown`
ms; `_saveground 1` allows saving only on the ground. A teleport onto a
spot where somebody stands is refused. `/tjreset` is not called
`/reset` because the engine owns `reset` (it resets a cvar and never
reaches the server). The three commands are on Options -> Controls ->
VANGUARDMOD (TRICKJUMP, no default keys).

**Ghosts.** Players pass through each other (`_ghost` 1, after v0.25.8), so
nobody can stand in the way of a run. Somebody inside your own body is not
drawn.

**Jump help** (after v0.25.8, all three on by default, each with its own
switch):

- **Pressed keys** (`cg_vgTjKeys`): W A S D, jump, duck and sprint light up
  while they are held. `2` shows your own keys in every mode.
  `cg_vgTjKeysX` / `cg_vgTjKeysY` move the block.
- **Strafe bar** (`cg_vgTjStrafe`), in the air: the white mark is where you
  look. Inside the green range you gain speed, at the gold mark the most.
  It is calculated from the game's own air movement for the keys you hold,
  and it knows that a held jump key costs speed.
- **Jump speeds** (`cg_vgTjJumps`): the speed at each of the last eight
  jumps, green = faster than the one before, red = slower. The speed line
  also shows the highest speed. `/load`, `/tjreset` and a new run start
  the list again.

*Deutsch:* Spieler laufen durcheinander hindurch. Neu auf dem Bildschirm:
gedrückte Tasten, ein Balken, der zeigt, wohin man in der Luft schauen
muss (weiß = dein Blick, grün = schneller, gold = am schnellsten), und das
Tempo der letzten Sprünge.

**Spectating.** Spectators following a player see his timer, speed, splits
and the jump help with his keys (also in demos). His keys are sent only in
this mode and only to those who follow him.

**Not in this version:** rocket and grenade jumps are possible with a
loadout word that carries the weapon (`class`, or a war word such as
`panzer`): with `_selfdamage 0` the knockback stays and the damage goes;
there is no extra tuning for them. The physics are the stock ETLegacy
ones (no forced `pmove_fixed`).

**Cvars** (also map-settable in `.vgfun`):

| Cvar | Default | Range | What |
|---|---|---|---|
| `vg_mode_trickjump_falldamage` | `0` | 0/1 | falls hurt |
| `vg_mode_trickjump_selfdamage` | `0` | 0/1 | your own explosives hurt you (the knockback stays either way) |
| `vg_mode_trickjump_saveslots` | `3` | 0..10 | `/save` slots per player, 0 = `/save` and `/load` off |
| `vg_mode_trickjump_savecooldown` | `1000` | 0..60000 ms | wait between two `/save` |
| `vg_mode_trickjump_loadcooldown` | `500` | 0..60000 ms | wait between two `/load` / `/tjreset` |
| `vg_mode_trickjump_saveground` | `0` | 0/1 | `/save` only on the ground |
| `vg_mode_trickjump_cporder` | `1` | 0/1 | checkpoints count only in their order |
| `vg_mode_trickjump_cprequired` | `1` | 0/1 | the finish needs every checkpoint |
| `vg_mode_trickjump_markers` | `1` | 0/1 | draw the zone outlines |
| `vg_mode_trickjump_stamina` | `1` | 0/1 | unlimited sprint |
| `vg_mode_trickjump_bots` | `0` | 0/1 | keep Omni-bots (0 = kick them while the mode runs) |
| `vg_mode_trickjump_zonesize` | `64` | 8..2048 | half width of a zone placed around you |
| `vg_mode_trickjump_zoneheight` | `128` | 16..4096 | height of a placed zone |
| `vg_mode_trickjump_toplist` | `10` | 1..50 | lines of `/tjtop` |
| `vg_mode_trickjump_announce` | `1` | 0..2 | 0 records only to the player, 1 records to everybody, 2 every finish to everybody |
| `vg_mode_trickjump_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, N minutes for the jump session; 0 falls back to the timelimit (no rounds could end the map) ([Map time](#map-time-v0220), v0.22.0) |
| `vg_mode_trickjump_ghost` | `1` | 0/1 | players pass through each other (after v0.25.8) |
| `vg_mode_trickjump_loadout` | `knife` | word | weapons: `class` (the class loadout) or a weapon-war word (`knife`, `pistol`, `smg`, `rifle`, `panzer`, ...); a typo means `knife` |

Player side: `cg_vgTjHud` (archived, default `15`): bit 1 the timer, 2
the speed meter (UPS, horizontal units per second), 4 splits, results
and the record line, 8 the zone outlines. Jump help: `cg_vgTjKeys`
(0 off, 1 in this mode, 2 always), `cg_vgTjKeysX` (`95`, from the middle
of the screen), `cg_vgTjKeysY` (`330`, from the top), `cg_vgTjStrafe`
(`1`), `cg_vgTjJumps` (`1`).

**What players see** (English and German): under the crosshair the
timer (grey `0:00.000` and "leave the start zone to start the timer"
in the start zone), the speed in UPS, at a checkpoint `CP 1/3 0:20.133
-0.412 PB +1.020 record` for three seconds, at the finish the time with
FINISH / NEW PERSONAL BEST / NEW SERVER RECORD, and a small line with
the record and your PB. Without a course: "no course on this map yet
(admins: /vg_tj_zone)". The intermission bar names the course record.

**games.log**

```
VG_Trickjump: zones map=oasis file=trickjump/oasis.vgtj zones=3 cps=1 ready=1 course=1a2b3c4d bad=0 records=12
VG_Trickjump: begin map=oasis zones=3 cps=1 ready=1 course=1a2b3c4d records=12
VG_Trickjump: bots off saved minbots=4 maxbots=8 balance=1
VG_Trickjump: zone client=0 set=cp 1 mins=200,300,0 maxs=328,428,128 zones=3
VG_Trickjump: zone client=0 del=all zones=0
VG_Trickjump: run client=3 time=83412 cps=1 pb=1 record=1 rank=1 prevpb=85002 prevrecord=84100 stored=1
VG_Trickjump: record client=3 time=83412 prev=84100
VG_Trickjump: records file trickjump/oasis.1a2b3c4d.vgtjr: foreign=0 bad=1 lines
VG_Trickjump: stop runs=40 finishes=12 pbs=5 records=1
VG_Trickjump: bots restore minbots=4 maxbots=8 balance=1
VG_Mode: mode=trickjump rounds=0 axiswins=0 allieswins=0 winner=none course=1a2b3c4d runs=40 finishes=12 pbs=5 records=1 best=83412 bestclient=3
```

- Times are milliseconds; `-1` = none (`prevpb`, `prevrecord`, `prev`).
- `run`: every finish. `pb` / `record` 1 when it was a new personal best
  / server record, `rank` the place in the table afterwards (0 = not
  stored), `stored` 1 when the time was written to the records file
  (a new personal best; never with `sv_cheats` or without a valid
  `cl_guid`).
- `course`: the course hash; the record file of that course is
  `trickjump/<map>.<course>.vgtjr`.
- In the `VG_Mode` line, `runs` = timers started this map, `best` /
  `bestclient` the best finish of this map (stored or not) and the slot
  of whoever ran it while he is still on the server (-1 otherwise).

**Bots:** Omni-Bot has no idea of a course and would run around in the
way, so the mode keeps the bots off by default (`_bots 0`): while it
runs, `bot minbots -1`, `bot maxbots -1` and `bot kickall`, the old
values come back when it ends (logged; the saved values are also kept
in `vgstate/botstate_trickjump_<port>.txt`, so a server killed while the
mode runs restores them on its next start, as Zombie and Hide 'n Seek
do). `_bots 1` leaves Omni-bot alone. Since v0.22.0 a switch straight
to or from another mode that manages Omni-bot hands the saved values
over (`g_vg_botstate.c`; a mode that keeps the bots gets `minbots` /
`maxbots` back at once), and the restore sends `maxbots` before
`minbots`: Omni-bot refuses a `minbots` above the current `maxbots`
(-1 while the bots are off), so before v0.22.0 `minbots` stayed at -1
after Trickjump or Hide 'n Seek with `vg_fun_hns_bots 0`.

**Code:** rules `src/game/bg_vg_trickjump.{c,h}` (unit test
`tests/trickjump/`), glue `src/game/g_vg_mode_trickjump.c`, HUD and
outlines `src/cgame/cg_vg_trickjump.c`, unlimited sprint prediction in
`bg_pmove.c` (`vg_pm_trickjump_nofatigue`). One framework hook came with
it: `postMove` (ClientThink_real, after Pmove, with the origin and
command time before it), the last member of `vg_mode_def_t`.

## Last Man Standing

`vg_mode lms` (or `!mode lms`, `/callvote mode lms`, or `vg_mode lms`
in a map's `.vgfun`). Fun servers only, since v0.21.0. Our own rules
(clean-room). This is a VanguardMod game mode on top of the normal
objective gametype; it has nothing to do with ETL's stock
"Last Man Standing" gametype (`g_gametype 5`), under which no mode runs.

**The round.** Everybody spawns during the countdown (`_preptime`,
default 8 s); nobody can hurt anybody yet. Then the round runs and
**nobody respawns** unless he still has a life left (`_lives`, default
1 = one life). The last one standing wins the round.

- **Free-for-all** (`_teams 0`, the default): every player for himself.
  The players keep their Axis / Allies team for the spawns and the
  uniforms, but every player is a rival: team mates always hurt each
  other, whatever `g_friendlyFire` says (the cvar is not touched), and
  since v0.22.0 such a kill is a **normal kill**: the obituary says
  "You killed X" (not "You killed teammate"), it counts for score,
  kill XP, kill sprees and the stats, and there is no complaint prompt
  and no teamkill penalty. The last player standing wins the round. When only one team's players are left (a
  **showdown**), the hurry-up starts at once. It was added when bots
  never shot team mates; since the fix in v0.24.0 they do, and the
  showdown stays as a safety net for bots that do not meet.
- **Team variant** (`_teams 1`): the last team with a player standing
  wins. A downed player can be revived by a medic for `_revivetime`
  seconds (10) while a team mate is still on his feet; after that (or a
  tap-out, a gib, or no team mate left standing) he loses the life.
- **Lives:** with `_lives` above 1 a player who loses a life respawns
  after `_respawn` seconds (3) at his team's spawn; the HUD says
  "N lives per round". Without a life left he is **out** and spectates
  from limbo (the stock follow camera) until the next countdown. Who
  joins during a running round plays from the next one.
- **Hurry-up:** after `_hurryup` seconds of the round (90; 0 = off),
  everybody still standing loses `_hurrydamage` health (3) every
  `_hurrytick` seconds (1), **one more every 10 s** of hurry-up (so
  medic regeneration and health packs cannot stall the round). The
  damage comes from the world: nobody gets a kill for it.
- **Round clock:** `_roundtime` (300 s, 0 = none). When it runs out the
  free-for-all round is a draw; in the team variant the team with more
  players left wins (equal = draw). The map's timelimit during a round
  ends it the same way.
- **Loadout:** `_weapon class` (default: the class loadout, a running
  weapon war included) or a weapon-war word (`smg`, `pistol`, `rifle`,
  `sniper`, `mg`, `knife`, ... the words of `vg_fun_hns_seeker_weapon`;
  the class tools stay, so medics still heal and revive). A typo means
  `class`.
- **Teams:** a player in a running round cannot change teams (a class
  change on the own team always works).
- **Rounds:** `_rounds` per map (5; 0 = until the timelimit), the winner
  banner shows for `_endtime` s (6). Too few players (`_minplayers`, 2;
  bots count) waits, or cancels a running round when at most one player
  is left. In the team variant the round wins decide the map (the stock
  debriefing names that team); in free-for-all the intermission bar
  names the player with the most round wins.
- **XP** (battle sense): `_xp_kill` (2) per kill in the round (no XP for
  team kills in the team variant), `_xp_win` (10) for the winner (every
  player of the winning team) and `_xp_survive` (5) on top for every
  winner still standing at the end. The stock kill XP is unchanged.
- Objectives cannot end the map while Last Man Standing runs.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_lms.c`):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_lms_teams` | `0` | 0/1 | 0 free-for-all, 1 team variant |
| `vg_mode_lms_lives` | `1` | 1..10 | lives per round |
| `vg_mode_lms_respawn` | `3` | 0..30 s | respawn delay after a lost life (lives above 1) |
| `vg_mode_lms_revivetime` | `10` | 0..60 s | team variant: time a medic has to revive a downed player (0 = no revive) |
| `vg_mode_lms_roundtime` | `300` | 0..3600 s | round clock, 0 = none |
| `vg_mode_lms_hurryup` | `90` | 0..1800 s | hurry-up after this much of the round, 0 = off (the showdown still starts it) |
| `vg_mode_lms_hurrydamage` | `3` | 1..50 | hurry-up damage per tick at the start (+1 every 10 s) |
| `vg_mode_lms_hurrytick` | `1` | 1..10 s | hurry-up tick |
| `vg_mode_lms_rounds` | `5` | 0..100 | rounds per map, 0 = until the timelimit |
| `vg_mode_lms_preptime` | `8` | 3..60 s | countdown before each round |
| `vg_mode_lms_endtime` | `6` | 3..60 s | winner banner |
| `vg_mode_lms_minplayers` | `2` | 2..64 | players on Axis / Allies needed (bots count) |
| `vg_mode_lms_xp_kill` | `2` | 0..100 | XP per kill |
| `vg_mode_lms_xp_survive` | `5` | 0..100 | XP per winner still standing |
| `vg_mode_lms_xp_win` | `10` | 0..100 | XP per round winner |
| `vg_mode_lms_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (the round limit ends the map), N minutes ([Map time](#map-time-v0220), v0.22.0) |
| `vg_mode_lms_weapon` | `class` | word | loadout: `class` or a weapon-war word |

**What players see** (English and German): the round line
`Last Man Standing  round 2 of 5  5 of 8 left  4:18` (team variant:
`left: Axis 3 : 2 Allies`), below it `HURRY UP: -3 health every 1 s`
in red (or `2 lives per round`), and for a player who is out "You are
out: you spectate until the round ends". The round banner: "<name> IS
THE LAST MAN STANDING", "THE AXIS WIN THE ROUND" / "THE ALLIES WIN THE
ROUND" with the round wins, or "DRAW". The intermission bar: "Last Man
Standing: <name> wins the map". `cg_vgModeHud 0` hides it.

**games.log**

```
VG_LMS: begin teams=0 lives=1 roundtime=300 hurryup=90 hurrydamage=3 hurrytick=1 rounds=5
VG_LMS: round=1 start teams=0 players=8 lives=1 roundtime=300
VG_LMS: round=1 kill killer=3 victim=6 mod=8 t=26
VG_LMS: round=1 life client=5 left=1 why=down|tapout|bledout t=72
VG_LMS: round=1 out client=6 why=down|tapout|bledout t=26
VG_LMS: round=1 revived client=4
VG_LMS: round=1 left client=7
VG_LMS: round=1 showdown left=3 t=63
VG_LMS: round=1 hurryup left=6 t=90
VG_LMS: round=1 end winner=player|axis|allies|draw|none reason=lastman|wiped|time|maptime|abort winnerclient=3 players=8 survivors=1 duration=94 axiswins=0 allieswins=0
VG_LMS: round=1 score client=3 kills=2 alive=94 survived=1 xp=19
VG_LMS: rounds=5 reached, map ends
VG_LMS: stop rounds=5 axiswins=0 allieswins=0 draws=1
VG_Mode: mode=lms rounds=5 axiswins=0 allieswins=0 winner=player teams=0 kills=31 draws=1 hurryrounds=3 winnerclient=3
```

- `t` / `alive` / `duration` are seconds into the round; `mod` the means
  of death number. `life` = a life lost with lives left (`left` = lives
  left), `out` = the last one. `why`: `down` (died), `tapout`, `bledout`
  (team variant: not revived in time).
- `end`: `winnerclient` the free-for-all winner (-1 otherwise),
  `players` at the start, `survivors` still standing.
- `VG_Mode`: `kills` the kills of the map, `draws` drawn rounds,
  `hurryrounds` rounds that reached the hurry-up, `winnerclient` the
  player with the most round wins (free-for-all).

**Bots:** Omni-Bot plays without setup: bots fight as usual, a bot who
is out waits in limbo. In free-for-all bots attack every other player,
their own ET team included (since the fix in v0.24.0; before that
they never shot their own team, which is why the showdown starts the
hurry-up - it stays as a safety net). No revive goal is given to bots
in free-for-all.

**Code:** rules `src/game/bg_vg_lms.{c,h}` (unit test `tests/lms/`),
glue `src/game/g_vg_mode_lms.c`, HUD and banner `src/cgame/cg_vg_lms.c`.

## 1v1 Duel

`vg_mode duel` (or `!mode duel`, `/callvote mode duel`, or `vg_mode
duel` in a map's `.vgfun`). Fun servers only, since v0.21.0. Our own
rules (clean-room).

**The duel.** Two players fight, one on the Axis, one on the Allies;
everybody else is a spectator. Who wants to play waits in the
**queue**: `/duel` joins it (and tells the place), `/leave` leaves it
(or the duel: the opponent wins by forfeit). Joining a team (menu or
`/team`) while the mode runs puts the player into the queue instead.

- **Rounds:** each round both duelists spawn with full health (max
  health 100) and the same loadout at two spawn points far apart,
  facing each other. A countdown (`_countdown`, 3 s) holds them in
  place (no moving, no shooting), then "FIGHT!". The one left standing
  wins the round. When the round clock (`_roundtime`, 120 s, 0 = none)
  runs out, the one with more health (in percent) wins, equal = draw.
  The round banner shows for `_endtime` s (3).
- **Match:** first to `_wins` round wins (5) takes the match; the match
  banner shows for `_matchend` s (6). Then the **rotation**
  (`_rotation`): 0 (default) = the winner stays and the first in the
  queue challenges him, the loser goes to the back of the queue; 1 =
  both go to the back and the next two play. Nobody waiting = the same
  two play again. A duelist who leaves the game, goes spectator or uses
  `/leave` loses the match by forfeit.
- **Loadout:** `_weapon` (default `smg`): `class` (the class loadout),
  or a weapon-war word (`smg`, `pistol`, `knife`, `rifle`, `sniper`,
  `mg`, ...; both duelists get the same, no class tools). Duelists
  cannot pick weapons up. A typo means `class`.
- **Spawn points:** `_spawn1` / `_spawn2` = "x y z [yaw]" (blanks,
  commas or `+` between the numbers; `+` for map settings) fix them;
  both must be set. Otherwise the mode picks the pair of active Axis /
  Allies spawn points farthest apart, but at most `_spawndist` units
  (3000; 0 = no limit) so the two meet in reasonable time. When every
  Axis spawn is farther than that from every Allied one (oasis: about
  5300 units), any two spawn spots of the map at least 512 units apart
  may be the pair (forward spawns nobody holds included; logged
  `mixed=1`); only when none is within `_spawndist` either, the closest
  Axis / Allies pair.
- **Matches:** `_matches` per map (0 = until the timelimit). The
  intermission bar names the player with the most duels won.
- **XP** (battle sense): `_xp_round` (3) per round win, `_xp_match`
  (15) per match win.
- Objectives cannot end the map while Duel runs. When the mode ends
  everybody who was moved to the spectators goes back to his old team.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_duel.c`):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_duel_wins` | `5` | 1..50 | round wins for the match |
| `vg_mode_duel_rotation` | `0` | 0/1 | 0 winner stays, 1 both rotate |
| `vg_mode_duel_countdown` | `3` | 1..15 s | countdown per round |
| `vg_mode_duel_roundtime` | `120` | 0..1800 s | round clock, 0 = none |
| `vg_mode_duel_endtime` | `3` | 1..30 s | round banner |
| `vg_mode_duel_matchend` | `6` | 2..60 s | match banner |
| `vg_mode_duel_matches` | `0` | 0..100 | matches per map, 0 = until the timelimit |
| `vg_mode_duel_spawndist` | `3000` | 0..20000 | automatic spawn pair at most this far apart, 0 = any |
| `vg_mode_duel_xp_round` | `3` | 0..100 | XP per round win |
| `vg_mode_duel_xp_match` | `15` | 0..100 | XP per match win |
| `vg_mode_duel_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (`vg_mode_duel_matches` ends the map), N minutes ([Map time](#map-time-v0220), v0.22.0) |
| `vg_mode_duel_weapon` | `smg` | word | loadout of both duelists |
| `vg_mode_duel_spawn1` | `""` | x y z [yaw] | fixed Axis duel spawn |
| `vg_mode_duel_spawn2` | `""` | x y z [yaw] | fixed Allies duel spawn |

**Commands:** `/duel` (join the queue, or tell the place), `/leave`
(leave the queue or the duel). Both are flood-protected and answer
"1v1 Duel is not running on this server right now." without the mode.

**What players see** (English and German): `1v1 Duel  <a>  2 : 1  <b>
first to 5  1:23`, under it "you are in the duel", "you are number 2 in
the queue" or "/duel to join the queue" and who is next. In the
countdown "<a> vs <b>" and "FIGHT in 3". Banners: "<name> WINS THE
ROUND", "<name> WINS THE DUEL" with the score, "DRAW". Intermission:
"1v1 Duel: <name> wins the map".

**games.log**

```
VG_Duel: begin wins=5 rotation=0 countdown=3 roundtime=120 queue=4
VG_Duel: bots saved balance=1
VG_Duel: queue join client=5 pos=3
VG_Duel: queue leave client=5 why=command|spectate|disconnect|duelist
VG_Duel: move client=6 team=axis refused
VG_Duel: spawns auto a=120,-300,40 b=2100,800,40 dist=2390 mixed=0
VG_Duel: spawns fixed a=... b=...
VG_Duel: match start a=1 b=2 wins=5 queue=3
VG_Duel: round=1 start a=1 b=2 score=0:0
VG_Duel: round=1 end a=1 b=2 result=a|b|draw|none reason=kill|time|forfeit|maptime|abort score=1:0 duration=17
VG_Duel: match end winner=1 a=1 b=2 score=5:3 reason=kill
VG_Duel: left client=2
VG_Duel: matches=10 reached, map ends
VG_Duel: stop matches=10 rounds=71
VG_Duel: bots restore balance=1
VG_Mode: mode=duel rounds=71 axiswins=0 allieswins=0 winner=player matches=10 duelrounds=71 winnerclient=1
```

- `a` is the Axis duelist, `b` the Allies one; `round` counts all duel
  rounds of the map. `duration` is seconds. `mixed=1`: the automatic
  pair came from all spawn spots of the map (see Spawn points).

**Bots:** Omni-Bot bots can duel. While the mode runs it switches
Omni-Bot's team balancing off (`bot balanceteams 0`, restored when it
ends; logged; the old value is also kept in
`vgstate/botstate_duel_<port>.txt`, so a server killed in the middle of
the mode restores it at the next start; since v0.22.0 a switch straight
to or from Zombie, One in the Chamber, Hide 'n Seek or Trickjump hands
the saved value over instead of saving the switched-off 0, see
`g_vg_botstate.c`). Queued bots wait in the queue **on their team, dead in
limbo** (Omni-Bot kicks bots that sit in the spectators and adds new
ones, so a spectating bot would never get its turn); when it is a
bot's turn it is moved to its side like a player.

**Code:** rules `src/game/bg_vg_duel.{c,h}` (unit test `tests/duel/`),
glue `src/game/g_vg_mode_duel.c`, HUD and banners
`src/cgame/cg_vg_duel.c`, the commands in `src/game/g_cmds_ext.c`.

## One in the Chamber

`vg_mode oitc` (or `!mode oitc`, `/callvote mode oitc`, ESC → VOTE →
MISC → GAME MODE → ONE IN THE CHAMBER, the admin FUN page's ONE IN
CHAMBER button, or `vg_mode oitc` in a map's `.vgfun`). Fun servers
only, since v0.22.0. Our own rules (clean-room); before v0.22.0 the
mode existed only as the Lua example `lua/modes/example_oitc.lua`,
which now registers the team edition as `oitc-teams` (Lua modes may
not use a built-in name, see [LUA.md](LUA.md)).

**The round.** Free-for-all rounds on Last Man Standing's round machine
(reused, not copied: `vg_LMS_Step`, `vg_LMS_OnDown`, `vg_LMS_Counts`,
`vg_LMS_HurryDamage` drive the mode's own round state). Everybody
spawns during the countdown (`_preptime`, 8 s); nobody can hurt anybody
yet. Then:

- **Loadout:** the class knife (`_knife`, 1) and ONE pistol with
  `_bullets` bullets (1) and no reserve; nothing else (no grenades, no
  class tools, no weapons from the floor). `_weapon pistol` (default) is
  each team's own pistol (Luger / Colt), `luger` or `colt` gives
  everybody that one; a typo means `pistol`. Covert ops keep the
  silenced twin of the same pistol (same clip). A weapon lock runs
  every frame: any other weapon goes again, the reserve stays empty and
  the clip never holds more bullets than the mode handed out (so no
  ammo source, e.g. the "ammo" insanity switch, loads a second bullet).
- **Hits:** a pistol hit kills, whatever the health. With
  `_headshot 1` only a head hit kills and any other pistol hit does
  nothing (the bullet is gone). `_knife 2` makes a knife hit kill too;
  `_knife 1` is the stock knife (backstabs kill as always), `_knife 0`
  no knife at all. The rule runs after the hit region is known (the
  framework hook `damageFinal`, v0.22.0).
- **Refund:** a kill (any weapon) puts `_refund` bullets (1) back into
  the killer's pistol, at most a full magazine (8); a killer who died in
  the same moment gets nothing (he respawns with a fresh loadout). The
  killer's message feed (top left) says "Bullet back! N in the chamber".
- **Lives:** `_lives` (3) per round; a lost life respawns after
  `_respawn` seconds (2). Without lives a player is **out** and
  spectates until the next countdown. Who joins during a running round
  plays from the next one.
- **Winner:** the last player standing wins the round. When the round
  clock (`_roundtime`, 300 s, 0 = none) or the map's timelimit ends a
  round, the player with the most lives left wins, on equal lives the
  one with more kills this round; still equal = draw (an improvement
  over LMS, whose free-for-all clock end is always a draw).
- **Hurry-up** (LMS's, shared code): after `_hurryup` seconds (180; 0 =
  off) everybody still standing loses `_hurrydamage` health (3) every
  `_hurrytick` seconds (1), one more every 10 s. The damage comes from
  the world: no kill, no bullet.
- **Teams:** free-for-all, but the players keep their Axis / Allies
  team (spawn points, limbo menu, scoreboard and Omni-bot need teams),
  exactly like LMS free-for-all: every player is a rival, so team
  mates always hurt each other, whatever `g_friendlyFire` says (the
  cvar is not touched), and a kill of a team mate is a **normal kill**
  (obituary "You killed X", score, kill XP, sprees, stats; no complaint
  prompt, no teamkill penalty; `g_complaintlimit` needs no change).
  Bots attack every other player, team mates included (since the fix
  in v0.24.0; Omni-bot is told that a same-team player is not
  allied while the mode runs). When only one team's players are left
  (the **showdown**) the hurry-up still starts at once, a safety net
  from the time bots never shot team mates. A player still in a running round cannot change teams.
  Omni-bot's team balancing is off while the mode is selected (it would
  only produce refused team changes) and comes back afterwards,
  crash-safe (`vg_oitc_botstate`, `g_vg_botstate.c`, the same code
  Duel and Zombie use since v0.22.0). An admin who switches straight
  from Duel, Zombie, Hide 'n Seek or Trickjump to One in the Chamber
  (or back) hands the saved value over (`... bots saved balance=1
  (taken over from oitc)`), so the operator's value survives any chain
  of mode switches (rig-tested: hns → oitc → hns → duel → none and
  trickjump → hns → trickjump → oitc → none end with the operator's
  balance and bot counts).
- **Rounds:** `_rounds` per map (5; 0 = until the timelimit), the round
  banner shows for `_endtime` s (6). Too few players (`_minplayers`, 2;
  bots count) waits, or cancels a running round when at most one player
  is left. The intermission bar names the player with the most round
  wins.
- **XP** (battle sense): `_xp_kill` (2) per kill in the round,
  `_xp_win` (10) for the round winner. The stock kill XP is unchanged.
- Objectives cannot end the map while One in the Chamber runs.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_oitc.c`):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_oitc_lives` | `3` | 1..9 | lives per round |
| `vg_mode_oitc_respawn` | `2` | 0..30 s | respawn delay after a lost life |
| `vg_mode_oitc_roundtime` | `300` | 0..3600 s | round clock, 0 = none |
| `vg_mode_oitc_hurryup` | `180` | 0..1800 s | hurry-up after this much of the round, 0 = off (the showdown still starts it) |
| `vg_mode_oitc_hurrydamage` | `3` | 1..50 | hurry-up damage per tick at the start (+1 every 10 s) |
| `vg_mode_oitc_hurrytick` | `1` | 1..10 s | hurry-up tick |
| `vg_mode_oitc_rounds` | `5` | 0..100 | rounds per map, 0 = until the timelimit |
| `vg_mode_oitc_preptime` | `8` | 3..60 s | countdown before each round |
| `vg_mode_oitc_endtime` | `6` | 3..60 s | round banner |
| `vg_mode_oitc_minplayers` | `2` | 2..64 | players on Axis / Allies needed (bots count) |
| `vg_mode_oitc_bullets` | `1` | 1..8 | bullets in the pistol at every spawn |
| `vg_mode_oitc_refund` | `1` | 0..8 | bullets a kill puts back (at most a full magazine) |
| `vg_mode_oitc_knife` | `1` | 0..2 | 0 no knife, 1 stock knife, 2 a knife hit kills too |
| `vg_mode_oitc_headshot` | `0` | 0/1 | 1 = only pistol head hits kill, other pistol hits do nothing |
| `vg_mode_oitc_xp_kill` | `2` | 0..100 | XP per kill |
| `vg_mode_oitc_xp_win` | `10` | 0..100 | XP per round winner |
| `vg_mode_oitc_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (the round limit ends the map), N minutes ([Map time](#map-time-v0220), v0.22.0) |
| `vg_mode_oitc_weapon` | `pistol` | word | `pistol` (team pistols), `luger`, `colt` |

**What players see** (English and German): the round line
`One in the Chamber  round 2 of 5  5 of 8 left  4:18`, below it the own
`Lives 2   Bullets 1   Kills 3` (yellow with an empty pistol; a
spectator sees the followed player's numbers), the red
`HURRY UP: -3 health every 1 s`, for a player who is out (no life
left, or he left the round) "You are out: you spectate until the round
ends" and for one who joined a team while the round runs "You join the
next round". The countdown explains the
rules of this server ("One bullet: a pistol hit kills - a kill gives
the bullet back", with the headshot, no-refund and knife variants). The
round banner: "<name> WINS THE ROUND", "DRAW" or "ROUND CANCELLED".
The intermission bar: "One in the Chamber: <name> wins the map".
`cg_vgModeHud 0` hides it. The HUD reads CS_VG_FUN key `vgo`
(`bg_vg_oitc.h`: counts, hurry-up, rule bits and one character per
client slot for lives and kills).

**games.log**

```
VG_OITC: begin lives=3 bullets=1 refund=1 knife=1 headshot=0 weapon=pistol roundtime=300 hurryup=180 rounds=5
VG_OITC: round=1 start players=8 lives=3 roundtime=300
VG_OITC: round=1 kill killer=3 victim=6 mod=7 weapon=pistol|knife|other refund=1 clip=1 t=26
VG_OITC: round=1 life client=6 left=2 why=down t=26
VG_OITC: round=1 out client=6 why=down t=88
VG_OITC: round=1 left client=7
VG_OITC: round=1 showdown left=3 t=63
VG_OITC: round=1 hurryup left=4 t=180
VG_OITC: round=1 end winner=player|draw|none reason=lastman|wiped|time|maptime|abort winnerclient=3 players=8 survivors=1 duration=194
VG_OITC: round=1 score client=3 kills=5 lives=2 alive=194 survived=1 refunds=5 xp=20
VG_OITC: rounds=5 reached, map ends
VG_OITC: stop rounds=5 kills=61 draws=0
VG_OITC: bots saved balance=1
VG_OITC: bots restore balance=1
VG_Mode: mode=oitc rounds=5 axiswins=0 allieswins=0 winner=player kills=61 refunds=58 draws=0 hurryrounds=2 winnerclient=3
```

- `t` / `alive` / `duration` are seconds into the round; `mod` the means
  of death number, `weapon` its kind. `refund` = bullets given back by
  this kill, `clip` = the killer's bullets after it. `life` = a life
  lost with lives left (`left` = lives left), `out` = the last one.
- `end`: `winnerclient` the round winner (-1 for a draw / cancel),
  `players` at the start, `survivors` still in at the end.
- `score`: one line per participant, `lives` left at the end (0 = out).
- `VG_Mode`: `kills` / `refunds` of the map, `draws` drawn rounds,
  `hurryrounds` rounds that reached the hurry-up, `winnerclient` the
  player with the most round wins.

**Bots:** Omni-Bot plays it without setup. Its scripts know nothing of
a pistol that can never be reloaded: a bot with an empty pistol would
keep it in hand, and with the bullet back it would idle with the knife.
The mode's `botWeapon` hook (the rule of Gun Game's fix, generalised as
`vg_Mode_BotWeapon`) corrects the request: the pistol while it has a
bullet, the knife when it is empty; a knife request with attack pressed
(a knife fight) is honoured for 1.5 s.

**Code:** rules `src/game/bg_vg_oitc.{c,h}` (unit test `tests/oitc/`,
which also drives a round through the reused LMS machine), glue
`src/game/g_vg_mode_oitc.c`, HUD and banner `src/cgame/cg_vg_oitc.c`.

## Team Deathmatch

`vg_mode tdm`, `!mode tdm`, `/callvote mode tdm`, the TEAM DEATHMATCH
buttons, or `vg_mode tdm` in a map's `.vgfun`. Fun servers only, and not in
the gametypes Stopwatch and Last Man Standing. *Deutsch weiter unten.*

Every enemy killed is a point for the team. Teams, classes, respawn waves,
XP and friendly fire stay as they are on the server.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_tdm_type` | `2` | 1..3 | what ends the map: 1 the clock, 2 the target score or the clock, whichever comes first, 3 the target score only (the map then has no clock) |
| `vg_mode_tdm_score` | `100` | 1..9999 | target score |
| `vg_mode_tdm_objective` | `20` | 0..1000 | points for the map objective, 0 = none |
| `vg_mode_tdm_negative` | `1` | 0, 1 | 1 = a selfkill or teamkill costs the own team a point |
| `vg_mode_tdm_selfkill` | `1` | 0, 1 | 0 = `/kill` is refused while points count |
| `vg_mode_tdm_mapvote` | `0` | 0, 1 | 1 = the players vote for the next map in the intermission |
| `vg_mode_tdm_maptime` | `-1` | -1..1440 | map clock, see [Map time](#map-time-v0220) |

**The objective** no longer ends the map. The team that does it gets its
points, once per map, and play goes on. Who did it is what the map script
says (`wm_setwinner` before `wm_endround`).

**The end.** The team with more points wins. The same score when the time is
up is a draw and ends the map too; `vg_tie_limit` and sudden death do not
apply. A map without any clock (`timelimit 0`) also ends at the target
score with type 1, because nothing else would end it. Lowering the target
during the game counts at once.

**What does not count:** deaths by the map or by an admin command, changing
teams, everything in the warmup. A map restart and switching the mode on
start at 0 : 0. Points stay with the team: who changes sides or joins late
plays for the score as it is. When both teams have been empty for 30
seconds the score starts over, so nobody walks into a half finished match.

**Map vote.** `vg_mode_tdm_mapvote 1` gives a normal objective server
(`g_gametype 2`) the voting page of the gametype map voting after a Team
Deathmatch. It uses the settings of that gametype (`g_excludedMaps`,
`g_maxMapsVotedFor`, `g_minMapAge`, `g_mapVoteFlags`, `g_intermissionTime`).
Without a vote a random map from the list comes next, as in that gametype.
The gametype map voting (`g_gametype 6`) votes anyway. A campaign keeps its
own order.

**HUD.** `TEAM DEATHMATCH  Axis 12 : 9 Allies  to 100` at the top; the
player's switch is `cg_vgTdmHud` (0 hides it). `cg_vgModeHud 0` hides it
together with the result bar of the intermission.

**games.log**

```
VG_TDM: objective team=allies points=20 axis=3 allies=25
VG_TDM: reset, both teams empty (was 4:7)
VG_TDM: end why=score axis=88 allies=100 winner=allies t=1312
VG_Mode: mode=tdm rounds=1 axiswins=0 allieswins=1 winner=allies axispoints=88 alliespoints=100
```

`why` is `score` or `time`; the whole map counts as one round in `VG_Mode`.

**Code:** rules `src/game/bg_vg_tdm.{c,h}` (unit test `tests/tdm/`), server
`src/game/g_vg_mode_tdm.c`, HUD `src/cgame/cg_vg_tdm.c`.

### Deutsch

Jeder getötete Gegner ist ein Punkt fürs Team. `vg_mode_tdm_type` legt fest,
was die Map beendet: 1 nur die Zeit, 2 Zielpunkte oder Zeit, 3 nur die
Zielpunkte (dann ohne Uhr). `vg_mode_tdm_score` sind die Zielpunkte (100).
Das Missionsziel beendet die Map nicht mehr, sondern gibt einmal
`vg_mode_tdm_objective` Punkte (20, 0 = keine). Selbstmord und Teamkill
kosten einen Punkt (`vg_mode_tdm_negative 0` = aus); `vg_mode_tdm_selfkill 0`
verbietet `/kill`; `vg_mode_tdm_mapvote 1` lässt am Ende über die nächste
Map abstimmen. Gleichstand bei Zeitende ist ein Unentschieden und beendet
die Map. Die Punkte gehören dem Team: Wer wechselt oder später kommt, spielt
mit dem Stand, der da ist. Sind beide Teams 30 Sekunden leer, beginnt es bei
0 : 0. Die Anzeige schaltet jeder Spieler mit `cg_vgTdmHud` ab.

## Deathmatch

`vg_mode dm`, `!mode dm`, `/callvote mode dm`, the DEATHMATCH buttons, or
`vg_mode dm` in a map's `.vgfun`. Fun servers only, and not in the gametypes
Stopwatch and Last Man Standing. *Deutsch weiter unten.*

Everybody against everybody: whoever has the target number of kills first wins
the map. There are still two teams for uniforms, classes and spawn places, but
a kill inside the team is a normal kill with normal XP, and friendly fire
always applies.

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_dm_score` | `30` | 0..9999 | kills that win the map, 0 = only the clock (on a map without a clock 30 counts then, or it would never end) |
| `vg_mode_dm_negative` | `1` | 0, 1 | 1 = a selfkill costs a kill |
| `vg_mode_dm_respawn` | `3` | -1..60 | seconds until the next life, -1 = the respawn waves of the map |
| `vg_mode_dm_selfkill` | `1` | 0, 1 | 0 = `/kill` is refused while kills count |
| `vg_mode_dm_mapvote` | `0` | 0, 1 | 1 = the players vote for the next map in the intermission |
| `vg_mode_dm_maptime` | `-1` | -1..1440 | map clock, see [Map time](#map-time-v0220) |

**The end.** The first one at the target wins. When the time is up, the one
with the most kills does; two or more with the same number are a draw. The map
objective does not end the map. For the campaign and the team statistics the
map is a tie.

**What does not count:** deaths by the map, changing teams (the kills stay),
the warmup. A map restart and switching the mode on start at 0; who leaves
loses his kills.

**HUD.** `DEATHMATCH  to 30 kills  -  <name> leads with 12` at the top, below it
the own kills and place; `cg_vgDmHud 0` hides both.

**games.log**

```
VG_DM: end why=score winnerclient=3 kills=30 second=27 t=842
VG_Mode: mode=dm rounds=1 axiswins=0 allieswins=0 winner=player winnerclient=3 kills=30
```

**Code:** rules `src/game/bg_vg_dm.{c,h}` (unit test `tests/dm/`), server
`src/game/g_vg_mode_dm.c`, HUD `src/cgame/cg_vg_dm.c`.

### Deutsch

Jeder gegen jeden: Wer zuerst `vg_mode_dm_score` Abschüsse hat (30), gewinnt die
Map. Teams gibt es nur noch für Uniform, Klasse und Spawn-Ort; Abschüsse im
eigenen Team zählen ganz normal. Nach `vg_mode_dm_respawn` Sekunden (3) ist man
wieder da, -1 = wie auf der Map üblich. Selbstmord kostet einen Abschuss
(`vg_mode_dm_negative 0` = aus), `vg_mode_dm_selfkill 0` verbietet `/kill`,
`vg_mode_dm_mapvote 1` lässt am Ende über die nächste Map abstimmen. Ist die Zeit
um, gewinnt, wer die meisten hat; bei Gleichstand ist es ein Unentschieden. Die
Anzeige schaltet jeder mit `cg_vgDmHud 0` ab.

## Juggernaut

> This section is English only for now; a German translation is pending
> (the in-game texts are already bilingual, `assets/locale/de.po`).

`vg_mode juggernaut` (or `!mode juggernaut`, `/callvote mode juggernaut`,
ESC → VOTE → MISC → GAME MODE → JUGGERNAUT, the admin FUN page's
JUGGERNAUT button, or `vg_mode juggernaut` in a map's `.vgfun`). Fun
servers only. The two buttons came with the Freeze Tag build (the vote
page's third GAME MODE row); before, only the console vote and `!mode`
worked. Our own
rules (clean-room); the "one buffed player, the killer inherits the
crown" shape is a genre staple (Call of Duty's Juggernaut), no other
mod's source was looked at.

**The crown.** Free-for-all, no rounds. Once `_minplayers` (2) are on a
team and `_startdelay` (5 s) has passed, one player is crowned the
**Juggernaut**:

- **Buffs:** `_health` max health (250), takes `_dmg_taken` percent of
  every hit (70 %, tougher skin, always at least 1 damage so he stays
  killable), deals `_dmg_dealt` percent (150 %, harder hits) and runs at
  `_speed` percent of normal move speed (110 %). The buffs are applied
  through the framework hooks `maxHealth`, `damageScale` and `preMove`
  and are predicted on the client (networked `ps.speed`). All the
  arithmetic lives in the rules core (`bg_vg_juggernaut.c`), never in the
  glue.
- **Heavy weapon:** `_weapon` (`flamer`, the default) gives the
  Juggernaut the flamethrower; `mg`, `panzer`, `venom` (only when the
  server enabled the Venom gun, else it falls back to the flamer) or
  `stock` (no special weapon, only the buffs). The real `WP_*` for the
  player's team comes from the weapon-war loadout code
  (`vg_FunWeaponWar_GiveMode`), so the Juggernaut keeps the knife and his
  class tools next to the heavy weapon. The weapon is handed over the
  moment a living player is crowned, so the crown is felt at once and
  never waits for the next respawn, and again on every spawn while he
  wears it.
- **The killer inherits.** Whoever lands the killing blow on the
  Juggernaut becomes the new Juggernaut and earns `_bounty` (5) points; a
  suicide or a world death (no valid killer) re-picks a random living
  player instead. The crown always lands on a living player, healed to
  the full buffed health.

**Scoring and the winner.** The Juggernaut earns `_score_sec` (1) point
for every whole second it survives (the sub-second remainder is carried
to the next tick, nothing is lost) and `_score_kill` (2) for each of its
own kills, plus the `_bounty` a hunter earns by dethroning. The score is
the stock scoreboard score (`PERS_SCORE`). First to `_winscore` (100)
wins the map; `_winscore 0` means no score cap and the map clock decides,
the highest score winning. Everyone hunts everyone (`VG_MODE_F_FFA`), so
a same-team kill counts as a normal kill (no teamkill penalty) and
friendly fire always applies.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_juggernaut.c`):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_jug_health` | `250` | 50..5000 | the Juggernaut's max health |
| `vg_mode_jug_dmg_taken` | `70` | 5..100 | percent of incoming damage he takes (<100 = tankier) |
| `vg_mode_jug_dmg_dealt` | `150` | 25..1000 | percent of his outgoing damage (>100 = harder hits) |
| `vg_mode_jug_speed` | `110` | 50..250 | percent of normal move speed |
| `vg_mode_jug_score_sec` | `1` | 0..100 | points per second held |
| `vg_mode_jug_score_kill` | `2` | 0..100 | points per Juggernaut kill |
| `vg_mode_jug_bounty` | `5` | 0..100 | points to whoever dethrones the Juggernaut |
| `vg_mode_jug_winscore` | `100` | 0..100000 | first to this score wins the map, 0 = the clock decides |
| `vg_mode_jug_startdelay` | `5` | 0..60 s | delay before the first Juggernaut is crowned |
| `vg_mode_jug_minplayers` | `2` | 2..64 | players on Axis / Allies needed (bots count) |
| `vg_mode_jug_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (the win score ends the map), N minutes ([Map time](#map-time-v0220)) |
| `vg_mode_jug_weapon` | `flamer` | word | `flamer`, `mg`, `panzer`, `venom`, `stock` |

> With `vg_mode_jug_maptime 0` **and** `vg_mode_jug_winscore 0` the map
> has no ending condition at all; the framework then keeps the map's own
> timelimit and warns the operator (as with the other modes). A win score
> (the default) or a map clock always ends it.

**What players see** (English and German): a banner in place of the
shared round line — `JUGGERNAUT  >> <name> <<  flamethrower  42 / 100`
and below it `leader <name> 55` when someone else is ahead; a
centre-print when the crown changes ("<name> takes the crown!"); the
intermission bar "Juggernaut: <name> wins the map with N". `cg_vgModeHud
0` hides it. The HUD reads CS_VG_FUN key `vgj` (`bg_vg_juggernaut.h`: the
current Juggernaut, his score, the win score, the weapon and the leader).

**games.log**

```
VG_Jug: crown client=3 initial weapon=flamer t=5
VG_Jug: jugkill killer=3 victim=6 points=2 t=26
VG_Jug: dethrone victim=3 killer=6 bounty=5 t=88
VG_Jug: crown client=6 inherited weapon=flamer t=88
VG_Jug: jug lost (no valid killer) victim=6 t=140
VG_Jug: uncrown client=6 t=140
VG_Jug: winscore client=4 score=100 winscore=100 t=612
```

- `t` is seconds since the level start.
- `crown` / `uncrown` track who wears the crown; `dethrone` and
  `jugkill` the points a kill moved; `winscore` the map-ending hit.

**Bots:** Omni-Bot plays it without setup (free-for-all is already wired
for the framework, so bots target the Juggernaut and same-team rivals
alike). It uses the heavy weapon as handed out; no `botWeapon` override
is needed.

**Code:** rules `src/game/bg_vg_juggernaut.{c,h}` (unit test
`tests/juggernaut/`), glue `src/game/g_vg_mode_juggernaut.c`, HUD and
intermission bar `src/cgame/cg_vg_juggernaut.c`.

## Freeze Tag

`vg_mode freezetag` (or `!mode freezetag`, `/callvote mode freezetag`,
ESC → VOTE → MISC → GAME MODE → FREEZE TAG, the admin FUN page's FREEZE
TAG button, or `vg_mode freezetag` in a map's `.vgfun`). Fun servers
only: on a cup server (`vg_fun 0`) the cvar does nothing, `!mode` answers
"this is a cup server" and the vote is refused ("Game modes are off on
this server"). `vg_fun` is latched, so switching it takes effect with the
next map. Since v0.25.0. It
never runs under the stock Last Man Standing gametype
(`VG_MODE_F_NO_LMS`). Our own rules (clean-room): freeze tag is a
playground game, and the "killed players freeze, team mates thaw them"
shape is a genre staple (Quake, MOHAA, Unreal, ...); no name, text,
art, sound or code of any other game's or mod's Freeze Tag was used.
Design and research: the Freeze Tag concept of 2026-12-13.

**The round.** Team rounds, Axis against Allies, on Last Man Standing's
round machine (reused, not copied, like One in the Chamber:
`vg_LMS_Step` with its team variant).

1. **Wait** until `_minplayers` (2, bots count) are on Axis / Allies
   **and each team has at least one player**.
2. **Countdown** (`_preptime`, 8 s): everybody respawns at the team
   spawn and nobody can hurt anybody. Leftover landmines, dynamite,
   satchels, smoke and pending air / artillery strikes are removed
   (`_cleanup 1`).
3. **Play:** nobody respawns. A player whose health drops to 0 **for any
   reason** (an enemy, a team kill, a fall, his own explosive, the
   world, `/kill`) is **frozen** where he fell.
4. A frozen player **thaws** when his team mates thaw him (below), when
   a medic's syringe completes his bar, or when `_autothaw` (90 s) has
   passed since he froze.
5. **Round win:** the frame a team has **nobody standing**, the other
   team wins. Both teams at 0 in the same frame = a draw.
6. **Sudden death:** in the last `_suddendeath` (60) seconds of the
   round clock (`_roundtime`, 300 s) nobody thaws any more, neither by
   team mates, nor by the syringe, nor by the auto-thaw. A red HUD line
   and a centre print announce it. So every round ends.
7. **Clock end:** with `_timewin 1` the team with more players standing
   wins, an equal count is a draw (`_timewin 0`: always a draw). The
   map's timelimit inside a round ends it the same way.
8. **Banner** (`_endtime`, 6 s), then the next countdown.
9. **Map end:** after `_rounds` rounds (9), or as soon as a team has
   `_wins` round wins (5): a best of 9. The team with more round wins
   wins the map; on a tie the map's own winner stays (the framework
   rule). `_maptime -1` (default) keeps the map's timelimit, see
   [Map time](#map-time-v0220). Rounds and round wins count **per map**
   (the Last Man Standing rule of the shared round machine): switching
   the mode off and on again on the same map (`!mode none`, a vote, the
   cvar) goes on with the same round number and score, and the
   centre print then says "the next round starts soon". So a vote cannot
   reset a lost best of 9; a new map and `map_restart` start at round 1
   with 0 : 0. The limits are read after every round: a team that is
   already at `_wins` when the mode comes back ends the map after the
   next round, and an admin who lowers `_wins` mid-map to a score a team
   already has ends it after the current round's banner. If both teams
   have that score, the map is a draw ("both teams reached N round
   wins").

**Frozen players** (in ET terms: wounded, and held down).

- The body lies where he fell. He **cannot tap out** (jump,
  `/forcetapout`, `/kill` are refused with "You are frozen: only a team
  mate can thaw you"), cannot be gibbed and does not bleed out. **Every
  damage to a frozen body is ignored**.
- **Every death is a freeze, explosives too.** Stock ET gibs a player at
  once when the killing blow takes him to `GIB_HEALTH` (-175) or below
  (a direct panzer hit, dynamite, artillery): no body, straight to
  limbo. While a round runs the mode clamps such a hit to exactly
  lethal (the health ends at 0, the damage capped at 190): there is
  always a body to thaw (`vg_FT_ClampLethal`). Only a player with more
  than 190 health survives the clamped hit. Why: a gibbed player could
  never be thawed, and explosives would turn the mode into Last Man
  Standing.
- The body does not block players (ET's corpse contents): they walk
  through it. A mover (a door, a lift, the tank) pushes it like a
  player; when the body blocks the mover, the mover's crush damage is
  refused and starts the hazard rule (below), so the body goes to the
  team spawn after `_hazarddelay` and the mover is free again.
- With the fun option `vg_fun_dragbodies 1` a medic can drag a frozen
  **team mate** (`+activate`, as with a wounded one; enemies never).
  Allowed on purpose: pulling a mate out of fire or into cover is fair
  play, and a drag into a death zone or water is caught by the hazard
  rule like any other body.
- He can chat and call "Medic!" (in this mode it means "thaw me").
- **View:** the stock wounded view, or a free orbit around his own body
  (`_frozenview 1`, default, and the player's `cg_vgFtCam 1`): the mouse
  turns the camera (pitch -10..85 degrees), the mouse wheel zooms
  (64..320 units, start 140); never in demos or while following a
  player. The orbit is drawn by cgame alone (the own body is always in
  the snapshot), so it costs no network traffic. `_frozenview 2` (follow living team
  mates) is planned for a later phase and acts like `1` for now.
- **Hazards:** a body that lies where nobody can thaw it safely is moved
  after `_hazarddelay` (3 s) to a team spawn point, still frozen
  (`_hazard 0`), or thawed there (`_hazard 1`; in sudden death it is
  only moved, nothing thaws then). So a team never loses a member nobody
  can reach. A frozen body touches no trigger and takes no damage, so
  the mode checks every frozen body itself, every frame
  (`vg_FT_BodyInHazard`):
  - inside an active death zone (`trigger_hurt`): at once;
  - under water, or in lava or slime;
  - inside a solid map entity for 1 s (a construction built over the
    body, a door or mover that closed on it);
  - falling for 4 s and more than 256 units down (a pit, out of the
    world).

  The map's own walls and floors never count: a body that comes to rest
  on some floors overlaps them a little, and a body lying still is never
  "falling". While a body waits for the rule it does not thaw and the
  auto-thaw waits too (a thaw inside a death zone would only kill him and
  his thawers again). A player who freezes inside a death zone starts the
  rule the same way. Several moved bodies do not pile up on one spot:
  each takes the stock spawn spot or, if a body or player is already
  there or a lying body would end up under water there, the nearest
  free and dry spawn point of his team (only spawn points the team can
  use right now; a free wet one only if no dry one exists). A body the
  rule moved to its team spawn is not checked for water or falling
  again until it thaws; death zones and solid entities still count
  there. Why: battery's Allied west-beach spawn lies at the water line,
  a lying body sinks below it, and without this the body was moved
  every 3 seconds until it thawed (rig finding on c8f3761). The log line is
  `hazard client=N action=move|thaw`; a moved human gets the centre print
  "Your frozen body was moved to your team's spawn". Why: the rig showed
  a team mate thawing a body in a death zone dying with him again and
  again, and a body in a pit could never be reached.

**Thawing a team mate.**

- Every **standing** team mate within `_thawradius` (100 units around
  the body, horizontal and vertical, so nobody thaws through a floor)
  **and with a line of sight** to the body (`_thawsight 1`) thaws it.
  Nothing has to be pressed; thawers may move and shoot (bots and
  players can still defend themselves).
- One thawer fills the bar in `_thawtime` (3000 ms). Every further
  thawer adds `_thawstack` (50 %) speed, up to `_thawmax` (3) thawers:
  two thawers need 2 s, three 1.5 s.
- With nobody in range the bar drops by `_thawdecay` (33 %) of a full
  bar per second; a short break does not lose everything.
- **Medic syringe** (`_syringe`, **owner decision: 2 = boost**): one jab
  on a frozen team mate adds `_syringeboost` (50 %) of a full bar; a jab
  that completes the bar thaws him. `1` = a jab thaws at once (the stock
  revive), `0` = the jab does nothing on frozen mates (the syringe is
  refunded, like an invalid target). Why boost: medics stay useful, but
  freeze tag stays "everybody rescues everybody"; an instant thaw would
  make medics mandatory.
  The jab reaches 64 units (the stock revive reach, `CH_REVIVE_DIST`),
  inside the default `_thawradius` (100): a medic who jabs also stands
  in range and thaws like every team mate, his jabs come on top. With a
  `_thawradius` below 64 he can jab from outside the radius; then the
  bar decays between his jabs (`_thawdecay`, 33 % per second): at the
  defaults a first jab's 50 % is gone after 1.5 s, so jabs alone hardly
  ever complete the bar. Keep `_thawradius` at 64 or more, or set
  `_thawdecay 0`, when the syringe should thaw on its own.
- **After the thaw** he stands up **at the body** (`_thawspot 0`; `1` =
  he respawns at the team spawn instead) with `_thawhealth` (100 %) of
  his max health, keeps his weapons and ammo, and is protected for
  `_thawprotect` (2 s); the protection ends early when he fires.
- The maths is integer and lives in the rules core (`vg_FT_ThawStep`,
  pinned by `tests/freezetag/`): the frame step is clamped to 250 ms, so
  a server hitch cannot jump the bar.

**Loadout and combat.** The class loadout (`_weapon class`) or a
weapon-war word, like Last Man Standing; a typo means `class`.
Landmines are taken away (`_mines 0`) while the mode's rules apply
(countdown, round, banner; not while it waits for players): a mine next
to a frozen body is the cheapest bait trap, and mines would survive
into the next round.
Air strikes and artillery stay (`_airstrikes 1`): you see the smoke, so
a strike on a group of thawers is fair counter-play. Team damage
follows `g_friendlyFire` (`_teamdamage -1`; `0` never, `1` always). The
stock kill XP stays.

**XP** (battle sense): `_xp_thaw` (3) for every thawer in range when a
bar completes (and for the medic whose jab completed it), `_xp_win`
(10) for every member of the round's winning team, `_xp_survive` (5)
more for every winner still standing at the end.

**Teams during a round.** Switching between Axis and Allies is refused
("no team change while you are in the round"); moving to the
spectators is allowed and counts as leaving the round. A joiner waits
for the next round (`_latejoin 0`; `1` = he joins frozen at his team's
spawn). While he waits (also a player who left the round and came
back) he is in limbo: inside a round (PLAY and the banner) there are no
reinforcement waves, so the stock "Deploying in N seconds" is hidden,
and under the team lines he sees the yellow "You join the next round"
(after 1 s, so it does not flash with `_latejoin 1`). Like every mode
line it goes with `cg_vgModeHud 0`; it is no `cg_vgFtHud` bit. A disconnect or a spectator move takes the player out of the
round (his team has one player less; nobody is frozen forever).
Stock team balance (`g_teamForceBalance`) and Omni-bot's balancing work
between rounds.

**Objectives** cannot end the map while Freeze Tag runs (like every
mode). Doors and constructibles keep their state between rounds: ET
cannot reset map entities without a map restart.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_freezetag.c`, which clamps every value):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_ft_rounds` | `9` | 0..100 | rounds per map, 0 = until the timelimit or the win limit |
| `vg_mode_ft_wins` | `5` | 0..100 | a team with this many round wins ends the map early, 0 = off |
| `vg_mode_ft_roundtime` | `300` | 0..3600 s | round clock, 0 = none |
| `vg_mode_ft_suddendeath` | `60` | 0..600 s | last N seconds of the round clock without thawing and auto-thaw, 0 = off; a value of at least `_roundtime` = from the round start |
| `vg_mode_ft_timewin` | `1` | 0/1 | clock end: 1 = more players standing wins (equal = draw), 0 = always a draw |
| `vg_mode_ft_preptime` | `8` | 3..60 s | countdown before each round (no damage) |
| `vg_mode_ft_endtime` | `6` | 3..60 s | winner banner after each round |
| `vg_mode_ft_minplayers` | `2` | 2..64 | players on Axis / Allies needed, at least one per team (bots count) |
| `vg_mode_ft_maptime` | `-1` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (rounds / wins end the map), N minutes ([Map time](#map-time-v0220)) |
| `vg_mode_ft_thawtime` | `3000` | 250..30000 ms | time one team mate needs to thaw a body |
| `vg_mode_ft_thawradius` | `100` | 32..512 units | distance from the body within which team mates thaw it |
| `vg_mode_ft_thawsight` | `1` | 0/1 | 1 = a thawer needs a clear line of sight to the body |
| `vg_mode_ft_thawstack` | `50` | 0..200 % | extra thaw speed per additional thawer, 0 = no stacking |
| `vg_mode_ft_thawmax` | `3` | 1..8 | most thawers that count at once |
| `vg_mode_ft_thawdecay` | `33` | 0..500 %/s | progress lost per second while nobody thaws, 0 = kept |
| `vg_mode_ft_autothaw` | `90` | 0..600 s | a frozen player thaws by himself after this time, 0 = never |
| `vg_mode_ft_thawhealth` | `100` | 1..100 % | health after a thaw, percent of max health |
| `vg_mode_ft_thawprotect` | `2` | 0..10 s | protection after a thaw, ends early when he fires, 0 = none |
| `vg_mode_ft_thawspot` | `0` | 0/1 | 0 = stand up at the body, 1 = respawn at the team spawn |
| `vg_mode_ft_syringe` | `2` | 0..2 | medic syringe on a frozen mate: 0 no effect, 1 instant thaw, 2 boost (owner decision) |
| `vg_mode_ft_syringeboost` | `50` | 1..100 % | thaw progress one jab adds (syringe 2) |
| `vg_mode_ft_hazard` | `0` | 0/1 | body hit by the environment: 0 = moved to the team spawn, still frozen; 1 = thawed there |
| `vg_mode_ft_hazarddelay` | `3` | 0..30 s | delay before the hazard rule applies |
| `vg_mode_ft_frozenview` | `1` | 0..2 | views for frozen players: 0 body view, 1 + orbit around the own body, 2 + follow living team mates (later phase; acts like 1 for now) |
| `vg_mode_ft_latejoin` | `0` | 0/1 | joining during a round: 0 = wait for the next round, 1 = join frozen at the team spawn |
| `vg_mode_ft_mines` | `0` | 0/1 | 1 = engineers keep their landmines; 0 takes them away in the countdown, the round and the banner (not while waiting for players) |
| `vg_mode_ft_airstrikes` | `1` | 0/1 | 1 = air strikes and artillery are allowed |
| `vg_mode_ft_teamdamage` | `-1` | -1..1 | damage between team mates: -1 follow `g_friendlyFire`, 0 never, 1 always |
| `vg_mode_ft_cleanup` | `1` | 0/1 | 1 = remove mines, dynamite, satchels, smoke and pending strikes at every round start |
| `vg_mode_ft_xp_thaw` | `3` | 0..100 | XP for each thawer when a thaw completes |
| `vg_mode_ft_xp_win` | `10` | 0..100 | XP for each member of the team that wins the round |
| `vg_mode_ft_xp_survive` | `5` | 0..100 | extra XP for each winner still standing at the end of the round |
| `vg_mode_ft_tint` | `1` | 0/1 | 1 = frozen players get the ice look |
| `vg_mode_ft_markers` | `1` | 0/1 | 1 = every class sees frozen team mates (sprite and command map), not only medics |
| `vg_mode_ft_weapon` | `class` | word | loadout: `class` or a weapon-war word (`smg`, `pistol`, `rifle`, ...; the same words as `vg_mode_lms_weapon`); a typo or an unknown word means `class`, `venom` is refused without its assets |

> With `vg_mode_ft_maptime 0`, `vg_mode_ft_rounds 0` **and**
> `vg_mode_ft_wins 0` the map has no ending condition at all; the
> framework then keeps the map's own timelimit and warns the operator
> (as with the other modes). Either limit alone ends the map: the mode
> reports `rounds` to the framework as its round limit, or `wins` when
> `rounds` is 0 (hook `mapClock`). The config builder warns about the
> same combination (rule `vg-mode-ft-maptime-needs-limit`).

Only these are registered. The ideas for later phases (rolling rounds,
a ranged "thaw beam", shattering frozen bodies, revealing the last one
standing, an objective hybrid) get their cvars when they land, so no
admin sets a switch that does nothing.

**Client cvars** (archived, per player):

| Cvar | Default | Meaning |
|---|---|---|
| `cg_vgFtHud` | `7` | bits: 1 thaw bar (frozen player and thawers), 2 frost veil and frozen text (with the auto-thaw countdown, the sudden-death note and the orbit hint), 4 team line and the red sudden-death line; 0 = none (other bits are ignored, a negative value is 0) |
| `cg_vgFtCam` | `1` | while frozen: 0 = body view, 1 = orbit around the own body (when the server allows it, `vg_mode_ft_frozenview` ≥ 1) |

`cg_vgModeHud 0` hides the shared mode line, the intermission bar and
Freeze Tag's team line (like every mode's own line), but not the ice
tint, the thaw bar, the frost veil or the frozen text (those are
gameplay information).

**Defaults the owner set or accepted** (2026-12-13; all of them are
cvars and can be changed per server or per map):

| Question | Default | Why |
|---|---|---|
| Medic syringe | boost +50 % per jab (`_syringe 2`) | medics stay useful, everybody still rescues; instant would make medics mandatory |
| Objectives | off (rounds decide the map) | an objective hybrid is a separate design for a later phase |
| Balance | full-reset rounds (everybody respawns each round) | rolling rounds (only the frozen team respawns) are a later option |
| Thaw time / radius | 3000 ms / 100 units | between the genre's 2 and 3 s; ET moves slower than Quake |
| Stacking / cap / decay | +50 % per thawer, max 3 / 33 % per second | rewards team pushes; a short break does not lose everything |
| Line of sight | required | no thawing through floors and walls |
| Auto-thaw | 90 s | nobody stays a hostage for a whole round |
| Sudden death / round time | 60 s / 300 s | rounds always end |
| Clock winner | more players standing | rewards the team that played better |
| Health / protection after a thaw | 100 % / 2 s, ends when firing | thawed players are not instant victims; no protected sniping |
| Thaw position | at the body | ET revive feel; keeps the fight local |
| Damage to frozen bodies | none (immune) | no gib exploits; keeps the comeback alive |
| Hazard | moved frozen to the team spawn after 3 s | the team never loses an unreachable member |
| Late join | wait for the next round | no free mid-round spawns |
| Frozen view | orbit allowed (client default on) | fixes "staring at the floor" at no network cost |
| Mines / strikes | off / on | mines are the cheapest bait trap; strikes are visible counter-play |
| Loadout | class | ET identity |
| XP | thaw 3, win 10, survive 5 | in line with Last Man Standing (kill 2 / win 10 / survive 5) |
| Map time | -1 (the map's timelimit) | framework convention; admins opt in to 0 |
| Rounds / wins | 9 / 5 (best of 9) | the first team to 5 round wins takes the map; a clear result without a long tail |
| Sounds | stock only (death sound on freeze, revive sound on thaw) | no new assets; works on 2.60b |

**What players see** (English and German):

- The shared round line `Freeze Tag  round 3 of 9  Axis 2 : 1 Allies
  4:12` and below it the team line `Axis 4/6 standing   Allies 2/6
  standing` (German `Achse 4/6 stehen   Alliierte 2/6 stehen`); in
  sudden death, red: `SUDDEN DEATH: no more thawing`.
- A light-blue **thaw bar** under the crosshair: `Thawing 45%` for the
  frozen player, `Thawing <name> 45%` for each thawer.
- While frozen: a light frost veil and `You are FROZEN - a team mate
  must stand next to you` with `thaws by itself in 0:42` (in sudden death
  the note that nobody thaws any more; with the orbit camera the hint
  `mouse: turn the camera, wheel: zoom`). The stock "waiting for a
  medic / Press JUMP / Deploying in" text is hidden while frozen. The
  thaw bar and the frozen text show only while the round is played; in
  the round banner only the orbit hint stays.
- While the expanded command map is open, the centred mode lines, the
  round banner and the thaw bar move into the free strip left of the map
  (shared mode HUD, every mode); with the map closed nothing moves.
- **Ice tint:** frozen players are drawn a second time in pale ice blue
  (shader `vanguard/frozentint`, a multiplied pass) plus a faint
  breathing frost shimmer (`vanguard/frozenshimmer`, additive), both in
  `etmain/scripts/vanguard_freezetag.shader`: the Zombie tint's
  technique, only `$whiteimage` and Quake-3-era stages, so ET 2.60b
  draws it too. No game model is edited. `_tint 0` switches it off.
- **Pose:** a frozen body lies still: it holds the last frame of its
  fall instead of ET's wounded idle animation (the stock "fallen" loop
  sits the body up and raises an arm every few seconds, which looked
  wrong on an ice body; rig finding on c8f3761). The thaw plays the
  normal stand-up. cgame only (`cg_vg_freezetag.c`), with or without
  `_tint`; stock wounded bodies outside Freeze Tag are unchanged.
- **Markers:** the stock revive sprite above frozen team mates and the
  command map icon are shown to **every class** (`_markers 1`), not only
  to medics, also for team mates outside the view (PVS) and outside the
  fireteam.
- Centre prints: the countdown ("round N starts in S seconds - freeze
  every enemy, thaw your team mates"), "FIGHT! Stand next to a frozen
  team mate to thaw him", "You are FROZEN", "Thawed by <name>", the team
  feed "<name> thawed <name>", "<name> is the last one standing!" and
  the sudden-death warning.
- The round banner uses the shared texts ("THE AXIS WIN THE ROUND",
  "DRAW") with a sub-line for the reason: "all Allies frozen" / "all Axis
  frozen", "both teams frozen at once" (a draw) or "time is up: Axis 3 :
  2 Allies standing" (clock end). The intermission bar: "Freeze Tag: the
  Axis win the map  5 : 3".
- The HUD reads CS_VG_FUN key `vgf` (`bg_vg_freezetag.h`: standing and
  total players per team, the sudden-death start, the server's look
  flags, the last round's reason and one character per client slot:
  `-` not in the round, `a` alive, `f` frozen, `o` out) and the
  playerState (`STAT_VG_FT` = thaw progress, `STAT_VG_FT_AUX` = auto-thaw
  seconds or the thawed body, the `STAT_PS_FLAGS` bit `STAT_VG_FT_FROZEN`).
  The key changes only on events (freeze, thaw, join, leave, phase), so
  there is no per-frame configstring traffic.

**games.log**

```
VG_FT: begin thawtime=3000 radius=100 stack=50 decay=33 autothaw=90 syringe=2 roundtime=300 suddendeath=60 rounds=9 wins=5
VG_FT: round=2 cleanup removed=3
VG_FT: round=1 start axis=6 allies=6
VG_FT: round=1 freeze victim=5 attacker=3 mod=8 t=26
VG_FT: round=1 thaw client=5 how=team|syringe|auto|hazard|admin by=2,7 frozenms=14020 t=40
VG_FT: round=1 hazard client=5 action=move|thaw t=31
VG_FT: round=1 suddendeath t=240
VG_FT: round=1 lastone client=4 team=axis|allies t=251
VG_FT: round=1 left client=7
VG_FT: round=1 end winner=axis|allies|draw|none reason=frozen|wiped|time|maptime|abort axisleft=3 alliesleft=0 duration=94 axiswins=1 allieswins=0
VG_FT: round=1 score client=2 freezes=3 thaws=2 frozen=1 xp=16
VG_FT: wins=5 reached, map ends
VG_FT: rounds=9 reached, map ends
Exit: Freeze Tag win limit reached.
Exit: Freeze Tag round limit reached.
VG_FT: stop rounds=7 axiswins=5 allieswins=2 draws=0
VG_Mode: mode=freezetag rounds=7 axiswins=5 allieswins=2 winner=axis freezes=88 thaws=41 autothaws=6 syringethaws=9 draws=0
```

- `t` / `duration` are seconds into the round, `frozenms` how long the
  body was frozen; `client`, `victim`, `attacker`, `by` are slot numbers
  (map them to GUID hashes through the `VG_Player:` lines; never a
  name). `attacker=-1` = the world or the player himself; `by=-` = no
  thawer (auto-thaw, hazard).
- `how`: `team` (team mates stood next to the body), `syringe` (a
  medic's jab completed or forced it), `auto` (`_autothaw`), `hazard`
  (`_hazard 1`), `admin` (the dev-only rcon helper).
- `end`: `reason` `frozen` (a team had nobody standing), `wiped` (both
  in the same frame, a draw), `time` (round clock), `maptime` (the
  map's timelimit), `abort` (too few players, `!mode restart`);
  `axisleft` / `alliesleft` players standing at the end.
- `cleanup`: at a round start (`_cleanup 1`), how many landmines,
  dynamite, satchels, smoke and pending strikes were removed (only
  logged when there was something).
- `wins=N reached` / `rounds=N reached`: the map-end limit that ended
  the map (after that round's banner); the stock `Exit:` line names the
  same limit (`win limit` / `round limit`).
- `score`: one line per participant and round: freezes he caused,
  thaws he helped, times he was frozen, XP the mode gave him.
- `VG_Mode`: the map's `freezes`, `thaws` (all kinds), `autothaws`,
  `syringethaws` and `draws`.

**Bots** (Omni-bot): bots freeze and count like humans (the freeze is
ET's wounded state). Medic bots get the stock revive goal for frozen
team mates (`Bot_AddFallenTeammateGoals`), walk to them and thaw them by
standing there (their jab boosts the bar); the thaw ends the goal
(`Bot_Event_Revived`). Non-medic
bots thaw only when they happen to pass a body: their stock goals know
no "thaw" (a thaw goal for every class is planned for a later phase).
Bots may shoot at frozen enemies; the bodies take no damage. Team
balancing works between rounds, as in Last Man Standing.

**Not in this version** (ideas for later phases): rolling rounds (only
the frozen team respawns), a ranged thaw beam (hold +activate and aim),
shattering frozen bodies, following living team mates while frozen,
revealing the last one standing on the enemy command map, a thaw goal
for non-medic bots, own sounds, an objective hybrid (objectives win
rounds, thaws replace respawn waves) and website stats.

**Code:** rules and contract `src/game/bg_vg_freezetag.{c,h}` (unit test
`tests/freezetag/`, which also drives rounds through the reused LMS
machine), glue `src/game/g_vg_mode_freezetag.c` (with the framework hooks
`holdDown` and `reviveRule`), HUD, ice tint, markers and orbit camera
`src/cgame/cg_vg_freezetag.c`, shader `etmain/scripts/vanguard_freezetag.shader`.

## Blueprint

`vg_mode blueprint` (or `!mode blueprint`, `/callvote mode blueprint`,
ESC → VOTE → MISC → GAME MODE → BLUEPRINT, the admin FUN page's
BLUEPRINT button, or `vg_mode blueprint` in a map's `.vgfun`). Fun
servers only: on a cup server (`vg_fun 0`) the cvar does nothing,
`!mode` answers "this is a cup server" and the vote is refused. Since
v0.25.0. It never runs under
the stock Last Man Standing gametype (`VG_MODE_F_NO_LMS`) and, in this
version, not under the Stopwatch gametype either ("Blueprint has its own
stopwatch variant": ET's stopwatch would replay the map with swapped
teams after the race ended it; the mode's own stopwatch variant comes in
a later phase). Our own rules (clean-room): building as the way to win
and capture-and-carry are generic genre mechanics; rules, names, texts
and code are our own, and the look uses only stock W:ET models, shaders
and sounds from `pak0.pk3` (nothing edited, nothing shipped, nothing of
another game or mod). Design: the Blueprint concept of 2026-12-13.

**The idea.** In most shooters you win by destroying; in Blueprint you
win by **building**. Both teams race to build the same structure in
stages (**Frame → Walls → Power coupling → Antenna → Power-on**) at their
own **build site**. Every stage costs **salvage**, and salvage comes
from one contested place in the middle, the **Foundry** (kills drop a
little too). Players carry it on foot from the Foundry to their site; a
carrier who dies drops it, and anybody can pick it up. An enemy satchel
or dynamite knocks a site back **exactly one stage**, never to zero.
When all build stages stand, an engineer arms the **power-on**: if it
survives a 30-second countdown, that team wins at once. Otherwise the
clock decides. Every class has a headline job with ET's own tools:
engineers build (pliers), field ops supply the site (ammo packs) and
close the centre with strikes, medics save a carrier's salvage by
reviving him, covert ops sneak in to sabotage, soldiers hold the
Foundry.

**The race.**

1. **No layout:** a map needs a Foundry and two build sites
   (`blueprint/<map>.vgbp`, see [Layouts](#blueprint-layouts) below).
   Without one, `_nosites 1` (default) plays the normal objective game and
   tells the players once ("this map has no build sites yet - playing the
   normal game (admins: /vg_bp_place)"); admins can place the layout in
   game and start the race with `!mode restart`. `_nosites 0` waits
   instead. A **vote** for Blueprint on such a map is refused at once
   ("Blueprint needs build sites on this map: admins place them with
   /vg_bp_place"); `!mode blueprint` is allowed (with a warning), so an
   admin can select the mode and then place.
2. **Wait** until `_minplayers` (2, bots count) are on Axis / Allies
   **and each team has at least one player**.
3. **Prep** (`_preptime`, 15 s): everybody respawns at the team base and
   nobody can hurt anybody. Players are **held in place** until the race
   starts: no walking, jumping or shooting, but looking around, choosing
   a class or weapon and the limbo menu work; joiners and respawns during
   the countdown are held too, bots as well. Why: on railgun the walk
   from a base to the Foundry takes 12-13 s, so with free movement both
   teams stood at the Foundry when the race began and every race opened
   with a brawl and a burst of kill drops (rig, v0.25.0). Held at
   the base, both teams set off together over the distances the layout
   check balances. Both sites go back to level 0, the banks to 0,
   the Foundry to neutral with an empty stock, and every salvage pile is
   removed. With `_cleanup 1` leftover landmines, dynamite, satchels,
   smoke and pending air / artillery strikes are removed too. The HUD
   shows where the Foundry and both sites are.
4. **Race** (`_roundtime`, 1200 s = 20 minutes): take the Foundry, haul
   salvage, build.
5. **Power-on:** a team whose power-up countdown completes **wins at
   once**.
6. **Clock end:** with no power-up running, the tiebreak decides (below).
   A power-up still running gets **overtime** (`_overtime 1`): the race
   waits until it completes (that team wins) or is sabotaged (then the
   tiebreak decides). The **map clock** (`_maptime` N, or the map's own
   timelimit with -1) is hard: when it runs out, the race ends by the
   tiebreak at once, even during a power-up (no overtime: the map is
   over; the log says `reason=stages`, `salvage` or `hold`).
7. **Banner** (`_endtime`, 10 s) with the winner, the reason and the
   victory camera on the winning site, then the next prep or the map end.
8. **Map end:** after `_rounds` races (1), or as soon as a team has
   `_wins` race wins (0 = off). `_maptime 0` (default): no map clock while
   the mode runs, the race ends the map. Why 0 and not the framework's
   usual -1: the race has its own 20-minute clock, and a 30-minute map
   timelimit around it only cuts it short (the same reasoning as Hide 'n
   Seek). With `_maptime 0` **and** `_rounds 0` **and** `_wins 0` the map
   would never end, so the framework keeps the map's timelimit and warns
   (see [Map time](#map-time-v0220)).

**The Foundry.**

- A round zone (a cylinder: radius from the layout, default
  `_foundryradius` 320 units, height `_zoneheight` 192 from its floor).
- A player **counts** inside it when they are on Axis / Allies, alive
  (not wounded), not in limbo and **not disguised**. Why not disguised: the
  capture meter would move with no visible enemy and give the covert op
  away; a disguise is for sneaking, not for capturing.
- **Capture meter** from Axis (-100 %) to Allies (+100 %). Only Axis
  inside: it moves towards Axis, a full swing from neutral in
  `_capturetime` (6 s), so flipping an enemy Foundry takes 12 s. Only
  Allies: the other way. Both inside: **contested**, the meter stands
  still. More players do **not** capture faster (no zerg capping, and
  simple for bots). Nobody inside: the meter drifts back towards the
  current owner by `_capturedecay` (10 %) per second.
- **Owner:** a team owns the Foundry when the meter reaches its side and
  loses it when the meter crosses the middle. The owner keeps it while
  nobody is inside: holding is rewarded, standing on it is not required.
- **Production:** while it is owned and no enemy of the owner stands in
  it (`_contestpause 1`), the Foundry adds 1 salvage to its **stock**
  every `_tick` (10 s), up to `_stockmax` (6). At the cap the timer stops.
  The stock belongs to the Foundry, not to a team: whoever captures it
  takes over a full stock.
- **Taking salvage:** every player of the **owner** team who counts as
  inside takes 1 salvage from the stock every `_pickupms` (750 ms) until
  they carry `_carry` (3). Several players are served in turn. The other
  team can never take from the stock.
- **Hold time** (the third tiebreak) counts how long each team owned the
  Foundry.
- **Catch-up:** when the Foundry's owner has fewer completed stages than
  the other team, its Foundry runs faster: +`_catchup` (25 %) per stage
  behind, at most `_catchupmax` (75 %). It only helps a trailing team
  that **holds the centre**, so it never rewards hiding at the own site;
  kill drops and building are not boosted. The HUD shows "+50%" at the
  Foundry, and the team gets "Catch-up: your Foundry produces +50%".

**Salvage, carrying, drops.**

- A player carries 0 to `_carry` (3) salvage. Carrying does not change
  the speed (`_carryspeed` 100 %; another value is predicted on the
  client, like Juggernaut's speed). Everybody sees a small crate on a
  carrier's back (`_carriervisible 2`; 1 = only team mates, 0 = nobody).
- **Delivery:** a carrier who walks into the **own** build site hands over
  everything at once into the team's **bank**.
- **Downed carrier:** a wounded carrier keeps the salvage on the body.
  **A revive keeps it** ("Your salvage is safe", the medic gets
  `_xp_save`). When the body goes to limbo (tap-out, respawn time, gib)
  the salvage **drops as one pile** at the body.
- **Kill drop:** a kill of an enemy (not a team kill, a suicide or a
  world death) drops `_killdrop` (1) extra salvage at the victim's body,
  but only when the victim had been alive for at least `_killdropprot`
  (5) seconds, so killing fresh spawns earns nothing. **Which** kills
  drop is `_killdropmode`:
  - **2 = catch-up (default):** only a kill of a player whose team
    **leads in stages** (more completed stages than the killer's team)
    drops. Equal stages (also 0:0 at the race start) drop nothing. The
    team behind fights its way back; the leader has to win the Foundry.
    The killer and the victim get a feed line ("Catch-up salvage ..."),
    and the race start says the rule in the chat.
  - **1 = every kill:** every enemy kill drops (the first Blueprint rule).
  - **0 = off:** no kill drops; salvage comes only from the Foundry.

  Why catch-up is the default (balance pass on the rig, v0.25.0):
  with every kill dropping, kill drops were 70-85 % of all new salvage
  and races ended after 3-6 minutes whatever the stage costs were
  (longer races only meant more fighting and more drops), so the Foundry
  hardly mattered. With no kill drops the races reached the 8-16 minute
  target, but the trailing team had no way back.
- **Piles** are small spinning, bobbing crates (like the dog tags).
  **Anybody** who touches one takes as much as they can carry: team mates
  recover it, enemies steal it. A pile disappears after `_droplife` (30
  s); at most `_dropmax` (24) piles exist, the oldest goes first. A pile
  that would land where nobody can get it (the void, lava, slime, deep
  water, a death zone) goes back to the Foundry stock instead (up to
  `_stockmax`).
- **Leaving:** a disconnect, a team change or a move to the spectators
  drops the carried salvage as a pile where the player was.
- **Carry timeout:** a carrier who does not deliver within
  `_carrytimeout` (120 s) drops it at their feet ("You held the salvage
  too long - it dropped").
- **`/vg_bp_drop`** drops your salvage as a pile at your feet, to hand it
  to a faster team mate (1 s cooldown).

**Build sites and building.**

- One site per team, a cylinder (radius from the layout, default
  `_siteradius` 192, height `_zoneheight`) with a facing for its models.
- A site has a **level** (completed stages, 0 to 4 with the default five
  stages), a **bank** of salvage and the **progress** of the next stage.
- **Cost** of build stage k = `_cost` + (k-1) × `_coststep`: 3, 4, 5, 6
  salvage. The power-on costs `_powercost` (0).
- **Build time** for one engineer = `_buildtime` + (k-1) × `_buildstep`:
  10, 12, 14, 16 s; arming the power-on takes `_powerbuild` (5 s).
- **Who builds:** an **engineer** of the site's team who stands inside the
  own site, is alive and holds **fire with the pliers**. Aiming at the
  models is not needed. Stock pliers targets win first: an engineer who
  aims at a landmine, a satchel or dynamite in reach still arms or defuses
  it.
- **Salvage first:** a stage can be built only while the bank holds its
  cost. The cost is paid when the stage **completes**, so nothing needs a
  refund when a builder dies or a sabotage wipes the progress.
- **Several engineers:** each further builder adds `_buildstack` (50 %)
  speed, up to `_buildmax` (3) builders.
- **Charge:** building uses the engineer's charge bar like stock
  construction: a whole stage at one-builder speed costs `_chargecost`
  (50 %) of a full bar, shared between the builders; the engineer skill
  that makes construction cheaper applies, and the map's own command post
  (faster charge) helps. An engineer with an empty bar stops counting
  until it refills ("Charge empty").
- **Progress stays** while nobody builds (`_builddecay` 0 %/s).
- **Feedback:** ET's own construction feel: the pliers icon with the
  progress bar under the crosshair, the construction sound, and the next
  stage's models drawn with the stock "under construction" look until
  they complete.

**Supply (field ops).** An **ammo pack** thrown by a field op of the
site's team that lands inside the own site is **absorbed**: the site is
"supplied" for `_supplytime` (15 s) more, up to `_supplycap` (45 s) in
total, and builds `_supplyboost` (+50 %) faster meanwhile. The pack costs
the field op's normal charge. Enemy packs stay ordinary ammo packs.

**Sabotage.**

- **Tools:** an **enemy satchel** (covert ops, `_satchel 1`) or **enemy
  dynamite** (engineers, `_dynamite 1`, owner decision) that **explodes**
  inside a site (plus `_sabotagemargin`, 32 units). Grenades, rifle
  grenades, panzer, mortar, air strikes, artillery and landmines never
  sabotage: sabotage is an infiltration, not spam from afar. Your own
  team's explosives never touch your own site.
- **Effect** of one explosion:
  - the site is shielded (a sabotage less than `_sabotagecd`, 30 s, ago):
    nothing ("Shielded - this build site was just sabotaged");
  - level above `_sabotagefloor` (0): **one stage less** (`_knockdown`
    1), and the work in progress, a running power-up included, is wiped;
  - level at the floor but work in progress (or a power-up running): only
    that work is wiped;
  - nothing built and nothing in progress: nothing happens (and no
    shield).
- **Shield:** after a successful sabotage the site cannot be sabotaged
  for `_sabotagecd` (30 s), a rebuild window for the defenders. **Starting
  a power-up ends the own shield**, so no team can power up under it.
- **Dynamite** planted and armed in a site is announced to both teams
  ("Dynamite planted at the Allied build site!", with ET's voice line);
  defusing is ET's stock defuse ("Dynamite defused at the Axis build
  site"). Satchels are not announced: stealth is the covert's job.

**Power-on and winning.**

- When all build stages stand, an engineer **arms** the power-on like a
  stage (`_powerbuild`, 5 s, no salvage with `_powercost 0`).
- Then the **power-up countdown** (`_powertime`, 30 s, owner decision)
  runs on its own: both teams get a centre print and a voice line, the
  site's radar dish turns and its light pulses, and the HUD shows
  "ALLIES POWERING UP 0:23" to everybody. The enemy has 30 seconds to
  sabotage it.
- The countdown completes: that team **wins the race at once**. A
  sabotage during the countdown wipes it and takes one stage (the
  antenna).
- **Only a satchel stops a running countdown** (known item, v0.25.0):
  stock dynamite has a 30 s fuse, as long as the default countdown, so
  dynamite planted after the arming explodes after the race is already
  won (the explosion no longer counts once the race is over). Dynamite
  only stops a power-up when it was planted before the arming. Whether
  the countdown gets longer (e.g. 40 s) or Blueprint gets a shorter fuse
  is an open question for the owner's dev6 tests, decided before the
  stable v0.25.0 together with the measured interruption rate.
- `_powertime 0`: completing the arm wins at once (the original pitch's
  "instant win").
- Two power-ups completing in the same server frame: the one that started
  first wins; the same start is a draw (practically impossible).

**Clock end and tiebreak.** At the end of `_roundtime` with no power-up
running: **more completed stages** wins (a running or armed power-up is
not a stage); equal → **more salvage in the bank**; equal → **longer
Foundry hold time**; equal → a **draw**. A running power-up gets overtime
(`_overtime 1`, at most `_powertime`). The map's own timelimit during a
race (with `_maptime` -1 or N) ends it the same way.

**Spawning and respawn.**

- `_spawns 1`: everybody spawns at their **team base** (the layout's base
  anchor: the stock spawn points within `_spawnradius`, 800 units, of it,
  or the layout's own `spawn` lines), never at the map's forward flags.
  Why: stock maps put forward spawns in the middle (oasis gives the Axis a
  spawn in the Old City); whoever held such a flag would spawn on the
  Foundry. When no point of the pool is free, the stock spawn is used.
  The map's flags keep working otherwise (scripts, announcements).
- `_respawn 10`: a downed player respawns 10 s after going down unless a
  medic revives them first (`-1` = the map's reinforcement waves, `0` = at
  once). Why per player: stock wave times differ per team on most maps,
  which is unfair in a symmetric race, and a fixed delay keeps a real
  revive window for "the medic saves the salvage". The limbo screen
  shows the mode's countdown. A revive is not a spawn: the revived player
  stays where they are.

**Loadout, combat, XP.**

- The class loadout (`_weapon class`) or a weapon-war word; a weapon war
  **always adds the class tools** (pliers, dynamite, satchel, ammo and
  health packs), because the mode cannot be played without them.
  Landmines stay (`_mines 1`, ET's own site defence; the stock team mine
  limits apply). Air strikes and artillery stay (`_airstrikes 1`: the
  field op's way to close the centre). Team damage follows
  `g_friendlyFire`. The stock kill XP stays.
- **XP** on top of the stock XP: `_xp_build` (5) per completed stage for
  every engineer who built at least 20 % of it (construction);
  `_xp_haul` (1) per delivered salvage (battle sense); `_xp_sabotage` (5)
  to the saboteur (construction for dynamite, covert ops for a satchel);
  `_xp_capture` (3) to each capturer inside when the Foundry is taken
  (battle sense); `_xp_save` (3) to the medic who revives a carrier (first
  aid); `_xp_win` (10) to every member of the winning team (battle sense).

**Teams and objectives.** Joining and switching teams follow the stock
rules; a switch drops the carried salvage. Map objectives keep working
but **cannot end the map** (like every mode). Doors, walls and the map's
own constructibles keep their state between races (ET cannot reset them
without a map restart); the map's own command post still speeds up the
team's charge bar, which helps building. Dog tags (`vg_fun_dogtags`) can
run at the same time; both drop on kills, so admins may want them off
on Blueprint maps (`vg_fun_dogtags 0` in the map's `.vgfun`).

### Blueprint layouts

**The layout file.** Where the Foundry and the sites are is stored per
map in `blueprint/<map>.vgbp`, read from `fs_homepath` first and then
from the pk3s, like Trickjump's courses: the mod pk3 ships curated
layouts, a mapper can ship one in the map's pk3, and a layout an admin
places in game (written to `fs_homepath`) overrides both. Plain text,
integers only, one item per line, `//` or `#` comments, CRLF line ends
are fine:

```
// VanguardMod Blueprint layout for oasis (vgbp 1)
// foundry x y z radius | site axis|allies x y z yaw radius | base axis|allies x y z
// spawn axis|allies x y z yaw (optional, max 16 per team) | camera axis|allies x y z pitch yaw (optional)
foundry 3500 6300 -230 320
site axis 6594 5200 -395 200 192
site allies 1900 3600 -480 30 192
base axis 7592 4092 -390
base allies 796 2398 -501
camera axis 6300 4950 -250 15 40
```

- `foundry` and both `site` lines are required; without them the map has
  no layout (`ok=0` in the log). `base` lines are needed for `_spawns 1`
  (without them the stock spawns are used and the log warns). `spawn` and
  `camera` lines are optional.
- An unknown or broken line is counted (`bad=N` in the log) and skipped,
  never fatal: coordinates beyond ±65535, a radius outside its cvar
  range, a 17th spawn line of a team. A later line of the same item
  (`site axis` twice) replaces the earlier one.
- Lines of later phases (`site shared`, further `foundry` lines,
  `flag <scriptname> lock`, at most 8) are kept as they are and written
  back when the file is saved, but not used yet, so a newer file still
  loads and an admin's placement does not lose them.
- When the server writes the file it uses a fixed order (foundry, sites,
  bases, spawns, cameras, kept lines) with a short header.
- The **layout hash** (8 hex digits, FNV-1a over the items in the fixed
  order, so a hand-written file in another line order gives the same hash;
  only the order of a team's spawn lines and of the kept lines counts) is
  written into the `VG_BP:` log lines, so race results can be told apart
  per layout version.

**Shipped layouts** (stock maps, so every client has them, no download,
and Omni-bot has waypoints for them): **oasis**, **radar**, **railgun**
and **goldrush**, made and timed on the test rig (paths from both bases
to the Foundry and to both sites within 15 % of each other, models clear
of walls, two ways into the Foundry, no scripted vehicle route through a
zone). Any other map can get a layout in a few minutes with the placement
tool.

The four files are in `etmain/blueprint/` of the source tree and in the
mod's pk3; a file of the same name in the server's home path
(`<fs_homepath>/vanguard/blueprint/`) wins, so an admin's own placement
replaces a shipped one without touching the pk3. They were placed with
`/vg_bp_place` on the test rig (12 Omni-bots, 6 v 6, default cvars) and
timed from a rig-only position trace: base to Foundry (a fresh spawn
until the first moment inside the Foundry zone), Foundry to the own site
(the last moment in the Foundry zone before a delivery) and base to the
enemy site. The numbers are the 25th percentile of all bot runs in
seconds, so one lucky or lost run does not move them; the protocol asks
for 15 % at most between the teams.

| Map | Layout | Foundry | Base to Foundry (Axis / Allies) | Foundry to own site | Notes |
|---|---|---|---|---|---|
| railgun | `55ea365d` | north rail yard between the tracks and the crane (r 320) | 13.9 / 15.2 s (8.5 %) | 7.9 / 7.8 s (1.3 %) | 15 explicit spawn points per team: the map script removes the stock spawns near the bases |
| goldrush | `9a74dfe6` | town square south-west of the church (r 288, off the truck route) | 16.1 / 18.0 s (10.8 %) | 10.8 / 12.2 s (11.1 %) | the Axis site sits in the bank's front yard, the Allied site on the north-west road loop (the stock "Truck Path" spot is on the truck route) |
| oasis | `ee3aee12` | the open square at the south edge of the Old City (r 320) | 30.9 / 26.6 s (13.9 %) | 23.4 / 21.9 s (6.4 %) | the first spot sat right above a tunnel and the bots gathered in the tunnel below it, so the Foundry moved north into the open square (three ways in) |
| radar | `86a24e91` | the valley road west of the central hill (r 320) | 21.6 / 26.8 s (19.4 %) | 12.6 / 20.6 s | **known item**: the straight lines differ by 4 %, but the Allied bots walk round the Forward Bunker; to be looked at again before the stable release |

Races with bots on these layouts ran 8 to 20 minutes (most 9 to 16).

**Known item, radar:** its Foundry sits at (-1136, 979), radius 320.
In straight line both bases are within 4 % of it, but bots from the
Allied base need about 18-19 % longer to get there than bots from the
Axis base (21.6 / 26.8 s in the table above; 18.5 % in an earlier run). Their route runs through the Forward Bunker, and a Foundry further
north would sit inside the bunker. That is over the 15 % rule; radar
ships with it in v0.25.0 and is looked at again with data from real
games before the stable v0.25.0.

**Placing a layout in game.** Admins with the permission `mode` (letter
`g`, the one `!mode` needs; referees too) place the layout while
Blueprint is selected, in any phase (also when the map has no layout
yet). Every change writes the file at once (temporary file + rename, so a
crash never leaves half a file) and runs the check below. The commands
are English on every client; the answers come in the player's language.

| Command | What |
|---|---|
| `/vg_bp_place foundry [radius]` | the Foundry, centred at your feet (radius default `_foundryradius`) |
| `/vg_bp_place site axis\|allies [radius]` | a team's build site at your feet; the models face where you look (radius default `_siteradius`) |
| `/vg_bp_place base axis\|allies` | the team's base anchor (centre of its spawn pool) at your feet |
| `/vg_bp_place spawn axis\|allies` | an extra spawn point at your position and view (at most 16 per team), for maps without usable stock spawns near the base |
| `/vg_bp_place spawn axis\|allies clear` | remove that team's extra spawn points |
| `/vg_bp_place camera axis\|allies` | the victory camera for that team's site: your eye position and view |
| `/vg_bp_place del foundry\|site <team>\|base <team>\|camera <team>\|all` | remove items |
| `/vg_bp_place list` | the layout of this map |
| `/vg_bp_place reload` | read the file again (after editing it by hand) |
| `/vg_bp_place check` | run the check (below) without changing anything |
| `... force` | needed while a race runs: the change **aborts the race** (no winner) and the mode waits for players again; without `force` the command is refused and says so |

Placing an item that exists moves it. Every placement is logged with the
admin's slot (`VG_BP: place client=0 set=site axis ...`), so a layout
change is always traceable.

**The check** (`/vg_bp_place check`, also after every placement; result
in the console and as `VG_BP: check ...` in the log) warns when:

- there is no floor under a centre (within 64 units) or less headroom than
  `_zoneheight` above it;
- a site's model footprint (about 160 × 160 × 128 units, turned with the
  site) touches a wall ("models may clip");
- a centre lies in lava, slime, deep water or a death zone;
- the straight-line distances base → Foundry, site → Foundry, base → own
  site and base → enemy site differ by more than 15 % between the teams,
  or base → own site is below 600 or above 2500 units (spawn camping vs a
  long walk);
- a team's spawn pool has fewer than 8 points, fewer than 96 entities are
  free, or fewer than 16 model slots are free.

Straight lines are only a first hint: ET's routes are winding, so the
real test is to run the routes on the map (that is how the shipped
layouts were made).

**Admin workflow for a new map:** `!mode blueprint` (the map plays the
normal game, "no build sites yet"), walk to the middle,
`/vg_bp_place foundry`, walk to each team's site spot and look where the
structure should face, `/vg_bp_place site axis` / `site allies`, stand
in each team's main spawn, `/vg_bp_place base axis` / `base allies`,
then `/vg_bp_place check` and `!mode restart`. The file lands in
`<fs_homepath>/<fs_game>/blueprint/<map>.vgbp`; copy it to other servers
or send it to us for the next release.

**Cvars** (all archived, fun-only, map-settable; the table lives in
`bg_vg_blueprint.c`, which clamps every value):

| Cvar | Default | Range | Meaning |
|---|---|---|---|
| `vg_mode_bp_rounds` | `1` | 0..20 | races per map, 0 = until the map clock |
| `vg_mode_bp_wins` | `0` | 0..20 | a team with this many race wins ends the map early, 0 = off |
| `vg_mode_bp_roundtime` | `1200` | 60..7200 s | race clock; at its end the tiebreak decides |
| `vg_mode_bp_overtime` | `1` | 0/1 | 1 = a running power-up may finish after the clock |
| `vg_mode_bp_preptime` | `15` | 3..120 s | countdown before each race (no damage) |
| `vg_mode_bp_endtime` | `10` | 3..60 s | winner banner and victory camera after each race |
| `vg_mode_bp_minplayers` | `2` | 2..64 | players on Axis / Allies needed to start, at least one per team (bots count) |
| `vg_mode_bp_maptime` | `0` | -1..1440 | map clock while the mode runs: -1 the map's timelimit, 0 none (the races end the map), N minutes ([Map time](#map-time-v0220)) |
| `vg_mode_bp_nosites` | `1` | 0/1 | map without a layout: 1 = play the normal game (admins can place), 0 = wait |
| `vg_mode_bp_respawn` | `10` | -1..60 s | respawn after going down: -1 the map's waves, 0 at once, N after N seconds unless revived |
| `vg_mode_bp_spawns` | `1` | 0/1 | 1 = everybody spawns at the team base, never at forward flags |
| `vg_mode_bp_spawnradius` | `800` | 100..4000 units | stock spawn points within this distance of the base anchor form the team's spawn pool |
| `vg_mode_bp_stages` | `5` | 2..8 | stages per structure; the last one is the power-on |
| `vg_mode_bp_cost` | `3` | 0..50 | salvage for the first stage |
| `vg_mode_bp_coststep` | `1` | 0..20 | extra salvage per further stage |
| `vg_mode_bp_buildtime` | `10` | 1..120 s | time one engineer needs for the first stage |
| `vg_mode_bp_buildstep` | `2` | 0..60 s | extra build time per further stage |
| `vg_mode_bp_buildstack` | `50` | 0..200 % | extra build speed per additional engineer |
| `vg_mode_bp_buildmax` | `3` | 1..8 | most engineers that count at once |
| `vg_mode_bp_chargecost` | `50` | 0..200 % | engineer charge one whole stage costs (shared between the builders) |
| `vg_mode_bp_builddecay` | `0` | 0..100 %/s | progress lost per second while nobody builds, 0 = kept |
| `vg_mode_bp_powerbuild` | `5` | 1..60 s | time to arm the power-on |
| `vg_mode_bp_powertime` | `30` | 0..180 s | power-up countdown that must survive, 0 = arming wins at once (owner decision: 30) |
| `vg_mode_bp_powercost` | `0` | 0..50 | salvage for the power-on |
| `vg_mode_bp_satchel` | `1` | 0/1 | 1 = an enemy satchel exploding in a site sabotages it |
| `vg_mode_bp_dynamite` | `1` | 0/1 | 1 = enemy dynamite exploding in a site sabotages it (owner decision: on) |
| `vg_mode_bp_knockdown` | `1` | 1..3 | stages one sabotage takes away |
| `vg_mode_bp_sabotagecd` | `30` | 0..300 s | shield after a sabotage (no further sabotage) |
| `vg_mode_bp_sabotagefloor` | `0` | 0..7 | stages that can never be sabotaged |
| `vg_mode_bp_sabotagemargin` | `32` | 0..256 units | extra distance around a site in which an explosion still counts |
| `vg_mode_bp_tick` | `10` | 1..120 s | the Foundry makes one salvage per this time while owned |
| `vg_mode_bp_stockmax` | `6` | 1..50 | most salvage waiting at the Foundry |
| `vg_mode_bp_capturetime` | `6` | 1..60 s | time to capture a neutral Foundry (twice that to flip an enemy one) |
| `vg_mode_bp_capturedecay` | `10` | 0..100 %/s | capture meter drift back to the owner while nobody is inside |
| `vg_mode_bp_contestpause` | `1` | 0/1 | 1 = no production while an enemy of the owner stands in the Foundry |
| `vg_mode_bp_carry` | `3` | 1..10 | most salvage one player carries |
| `vg_mode_bp_pickupms` | `750` | 100..5000 ms | time between two salvage taken from the Foundry |
| `vg_mode_bp_killdrop` | `1` | 0..5 | salvage an enemy kill drops at the body, 0 = off |
| `vg_mode_bp_killdropprot` | `5` | 0..30 s | no kill drop from a victim alive for less than this (modes 1 and 2) |
| `vg_mode_bp_killdropmode` | `2` | 0..2 | which kills drop: 0 = none, 1 = every enemy kill, 2 = catch-up (only while the victim's team leads in stages) |
| `vg_mode_bp_droplife` | `30` | 5..300 s | lifetime of a salvage pile |
| `vg_mode_bp_dropmax` | `24` | 1..64 | most piles on the map (the oldest goes first) |
| `vg_mode_bp_carrytimeout` | `120` | 0..600 s | carried salvage drops after this time without a delivery, 0 = never |
| `vg_mode_bp_carryspeed` | `100` | 50..150 % | move speed of a carrier |
| `vg_mode_bp_catchup` | `25` | 0..100 % | extra Foundry speed per stage the owner is behind |
| `vg_mode_bp_catchupmax` | `75` | 0..300 % | cap of the catch-up bonus |
| `vg_mode_bp_supplyboost` | `50` | 0..300 % | extra build speed while a site is supplied |
| `vg_mode_bp_supplytime` | `15` | 0..120 s | supply time one absorbed ammo pack adds, 0 = supply off |
| `vg_mode_bp_supplycap` | `45` | 0..300 s | most supply time a site can hold |
| `vg_mode_bp_siteradius` | `192` | 64..1024 units | radius of a placed build site |
| `vg_mode_bp_foundryradius` | `320` | 64..2048 units | radius of a placed Foundry |
| `vg_mode_bp_zoneheight` | `192` | 64..1024 units | height of site and Foundry zones above their floor |
| `vg_mode_bp_weapon` | `class` | word | loadout: `class` or a weapon-war word; the class tools are always added |
| `vg_mode_bp_mines` | `1` | 0/1 | 1 = engineers keep their landmines |
| `vg_mode_bp_airstrikes` | `1` | 0/1 | 1 = air strikes and artillery are allowed |
| `vg_mode_bp_cleanup` | `1` | 0/1 | 1 = remove mines, explosives, smoke and pending strikes at each race start |
| `vg_mode_bp_xp_build` | `5` | 0..100 | XP per stage for each engineer who built at least 20 % of it |
| `vg_mode_bp_xp_haul` | `1` | 0..20 | XP per delivered salvage |
| `vg_mode_bp_xp_sabotage` | `5` | 0..100 | XP for a successful sabotage |
| `vg_mode_bp_xp_capture` | `3` | 0..100 | XP for each capturer when the Foundry is taken |
| `vg_mode_bp_xp_save` | `3` | 0..100 | XP for a medic who revives a carrier |
| `vg_mode_bp_xp_win` | `10` | 0..100 | XP for each member of the team that wins the race |
| `vg_mode_bp_markers` | `1` | 0/1 | 1 = world markers and zone outlines are allowed |
| `vg_mode_bp_carriervisible` | `2` | 0..2 | who sees a carrier's crate: 0 nobody, 1 team mates, 2 everybody |
| `vg_mode_bp_victorycam` | `1` | 0/1 | 1 = the end-of-race camera circles the winning site |

Only these are registered. The settings of later phases (the stopwatch
variant, solid stages) get their cvars when they land, so no admin sets
a switch that does nothing.

**Client cvar** (archived, per player):

| Cvar | Default | Meaning |
|---|---|---|
| `cg_vgBpHud` | `63` | bits: 1 top bars, 2 own line (carrying, capturing, building), 4 world markers and the edge arrow, 8 zone outlines, 16 event feed and its HQ voice lines, 32 victory camera; 0 = none |

`cg_vgModeHud 0` also hides the top bars and the round banner, not the
gameplay hints (own line, markers).

**Defaults the owner set or accepted** (2026-12-14; all of them are cvars
and can be changed per server or per map):

| Question | Default | Why |
|---|---|---|
| Power-on finale | arm 5 s + 30 s defended countdown (owner decision) | ET's "dynamite planted, 30 s to defuse" tension; the losing team gets one last, visible chance. `_powertime 0` = instant win |
| Sabotage tools | satchel **and** dynamite, both exactly one stage (owner decision) | dynamite brings ET's plant / defuse duel to the site; the satchel stays the quick covert tool |
| Stopwatch variant | a later phase, fun servers only (owner decision) | every mode is fun-only; the core already supports one shared site |
| Stages | Frame, Walls, Power coupling, Antenna, Power-on | the pitch; "Blueprint" and "Foundry" stay English in German |
| Stage costs / build times | 3/4/5/6 salvage, 10/12/14/16 s, power-on free | a late knockdown hurts more; the race fits 20 minutes |
| Foundry | tick 10 s, stock cap 6, capture 6 s, player count does not matter | no zerg capping; the cap forces hauling |
| Carry / pickup | 3 / one every 0.75 s | several trips per stage |
| Kill drops | 1 per enemy kill, 5 s spawn guard, piles live 30 s, max 24 | "every kill drops something", without spawn farming |
| Shield | 30 s after a sabotage; a power-up start ends it | no endless sabotage loops, no powering up under the shield |
| Catch-up | +25 % per stage behind, max +75 %, Foundry owner only | cannot reward turtling |
| Clock / tiebreak | 20 min; stages → salvage → hold time; overtime only for a running power-up | the pitch's order, one HUD line to explain |
| Respawn / spawns | 10 s per player, base spawns forced | fair on asymmetric maps; a real revive window |
| Map without a layout | normal game, admins can place | better than a broken mode |
| Shipped maps | oasis, radar, railgun, goldrush | stock maps: every client has them, Omni-bot has waypoints |
| Visuals / sounds | stock pak0 models, the stock construction shader, stock sounds; pieces are not solid | no new art, no edits, no stuck players, bot navigation unaffected |

**What players see** (English and German):

- **Top bars:** `AXIS [■■■□□] 3/5   FOUNDRY: AXIS  stock 4   ALLIES
  [■■□□□] 2/5   12:41` (the boxes are drawn, not characters), under each
  team `salvage 4/5 - next: Antenna`, the shield (`SHIELD 0:21`), supply
  (`SUPPLIED 0:12`) and a flashing `POWERING UP 0:23` (`ready to power
  on` once only the power-on is left); the Foundry with its owner colour,
  the capture meter, `CONTESTED` (`CONTESTED - production paused` while
  `_contestpause` stops the stock) and the catch-up bonus; `OVERTIME`
  after the clock. German: `ACHSE`, `ALLIIERTE`, `Vorrat`, `Schrott 4/5 -
  nächste: Antenne`, `SCHUTZ`, `VERSORGT`, `EINSCHALTEN`, `UMKÄMPFT`,
  `VERLÄNGERUNG`.
- **Own line:** `Carrying 2/3 salvage - bring it to your build site`,
  `Capturing the Foundry 60%`, `Building: Antenna 45%`, `Not enough
  salvage: 4/5`, `Charge empty`, `Use your pliers to build: Walls` (an
  engineer in the own site who has the salvage and the charge but is not
  building yet), `The Foundry is
  contested - clear out the enemy`, at an enemy site `Enemy build site:
  plant a satchel or dynamite`, and `Shielded - this build site was just
  sabotaged`. German with a space before the percent sign (`Baue: Antenne
  45 %`).
- **World markers:** `FOUNDRY 42m`, `YOUR SITE 18m`, `ENEMY SITE`
  (spectators: `AXIS SITE`, `ALLIED SITE`), with an
  arrow at the screen edge when they are behind you (your own site while
  carrying, the Foundry otherwise). **Zone outlines** on the ground in
  team colours (the stock `railCore` shader, like Trickjump's zones).
- **The structure** grows in the world from stock models: a team-coloured
  construction flag (empty site), crates and sandbags (Frame), a sandbag
  wall with barbed wire (Walls), the command-post radio crate with a cable
  spool (Power coupling), the portable radar dish (Antenna); during the
  power-up the crate opens, the dish turns and a team-coloured light
  pulses. The next stage is drawn with ET's translucent construction look
  while it is built. The Foundry shows its owner on a flag and its stock
  as a heap of rubble that grows.
- **Event feed** and centre prints: the race start, captures ("The Axis
  captured the Foundry"), deliveries, completed stages ("Axis: Walls
  complete (2/5) - Power coupling"), sabotages ("Allies: Antenna
  sabotaged! (3/5)"), dynamite planted / defused, power-ups ("The Allies
  are powering up! 30 seconds to stop them"), aborted power-ups, supply,
  catch-up and salvage taken from an enemy pile, with ET's HQ voice lines
  for the big ones (client bit 16 switches feed and voice off together).
- **Command map:** the Foundry (owner flag), both sites, team-mate
  carriers, and a dynamite / satchel alert on a site under attack.
- **Limbo:** "Deploying in 7" from `_respawn` instead of the stock wave
  timer.
- **Scoreboard and awards:** per player built / hauled / sabotages:
  scoreboard columns `BLT HAUL SAB` (German `BAU SCHR SAB`), or one `BP`
  column where the three do not fit, the stats window (`Built`, `Hauled`,
  `Sabotages`) and the weapon-stats dump line; end-of-map awards **Master Builder** (Baumeister), **Pack Mule**
  (Packesel) and **Saboteur**.
- **Banner and intermission:** the shared round banner ("THE AXIS WIN
  THE ROUND") with the reason ("structure powered on", "4 : 3 stages at
  the time limit", "equal stages - more salvage", "equal stages and
  salvage - longer Foundry hold"); the victory camera circles the winning
  site (server `_victorycam`, client bit 32); the intermission bar reads
  "Blueprint: the Axis win the map 1 : 0 - powered on at 14:32", and the
  intermission camera looks at the winning site.
- The HUD reads the mode's own configstring (`CS_VG_MODE` = 47, key `vgb`,
  `bg_vg_blueprint.h`): race phase and clock, level / bank / next cost /
  progress / shield / power-up / supply per team, the Foundry state, one
  character per client slot for carriers, and the layout positions. It is
  rebuilt at most every 250 ms and at once on big events, and it does not
  touch `CS_VG_FUN`. Blueprint uses no playerState stat: the build bar is
  ET's own cursor hint.

**games.log**

```
VG_BP: layout map=oasis file=blueprint/oasis.vgbp source=pk3|home|none|toolarge layout=1a2b3c4d foundry=1 sites=2 bases=2 spawns=0,0 cameras=1 extra=0 bad=0 ok=1
VG_BP: nosites map=fueldump play=normal|wait
VG_BP: off gametype=stopwatch
VG_BP: check layout=1a2b3c4d floor=ok headroom=ok footprint=ok hazard=ok balance=base:4650/4747 site:3284/3138 pool=24/22 ents=412 models=180 warn=0
VG_BP: place client=0 set=site axis at=6594,5200,-395 yaw=200 radius=192 layout=5e6f7a8b
VG_BP: begin layout=1a2b3c4d stages=5 cost=3+1 buildtime=10+2 power=5+30 tick=10 stockmax=6 carry=3 killdrop=1 killdropmode=2 catchup=25/75 roundtime=1200
VG_BP: round=1 start axis=6 allies=6
VG_BP: round=1 foundry owner=axis prev=none by=3,5 t=34
VG_BP: round=1 deliver client=3 team=axis n=3 bank=7 t=61
VG_BP: round=1 drop client=5 team=allies n=2 why=limbo|death|cmd|timeout|disconnect|team at=1234,5678,-300 t=80
VG_BP: round=1 drop client=5 team=allies n=2 why=hazard at=1234,5678,-300 t=80 cause=limbo
VG_BP: round=1 killdrop victim=6 attacker=2 n=1 mode=2 stages=2:1 t=81
VG_BP: round=1 take client=2 team=axis n=2 pileteam=allies t=84
VG_BP: round=1 save medic=7 client=5 n=2 t=86
VG_BP: round=1 build team=axis stage=2 name=walls by=4:70,7:30 bank=4 dur=11 t=130
VG_BP: round=1 supply team=axis client=8 until=165 t=150
VG_BP: round=1 dynamite site=axis client=9 t=200
VG_BP: round=1 defused site=axis client=4 t=215
VG_BP: round=1 sabotage site=axis by=9 weapon=satchel|dynamite level=3->2 work=40 shield=30 t=230
VG_BP: round=1 sabotage-refused site=axis by=11 weapon=satchel|dynamite reason=shield|empty t=232
VG_BP: round=1 catchup team=allies behind=2 bonus=50 t=300
VG_BP: round=1 powerup team=axis by=4 ends=480 t=450
VG_BP: round=1 powerabort team=axis by=11 weapon=dynamite t=470
VG_BP: round=1 overtime t=1200
VG_BP: round=1 end winner=axis|allies|draw|none reason=poweron|stages|salvage|hold|draw|abort axis=5 allies=3 axisbank=2 alliesbank=6 axishold=610 allieshold=420 duration=480
VG_BP: round=1 income team=axis foundry=18 ownpiles=4 enemypiles=3 killdrops=9
VG_BP: round=1 income team=allies foundry=6 ownpiles=2 enemypiles=5 killdrops=11
VG_BP: round=1 score client=4 built=270 hauled=12 sabotages=1 captures=3 saves=1 defuses=0 xp=31
VG_BP: round=2 cleanup removed=3
VG_BP: rounds=1 reached, map ends
VG_BP: wins=2 reached, map ends
VG_BP: stop rounds=1 axiswins=1 allieswins=0 draws=0
VG_BP: warning stage pieces off: too few free model or skin indices on this map
VG_Mode: mode=blueprint rounds=1 axiswins=1 allieswins=0 winner=axis layout=1a2b3c4d stages=8 sabotages=5 hauled=61 killdrops=23 powerups=2 poweron=1
```

- `t` / `duration` are seconds since the race start; `client`, `victim`,
  `attacker`, `by`, `medic` are slot numbers (map them to GUID hashes
  through the `VG_Player:` lines; never a name).
- `layout`: the layout hash; `source`: where the file came from (`pk3` =
  shipped, `home` = placed or copied on this server, `none` = no file,
  `toolarge` = over 16 KB and ignored); `extra`: lines the parser skipped
  as unknown (a newer layout version), `bad`: broken lines.
- `nosites`: Blueprint is selected on a map without a valid layout; `play`
  says whether the normal game runs (`_nosites 1`) or the server waits for
  an admin. Logged once per map. `off gametype=stopwatch`: Blueprint was
  selected under the Stopwatch gametype and stays off (once per map).
- `drop why`: `limbo` (a downed carrier went to limbo: tap-out,
  respawn time, gib), `death` (the kill drop of an enemy kill),
  `cmd` (`/vg_bp_drop`), `timeout` (`_carrytimeout`), `disconnect`,
  `team` (team change or spectator), `hazard` (the pile would have
  landed in lava, slime, deep water, a death zone or the void and went
  back to the Foundry stock instead; `cause` is the original reason).
- `take`: a pile picked up; `pileteam` different from `team` = a steal.
- `killdrop`: a kill that dropped salvage; `mode` = `_killdropmode`
  (1 every kill, 2 catch-up), `stages` = the completed stages of the
  victim's and the killer's team at that moment (in mode 2 the first is
  always the larger one).
- `build by`: the builders with their share of the stage in percent.
- `sabotage` / `sabotage-refused` / `powerabort` `weapon`: the charge
  that went off (`satchel` or `dynamite`); a refused charge hit a site
  under its shield or one with nothing left above the floor.
- `overtime`: the race clock ran out while a power-up ran; the race goes
  on until the power-up ends or is stopped.
- `end reason`: `poweron`, `stages` / `salvage` / `hold` (the tiebreak
  key that decided), `draw`, `abort` (too few players, `!mode restart`, a
  layout change with `force`).
- `cleanup`: before each countdown the stray dynamite, satchels, mines
  and packs of the last race are removed (`round` = the coming race).
- `rounds=… reached` / `wins=… reached`: the map ends (then the `VG_Mode:`
  summary line). `warning stage pieces off`: the map has too few free
  model or skin slots for the stage models; the race still runs, the
  structure is just not drawn (the HUD still shows it).
- `income`: one line per team at the race end: how much salvage its
  players picked up in the race, by source - the Foundry stock, piles
  of the own team (a dropped load picked up again), piles of the enemy
  (steals) and kill drops (the only neutral piles). Pickups, not
  deliveries: salvage dropped again on the way counts twice.
- `score built`: per-mille stage shares summed over the race.
- Single pickups at the Foundry are not logged (too frequent); the
  `income` lines sum them per race, deliveries carry the haul stats.

**Bots** (Omni-bot): the mode registers stock Omni-bot goals for its own
entities at the race start, so no per-map bot script is needed: take the
Foundry (checkpoint), take salvage at the Foundry and from piles (flag),
deliver it at the own site (cap point), build (build), sabotage the
enemy site (plant: engineers with dynamite, covert ops with satchels) and
defuse dynamite in the own site (defuse). The game answers the bots'
questions about these entities (who controls the Foundry, can I take
salvage, am I carrying, can the site be built, can it be sabotaged).
Bots of the team that does not own the Foundry stand in its zone to
capture it (the "can I take salvage" answer is yes for them too). The
stock nav scripts of all four maps switch every goal off when they load
(`Util.DisableGoal(".*", true)` in `OnMapLoad`), which on a fresh map
load runs after the mode gave its goals; so the mode makes its fixed
goals available again for their teams every 3 s (exact-name match, only
`[A-Za-z0-9_]` names). The mode's goals get a higher priority than the
stock defaults and the map scripts' own raised goals.
During a power-up the mode adds camp goals around the powering site for
the race: `ATTACK_vgbp_<side>_raid_1..4` for the other team (rush in and
stop it), `DEFEND_vgbp_<side>_hold_1..3` for the owner (stand in the
zone) and `PLANT_vgbp_<side>_strike_1` for the other team's covert ops
(the highest priority of the mode's goals, only for a bot whose satchel
can still go off before the countdown ends; engineers are not sent, their
30-second dynamite would explode after the countdown and stop nothing);
they are removed when the power-up ends, is stopped or the race ends.
The mode's plant goals name the satchel as an allowed charge, so bot
covert ops use them too (Omni-bot's stock plant goal is dynamite-only
unless told otherwise). Outside the race (waiting, countdown, race end) every fixed goal is
off for both teams, so bots do not run off during the countdown hold.
The powering team's DEFEND goals take at most half the team (at least 2), shared
over the three spots, so the rest keep hauling and the raiders do not
meet the whole team at the site.
On the rig (the four shipped layouts, 12 Omni-bots 6 v 6, default
cvars) the bots take the Foundry, load salvage there and from piles
(their own and the enemy's), deliver it, build every stage up to the
power-up and defuse dynamite in their own site; engineers and covert ops
plant at enemy sites now and then. They also keep playing the map's own
objectives (a command post blown up mid-race), so a Blueprint race with
bots is busier than with humans. Races ran 8 to 20 minutes, most 9 to
16, with a quarter to two fifths of the winner's salvage from the Foundry.
Bot covert ops satchel enemy sites between power-ups (railgun, 6 v 6:
one stage knocked back in about 11 minutes, the covert ops still hauling
like the rest) and stop a running power-up when they get there in time:
with a 90-second test countdown and a lone defender the raiding covert op
did it in both tries. With the default 30 seconds the raiders are usually too far away
when the countdown starts (on oasis 5000 to 6000 units), so with bots
only the first team to power on still usually wins.

**Not in this version** (later phases): the stopwatch variant (one shared
site, build against defend, then swap; fun servers only, owner decision),
`/vg_bp_place auto` drafts from the map's entities, locking a forward
flag, a Foundry that moves every few minutes, solid stages (walls you can
take cover behind), bot roles and defend spots, a field-ops supply goal
for bots, own sounds, more maps (fueldump, community maps), website stats
(leaderboards Master Builder, Pack Mule, Saboteur, Foundry Lord; win
rates per layout), Lua events and an in-menu placement page.

**Code:** rules and contract `src/game/bg_vg_blueprint.{c,h}` (settings,
stage table, layout parser / writer / hash, `vgb` packer, the rules
maths; unit test `tests/blueprint/`), glue `src/game/g_vg_mode_blueprint.c`
(entities, zones, Foundry, piles, building, sabotage, power-up, spawns,
XP, logs, `/vg_bp_place`, `/vg_bp_drop`, the layout check), Omni-bot
goals and answers `src/game/g_vg_mode_blueprint_bots.{c,h}` (the header
is the whole contract between the two: a read-only view of the race and
the calls the glue makes), HUD, markers,
outlines, carrier crate, command map, victory camera
`src/cgame/cg_vg_blueprint.c`, shipped layouts `etmain/blueprint/*.vgbp`.

## Writing a new mode

1. Create `src/game/g_vg_mode_<name>.c` (SDK-free rules in
   `src/game/bg_vg_<name>.{c,h}` with a unit test, like Hide 'n Seek).
2. Fill a `static const vg_mode_def_t` (`src/game/g_vg_mode.h`): name,
   display name (`VG_N_()` msgid), optional old switch cvar, flags
   (`VG_MODE_F_NO_LMS`, `VG_MODE_F_OWNHUD`, since v0.22.0
   `VG_MODE_F_FFA` for a mode in which every player is a rival) and the
   callbacks you need
   (every one may be `NULL`): `registerCvars`, `init` (map start: wipe
   all state), `frame`, `selected` / `deselected`, the gameplay hooks
   (`preMove`, `spawnRule`, `playerDie`, `clientDisconnect`,
   `damageAllowed`, `spawnWeapons`, `canPickupWeapon`, `teamCommand`,
   `snapshotVisible`, `blocksObjectiveEnd`, `timelimit`, and since
   Zombie `damageScale` and `maxHealth`, since Trickjump `postMove`,
   since One in the Chamber `damageFinal` (after the hit region) and
   `botWeapon` (correct an Omni-bot weapon request), since v0.22.0
   `freeForAll` (free-for-all depends on a setting, LMS `_teams 0`), and
   since Freeze Tag `holdDown` (a downed player must not go to limbo: no
   tap-out, no `g_forcerespawn`, no bleed-out, `/kill` and
   `/forcetapout` refused) and `reviveRule` (the medic syringe on a
   downed team mate: `-1` stock revive, `0` refused, `1` handled by the
   mode), and since Blueprint seven world hooks (the last members):
   `pliers` (an engineer's pliers found no stock target: 1 = the mode
   used the swing, no stock "nothing to do"), `explosion` (a satchel,
   dynamite or other explosive went off at a point: the mode may react,
   the stock damage still runs), `spawnPoint` (the mode picks the spawn
   origin and angles of a player), `cursorHint` (the stock found no
   hint: the mode may show one, e.g. the construction bar with its
   progress), `botQuery` (Omni-bot's state questions about the mode's
   own goal entities: who controls it, can it be taken, is the bot
   carrying, can it be built / destroyed; the numbers are
   `VG_MODE_BOTQ_*` = `VG_BOTQ_*` in `g_etbot_interface.h`),
   `intermissionPoint` (the camera at the map end) and `voteCheck`
   (a vote or `!mode` for this mode: 0 + a reason refuses the vote;
   `!mode` only warns)), and since Team Deathmatch `objective` (the map
   script's `wm_endround`, with the team that did it), `selfkillOk`
   (`/kill` of a living player: 0 = refused) and `mapVote` (1 = vote for
   the next map in the intermission)) and the
   presentation hooks (`appendConfigstring` for private CS_VG_FUN keys,
   `roundInfo` for the shared HUD and the stats line, `addInfo`,
   `statusLine` for `!mode`, `restartRound`, `statsFields`).
3. Return it from an accessor and add the accessor to
   `s_vg_modeTable` in `src/game/g_vg_mode.c`; add the display name to
   `vg_Mode_BuiltinDisplayName` (`bg_vg_mode.c`) so cgame can show it.
4. **Every hook must be a no-op while the mode is idle.** The framework
   calls the hooks of every registered mode, so a mode that just lost
   the selection can finish its round and restore what it changed in
   its own `frame`. Use `vg_Mode_IsSelected("<name>")` for "am I on?".
5. Cvars: every number a cvar, default "off"/stock, registered through
   `vg_Fun_RegisterCvar` and read with `vg_Fun_Get*` (cup lock and map
   settings for free); add map-settable ones to the whitelist in
   `g_vg_funmap_core.c`.
6. Report the round state in `roundInfo` (`vg_mode_cs_t`: coarse phase,
   round, max rounds, phase end, round winner, round wins, MVP slot);
   the shared HUD, the intermission bar and the `VG_Mode` stats line come
   for free.
7. Texts through `vg_Tr` / `__()`, German in `assets/locale/de.po`;
   docs here, in `VG_FUN_MODE.md` and the manual; tests in `tests/`.

How the answers of several modes combine (only one is selected, but a
deselected one may still be finishing): `spawnRule` first answer that is
not "stock"; `damageAllowed`, `canPickupWeapon`, `teamCommand`,
`snapshotVisible` all must allow; `spawnWeapons` first that handled it;
`blocksObjectiveEnd` any; `damageScale`, `maxHealth`, `damageFinal` and
`botWeapon` are chained (each mode gets the previous result);
`holdDown` any (one mode holding is enough); `reviveRule` first answer
that is not "stock" (`vg_Mode_HoldDown`, `vg_Mode_ReviveRule`);
`pliers`, `spawnPoint`, `cursorHint`, `botQuery` and
`intermissionPoint` the first mode that answers; `explosion` every
mode; `voteCheck` only the mode the vote asks for (a vote for another
mode never runs it); `selfkillOk` all must allow; `objective` and
`mapVote` only the selected mode. Every hook returns "stock" while no mode runs, so
the stock paths (tap-out, syringe, `/kill`, pliers, spawn points, the
cursor hint, the intermission camera, Omni-bot's answers) stay untouched
in normal play.

**Free-for-all** (v0.22.0): only the selected mode is asked.
`VG_MODE_F_FFA` (One in the Chamber, a Lua mode with `free_for_all =
true`) or a `freeForAll` hook that answers 1 (LMS with `_teams 0`)
makes `vg_Mode_FreeForAll()` true. The stock combat code then uses
`vg_Mode_SameTeamCombat()` instead of `OnSameTeam()`: a hit on a team
mate always lands (`g_friendlyFire` is not asked), a kill is a normal
kill (`G_LogKill`, +1 score, kill XP, kill assists, headshot stats,
sprees, killer HP line), never a teamkill (no `G_LogTeamKill`, no
`team_kills`, no -3 score, no complaint prompt: `G_CheckComplaint`
refuses while it runs). The "vgm" configstring carries
`VG_MODE_CSF_FFA` so cgame's obituary says "You killed X" instead of
"You killed teammate". Team chat and the scoreboard keep the real
teams (Omni-bot's targeting no longer does, see below). Before v0.22.0 a same-team kill in these modes
was a stock teamkill (the workaround was `g_complaintlimit 0`).
Omni-bot's own voice scripts also decide "allied" by the ET team: they
answered a hit from a same-team rival with "Hold your fire!" and a
same-team kill with "Sorry" / "Oops". Since the fix in v0.24.0 the
bot interface does not send those two events (pain, killed someone) for
two different players of one team while a free-for-all mode runs
(`vg_Mode_FfaTeammate`, `g_etbot_interface.cpp`); the death event is
still sent. The Omni-bot library and its scripts are unchanged.

**Bots in free-for-all** (fix in v0.24.0): Omni-bot asks the game
"is X allied?" (`GEN_MSG_ISALLIED`) for every friend/foe decision: whom
to shoot, the line-of-fire check, and the scripts' reactions. The
interface answered "same ET team = allied", so in One in the Chamber an
Allies bot never attacked an Allies player. While a free-for-all mode
runs it now answers "not allied" for two different clients of one team
(`vg_Mode_FfaTeammate`); the world, the bot itself and non-client
entities (spawns, constructibles, a player's grenade or mine) keep the
ET-team answer. With that answer the scripts' "Hold your fire!" no
longer fires on its own, so the pain event is sent again (the bot turns
to the rival who hits it); the "killed someone" filter stays. A downed
player gets no Omni-bot revive goal in a free-for-all mode
(`Bot_AddFallenTeammateGoals`). Outside a free-for-all mode nothing
changes.

`teamCommand` answers `VG_MODE_TEAM_REFUSE` (0), `VG_MODE_TEAM_OK` (1)
or `VG_MODE_TEAM_PLACED` (2). PLACED means the mode chose the team
itself (Zombie: a joiner in the countdown is a human, during a round a
zombie); `Cmd_Team_f` then joins with force, because the stock
`g_teamForceBalance` check would refuse a team the mode makes uneven
on purpose ("The Axis has too many players").

## Lua modes

Since v0.21.0 a mode can also be a Lua script (`vg.mode.register{...}`,
reference: [LUA.md](LUA.md), manual chapter "Lua scripting"). Lua modes
are appended after the built-in modes in the same registry
(`VG_MODE_COUNT = VG_MODE_BUILTIN + vg_LuaMode_Count()`), so
`vg_mode`, `!mode`, `callvote mode`, the shared HUD, the intermission bar
and the stats line treat them like the built-in ones. Each of the 8 Lua
slots has its own `vg_mode_def_t` and thunks (`src/game/g_vg_lua.c`).
When a Lua mode is added or dropped (script load, reload, error),
`vg_Mode_RegistryWillChange` / `vg_Mode_RegistryDidChange` keep the
selection on the same mode, because the selection is stored as an index.
Lua modes are not in the generated vote menu; players vote with
`/callvote mode <name>`.

## Files

| File | What |
|---|---|
| `src/game/bg_vg_mode.{c,h}` | SDK-free: name rules, selection precedence, vote list, the `vgm` round-info packer (qagame + cgame) |
| `src/game/g_vg_mode.{c,h}` | registry, selection, hook dispatch, stats line, `callvote mode` |
| `src/game/g_vg_fun_warcmds.c` | `!mode` (and `!hns`, `!insanity`) |
| `src/game/g_vg_fun_hns.c` | Hide 'n Seek, mode `hns` (`vg_FunHns_ModeDef`) |
| `src/game/bg_vg_gungame.{c,h}` | Gun Game rules (SDK-free): weapon words, ladder, kills, leader, rounds, `vgg` packer |
| `src/game/g_vg_mode_gungame.c` | Gun Game, mode `gungame` (`vg_ModeGungame_Def`) |
| `src/cgame/cg_vg_gungame.c` | Gun Game HUD line |
| `src/game/bg_vg_zombie.{c,h}` | Zombie rules (SDK-free): settings, patient zero, round machine, jump, `vgz` packer |
| `src/game/g_vg_mode_zombie.c` | Zombie, mode `zombie` (`vg_ModeZombie_Def`) |
| `src/cgame/cg_vg_zombie.c` | Zombie HUD line, round banner, intermission bar, tint |
| `src/cgame/cg_vg_mode.{c,h}` | shared mode HUD, round banner, intermission result bar |
| `tests/modes/` | unit test of `bg_vg_mode.c` (CI) |
| `tests/gungame/` | unit test of `bg_vg_gungame.c` (CI) |
| `tests/zombie/` | unit test of `bg_vg_zombie.c` (CI) |
| `src/game/bg_vg_trickjump.{c,h}` | Trickjump rules (SDK-free): settings, zones, course hash, swept hit test, run machine, save slots, records, `vgt` packer |
| `src/game/g_vg_mode_trickjump.c` | Trickjump, mode `trickjump` (`vg_ModeTrickjump_Def`), `/save` `/load` `/tjreset` `/tjtop` `/vg_tj_zone` |
| `src/cgame/cg_vg_trickjump.c` | Trickjump HUD (timer, speed, splits, records), zone outlines, intermission bar |
| `tests/trickjump/` | unit test of `bg_vg_trickjump.c` (CI) |
| `src/game/g_vg_lua.{c,h}`, `g_vg_luacore.{c,h}`, `bg_vg_luamode.{c,h}` | Lua game modes (`vg.*` API, [LUA.md](LUA.md)) |
| `src/game/bg_vg_oitc.{c,h}` | One in the Chamber rules (SDK-free): settings, pistol word, refund, one-hit rule, clock winner, `vgo` packer |
| `src/game/g_vg_mode_oitc.c` | One in the Chamber, mode `oitc` (`vg_ModeOitc_Def`), on Last Man Standing's round machine |
| `src/cgame/cg_vg_oitc.c` | One in the Chamber HUD (round line, own lives / bullets / kills), round banner, intermission bar |
| `tests/oitc/` | unit test of `bg_vg_oitc.c` with the reused LMS machine and the shared bot rule (CI) |
| `src/game/bg_vg_tdm.{c,h}` | Team Deathmatch rules (SDK-free): settings, points of a death, target, map clock, `vgtd` packer |
| `src/game/g_vg_mode_tdm.c` | Team Deathmatch, mode `tdm` (`vg_ModeTdm_Def`) |
| `src/cgame/cg_vg_tdm.c` | Team Deathmatch score line and intermission bar |
| `tests/tdm/` | unit test of `bg_vg_tdm.c` (CI) |
| `src/game/bg_vg_dm.{c,h}` | Deathmatch rules (SDK-free): settings, leader, place, `vgdm` packer |
| `src/game/g_vg_mode_dm.c` | Deathmatch, mode `dm` (`vg_ModeDm_Def`) |
| `src/cgame/cg_vg_dm.c` | Deathmatch score line and intermission bar |
| `tests/dm/` | unit test of `bg_vg_dm.c` (CI) |
| `src/game/bg_vg_juggernaut.{c,h}` | Juggernaut rules (SDK-free): settings, weapon word, buff arithmetic, scoring, clock-end winner, `vgj` packer |
| `src/game/g_vg_mode_juggernaut.c` | Juggernaut, mode `juggernaut` (`vg_ModeJuggernaut_Def`): the crown, buffs, heavy weapon, scoring |
| `src/cgame/cg_vg_juggernaut.c` | Juggernaut HUD banner (crown, weapon, score / win score, leader) and intermission bar |
| `tests/juggernaut/` | unit test of `bg_vg_juggernaut.c` (CI) |
| `src/game/bg_vg_freezetag.{c,h}` | Freeze Tag rules and contract (SDK-free): settings, thaw maths, syringe rule, auto-thaw and sudden-death timing, win limit, overkill clamp, `vgf` packer, playerState encoding, log line format |
| `src/game/g_vg_mode_freezetag.c` | Freeze Tag, mode `freezetag` (`vg_ModeFreezeTag_Def`), on Last Man Standing's round machine: freeze tracking, hold-down, thaw scan, hazards, cleanup, XP, logs |
| `src/cgame/cg_vg_freezetag.c` | Freeze Tag HUD (team line, thaw bar, frozen overlay), ice tint, markers for every class, orbit camera, banner sub-line, intermission bar |
| `etmain/scripts/vanguard_freezetag.shader` | the ice tint `vanguard/frozentint` (`$whiteimage` only) |
| `tests/freezetag/` | unit test of `bg_vg_freezetag.c` (CI) |
| `src/game/bg_vg_blueprint.{c,h}` | Blueprint rules and contract (SDK-free): settings, stage table, layout parser / writer / hash (`vgbp 1`), Foundry meter and production, costs, build progress and charge share, sabotage effect, tiebreak, `vgb` packer for `CS_VG_MODE` |
| `src/game/g_vg_mode_blueprint.c` | Blueprint, mode `blueprint` (`vg_ModeBlueprint_Def`): layout I/O, runtime entities, Foundry, salvage piles, building, supply, sabotage, power-up, base spawns, XP, logs, `/vg_bp_place`, `/vg_bp_drop`, Omni-bot goals |
| `src/cgame/cg_vg_blueprint.c` | Blueprint HUD (top bars, own line, world markers, zone outlines, event feed), carrier crate, command map icons, limbo countdown, victory camera, banner sub-line, intermission bar, scoreboard |
| `etmain/blueprint/*.vgbp` | shipped Blueprint layouts (oasis, radar, railgun, goldrush) |
| `tests/blueprint/` | unit test of `bg_vg_blueprint.c` (CI) |
| `src/game/g_vg_botstate.{c,h}` | crash-safe Omni-bot settings of the modes; `vg_BotState_ManageBalance` (Duel, Zombie, One in the Chamber), `vg_BotState_TakeOverCounts` / `_NoteRestore` (Hide 'n Seek, Trickjump): hand the saved values over on a direct mode switch |
| `etmain/lua/modes/` | shipped Lua modes (`hello`, `oitc-teams` in `example_oitc.lua`) |
| `tests/lua/` | unit tests of the Lua mode core and binding (CI) |
