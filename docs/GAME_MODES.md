# Game modes (v0.18.0)

A **game mode** replaces how a map is won: Hide 'n Seek is the first
one (`hns`), Gun Game the second (`gungame`), Zombie the third
(`zombie`, infection), Trickjump the fourth (`trickjump`, timed jump
courses, since v0.21.0), Last Man Standing the fifth (`lms`), 1v1
Duel the sixth (`duel`, both since v0.21.0) and One in the Chamber the
seventh (`oitc`, since v0.22.0). Modes written in Lua (since v0.21.0)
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
- [Writing a new mode](#writing-a-new-mode)
- [Files](#files)

## Choosing a mode

| Way | Example | Notes |
|---|---|---|
| Server cvar | `set vg_mode hns` | Archived. `""` = not chosen (old switches decide), `none` / `off` / `0` / `normal` = the normal game. |
| Map setting | `vg_mode hns` in `maps/<map>.vgfun` or the worldspawn | For this map only; beats the server cvar (like every map setting, see `VG_FUN_MODE.md` "For mappers"). |
| Admin | `!mode hns`, `!mode none`, `!mode restart` | Permission `mode` (letter `g`, part of `*`). See `ADMIN.md`. |
| Vote | `/callvote mode hns`, `/callvote mode gungame`, `/callvote mode zombie`, `/callvote mode trickjump`, `/callvote mode lms`, `/callvote mode duel`, `/callvote mode oitc`, `/callvote mode none`, or ESC → VOTE → MISC → GAME MODE | `vg_vote_allow_mode` (default 1), `vg_vote_modes` (default `""` = every mode). |
| Old switch | `set vg_fun_hns 1`, `!hns on`, `!insanity hns 1` | Unchanged since v0.16.0, see below. |

Mode names are lower case `[a-z0-9-]`, at most 23 characters (so they
are legal map values and safe in log lines). An unknown name plays the
normal game and logs one warning
(`VG_Mode: unknown mode "x" (known: hns gungame zombie trickjump lms duel oitc none), playing the normal game`).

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
and last cell of the two grid rows) that runs
`callvote mode <name>` (`ref mode <name>` on the referee page). The
buttons are greyed when the server refuses mode votes: the vote flag
`CV_SVF_MODE` (`etmain/ui/menudef.h`) is set by `G_voteFlags` for
`vg_vote_allow_mode 0` and on cup servers. A new mode is one more row
of `MODES` in the vote page (see `docs/INGAME_MENU.md`); 8 fit.

Gun Game is the third button of that row (German label "GUN GAME" as
well; the menu files are generated, so the button is one `MODES` row of
the page generator). The admin panel (ESC → ADMIN → FUN) does not have a
Gun Game button yet; `!mode gungame` works from the console.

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
| Trickjump | `vg_mode_trickjump_maptime` | `-1` | none (no rounds) |

Values (range -1..1440, map-settable like every mode setting):

- `-1` - keep the map's own timelimit (the behaviour before v0.22.0;
  the default of every mode except Hide 'n Seek, so nothing changes
  unless an admin opts in).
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
mode: air control and crouch slide").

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

**Spectating.** Spectators following a player see his timer, speed and
splits (run states go to everybody).

**Not in this version:** rocket and grenade jumps are possible with a
loadout word that carries the weapon (`class`, or a war word such as
`panzer`): with `_selfdamage 0` the knockback stays and the damage goes;
there is no extra tuning for them. Players still collide with each
other (no ghosting), and the physics are the stock ETLegacy ones (no
forced `pmove_fixed`).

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
| `vg_mode_trickjump_loadout` | `knife` | word | weapons: `class` (the class loadout) or a weapon-war word (`knife`, `pistol`, `smg`, `rifle`, `panzer`, ...); a typo means `knife` |

Player side: `cg_vgTjHud` (archived, default `15`): bit 1 the timer, 2
the speed meter (UPS, horizontal units per second), 4 splits, results
and the record line, 8 the zone outlines.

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
   `freeForAll` (free-for-all depends on a setting, LMS `_teams 0`), the
   last members) and the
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
`botWeapon` are chained (each mode gets the previous result).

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
| `src/game/g_vg_botstate.{c,h}` | crash-safe Omni-bot settings of the modes; `vg_BotState_ManageBalance` (Duel, Zombie, One in the Chamber), `vg_BotState_TakeOverCounts` / `_NoteRestore` (Hide 'n Seek, Trickjump): hand the saved values over on a direct mode switch |
| `etmain/lua/modes/` | shipped Lua modes (`hello`, `oitc-teams` in `example_oitc.lua`) |
| `tests/lua/` | unit tests of the Lua mode core and binding (CI) |
