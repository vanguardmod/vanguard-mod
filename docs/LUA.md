# Lua game modes (`vg.*` API)

*Since v0.21.0.* A server operator can write a VanguardMod game mode as
a Lua script, without a C compiler. A Lua mode behaves like the built-in
modes (Hide 'n Seek, Gun Game, Zombie, see [GAME_MODES.md](GAME_MODES.md)):
it is chosen with `vg_mode <name>`, `!mode <name>` or a vote, it gets the
shared round flow (wait for players, countdown, round, winner banner,
round limit), the mode HUD line, the intermission result bar and the
`VG_Mode` games.log lines. The script only adds its rules.

ETLegacy's own Lua API (`et.*`) stays exactly as upstream ships it: all
existing scripts keep working. VanguardMod's functions live in a second
global table, `vg`, opened in every Lua VM.

Contents: [Setup](#setup) · [Security](#security) ·
[Registering a mode](#registering-a-mode) · [Round flow](#round-flow) ·
[Callbacks](#callbacks) · [Functions](#functions) · [Texts and
languages](#texts-and-languages) · [Cvars and map settings](#cvars-and-map-settings) ·
[games.log](#gameslog) · [Errors and the guard](#errors-and-the-guard) ·
[et.* in VanguardMod](#et-in-vanguardmod) · [Examples](#examples) ·
[Debugging](#debugging) · [Files](#files)

## Setup

1. Put the script under the mod folder, e.g. `vanguard/lua/mymode.lua`
   (on the server only; clients never download it). The two shipped
   scripts are inside the mod pk3 and need no copy:
   `lua/modes/hello_mode.lua` (template) and `lua/modes/example_oitc.lua`
   (One in the Chamber, team edition: mode `oitc-teams`). Since v0.21.0 the server ZIP also unpacks them
   as plain files to `vanguard/lua/modes/`, to read and copy. A plain
   file wins over the pk3 copy of the same path, and the next server ZIP
   overwrites both: to change a script, copy it under a new name (e.g.
   `vanguard/lua/mymode.lua`) and edit the copy.
2. Load it with ETLegacy's `lua_modules` cvar (blank-separated list, up
   to 64 scripts):
   ```
   set lua_modules "lua/modes/example_oitc.lua lua/mymode.lua"
   set vg_fun 1                // modes need a fun server
   set vg_mode oitc-teams      // or !mode oitc-teams / callvote mode oitc-teams
   ```
3. Reload after an edit: `lua_restart` (rcon) reloads all scripts (after
   changing `lua_modules`, run it too). A running Lua
   mode is stopped (`on_end("unload")`) and starts again fresh when its
   script registers it again. `lua_status` lists the loaded scripts.

The server console shows each registration:
`VanguardMod Lua: mode 'oitc-teams' registered by lua/modes/example_oitc.lua (select with: vg_mode oitc-teams)`.

Lua modes are not in the vote menu (the menu is built when the mod is
compiled). Players vote with the console: `/callvote mode oitc-teams`;
admins use `!mode oitc-teams`. An unknown name logs the list of every known mode,
Lua modes included; `vg.mode.list()` returns it to scripts.

## Security

Lua scripts run inside the game server with the rights of the server
process. Load only scripts you have read.

- `lua_allowedModules` (ETLegacy): a list of SHA-1 hashes; when set,
  only scripts with a listed hash load (`lua_status` shows the hash).
- The `vg` API does no file, network or blocking I/O. ETLegacy's VM
  also opens Lua's `io` and `os` libraries: a script that reads files or
  runs programs blocks the whole server while it does. Do not do that
  in callbacks.
- Every callback runs in a protected call with an instruction budget
  (5 000 000 VM instructions): an endless loop ends with an error
  instead of hanging the server. The budget cannot stop a slow C call
  (`io.read`, `os.execute`).
- Every text from a script is cleaned (control characters, quotes,
  line breaks) before it goes into a server command or log line.
- `vg.cvar.set` only writes `vg_lua_*` cvars.

## Registering a mode

```lua
vg.mode.register{
    name  = "mymode",                                  -- vg_mode mymode
    title = { en = "My Mode", de = "Mein Modus" },
    rounds = 5, round_time = 120,
    on_round_start = function(round) vg.cp("Go!") end,
}
```

`vg.mode.register(spec)` returns `true`, or raises a Lua error (the
script fails to load, the console shows why) for a bad field, a taken
name, or when all **8** Lua mode slots are in use. One script may
register several modes.

| Field | Type | Default | Meaning |
|---|---|---|---|
| `name` | string | required | the mode word: `[a-z0-9-]`, 1-23 characters, not `none`/`off`/`normal`/`0`, not a built-in name |
| `title` | text | `name` | display name (HUD, banner, `!mode`); string or `{en=, de=}` |
| `rounds` | 0-999 | 0 | rounds per map; 0 = until the map ends. Cvar `vg_lua_<name>_rounds` |
| `round_time` | 0-86400 s | 0 | round clock; 0 = no clock (the script ends rounds). Cvar `vg_lua_<name>_roundtime` |
| `prep_time` | 0-600 s | 10 | countdown before a round. Cvar `vg_lua_<name>_preptime` |
| `end_time` | 0-120 s | 5 | the round result stays this long. Cvar `vg_lua_<name>_endtime` |
| `min_players` | 1-64 | 2 | players on Axis + Allies needed for a round. Cvar `vg_lua_<name>_minplayers` |
| `respawn` | `"stock"` / `"instant"` / `"round"` | `"stock"` | during a round: stock reinforcement waves, at once, or not until the next round |
| `round_respawn` | boolean | true | everybody gets a fresh spawn when a round starts |
| `blocks_objective` | boolean | true | objectives (dynamite, flags) cannot end the map while the mode runs |
| `own_hud` | boolean | false | hide the shared mode line; only `vg.hud` lines show |
| `free_for_all` | boolean | false | every player is everybody's rival: a kill of a same-team player is a normal kill (no "You killed teammate", no complaint, no teamkill penalty) and friendly fire always applies, whatever `g_friendlyFire` says (since v0.22.0) |
| `no_lms` | boolean | false | the mode does not run on Last Man Standing (`g_gametype 5`) |
| `cvars` | table | none | up to 16 extra `vg_lua_*` cvars, see [Cvars](#cvars-and-map-settings) |
| `on_*`, `can_*`, `stats` | functions | none | the [callbacks](#callbacks) |

The five round numbers become cvars with the table's values as defaults,
so an operator tunes a mode without editing the script
(`set vg_lua_oitc_teams_roundtime 180`). A `-` in the name becomes `_` in cvar
names (`my-mode` -> `vg_lua_my_mode_rounds`).

## Round flow

Every Lua mode gets the same machine (`src/game/bg_vg_luamode.c`):

```
selected -> on_start
   wait  (fewer than min_players on the teams: "waiting for players")
   prep  (countdown prep_time; on_prep(round); everybody may spawn)
   play  (fresh spawns if round_respawn; on_round_start(round);
          round clock round_time -> on_round_timeout -> winner)
   end   (winner banner end_time; on_round_end(round, winner, mvp))
   -> prep of the next round, or the map ends after `rounds` rounds
deselected / warmup / intermission / map end / reload -> on_end(reason)
```

- `vg.round.finish(winner)` ends the round at any time during `play`.
- When the players drop below `min_players` during `play`, the round is
  cancelled (winner `none`) and the mode waits again; during the
  countdown it goes back to waiting.
- The round limit counts started rounds, cancelled ones included.
- When the map's time runs out during `play`, `on_round_timeout` is
  asked with reason `"maptime"` and the map ends normally after.
- After the last round the map ends (intermission); the team with more
  round wins wins the map.

`vg.round.info().phase` is `"off"`, `"wait"`, `"prep"`, `"play"` or
`"end"`.

## Callbacks

All are optional fields of the register table. Client numbers are
0-63. A callback that raises an error [disables the mode](#errors-and-the-guard).
Callbacks run only while their mode runs (phase not `off`), except
`on_end` and `stats`.

| Callback | Called | Return |
|---|---|---|
| `on_start()` | the mode starts running on this map (selected, or map start with it selected) | - |
| `on_end(reason)` | the mode stops: `"deselected"`, `"warmup"`, `"intermission"`, `"mapend"` (round limit), `"unload"` (script reload). Not called after a script error, nor at map change / server shutdown (log reason `shutdown`) | - |
| `on_prep(round)` | the countdown to round `round` begins | - |
| `on_round_start(round)` | round `round` begins, after the fresh spawns | - |
| `on_round_end(round, winner, mvp)` | a round ended; `winner` is `"axis"`, `"allies"`, `"draw"`, `"player"` or `"none"`; `mvp` a client or -1 | - |
| `on_round_timeout(round, reason)` | the round clock (`"time"`) or the map clock (`"maptime"`) ran out | winner: `"axis"`, `"allies"`, `"draw"`, `"none"` or a client; nil = draw |
| `can_spawn(client)` | a player on a team wants to spawn | `true` now, `false` never, nil = the `respawn` rule |
| `on_loadout(client)` | a player spawns and gets weapons | `true` = you gave the weapons (stock loadout skipped) |
| `on_spawn(client, revived)` | a player spawned; `revived` 1 = by a medic | - |
| `can_pickup(client)` | a player touches a weapon on the ground | `false` = no pickup |
| `on_damage(target, attacker, damage, mod)` | damage before armour/head-shot rules; `attacker` -1 = the world, `mod` = `et.MOD_*` | the new damage (0-100000); nil = unchanged |
| `on_death(victim, attacker, mod)` | a player died; deaths by a team switch (`MOD_SWITCHTEAM`, the player's own or the mode's) are not reported | - |
| `on_team_join(client, team)` | a player asks for a team (`/team`, menu) | `false` refuses (tell him why), a team number puts him there, nil = allowed |
| `on_disconnect(client)` | a player left (his `vg.store` is wiped after) | - |
| `on_think(level_time)` | every server frame (50 ms at sv_fps 20) | - |
| `stats()` | the map ends (also when the mode already stopped at the intermission); extra fields of the `VG_Mode` stats line | string `"k=v k=v"`; only `[A-Za-z0-9_.:,=+-]` and blanks are kept |

`on_think` is timed: see [the guard](#errors-and-the-guard). Throttle
work there (`if t < next then return end`).

Callbacks may call `vg` and `et` functions that trigger further
callbacks of the same mode (e.g. `et.G_Damage` inside `on_damage`); this
nests at most 4 deep, deeper calls are skipped.

## Functions

`text` below means a string or `{ en = "...", de = "..." }`, see
[Texts](#texts-and-languages). `client` is a client number; functions
that take one raise an error when it is not connected (except
`vg.store`, which accepts 0-63). An optional
`client` argument of the message functions sends to that player only.

### Messages

| Function | Effect |
|---|---|
| `vg.print(text [, client])` | console line |
| `vg.chat(text [, client])` | chat line without a sender |
| `vg.cp(text [, client])` | centre print |
| `vg.cpm(text [, client])` | popup line at the left |
| `vg.banner(text [, client])` | banner line at the top |
| `vg.log(event [, fields])` | games.log line, see [games.log](#gameslog) |

### `vg.mode`

| Function | Returns |
|---|---|
| `vg.mode.register(spec)` | - (error on a bad spec) |
| `vg.mode.current()` | name of the selected mode (any), or nil |
| `vg.mode.list()` | `{ "hns", "gungame", "zombie", <Lua modes> }` |
| `vg.mode.running()` | name of this script's running mode, or nil |

### `vg.round`

These act on the running mode of the calling script; without one they
return `false` / nil.

| Function | Effect / returns |
|---|---|
| `vg.round.finish(winner [, mvp])` | ends the round during `play`; `winner` `"axis"`, `"allies"`, `"draw"`, `"none"` or a client (a player wins, he is the MVP); nil or a client who is not connected = draw, an unknown word is an error; `mvp` names the best player of a team win. Returns true when a round ended |
| `vg.round.start()` | cuts the countdown or the result display short; true when it did |
| `vg.round.set_time(seconds)` | the current phase ends in `seconds` (0 = no end; 0-86400); true on success |
| `vg.round.info()` | `{ phase, round, max_rounds, time_left (ms, 0 = open), axis_wins, allies_wins, winner, mvp }` or nil |

### `vg.hud`

Up to three lines under the shared mode line (with `own_hud`, at its
place). A per-player line wins over the line for everybody. Only
changes are sent, so setting the same text every frame costs nothing.
Lines are cleared when the mode stops.

| Function | Effect |
|---|---|
| `vg.hud.set(line, text [, client])` | line 1-3; `nil` text clears it (for one client: back to the shared line) |
| `vg.hud.clear([client])` | all lines |

### `vg.player`

| Function | Returns / effect |
|---|---|
| `vg.player.list([team])` | client numbers (all connected, or of team 1/2/3) |
| `vg.player.name(c)` | name with colour codes |
| `vg.player.team(c)` | 1 Axis, 2 Allies, 3 spectator (`vg.AXIS`, `vg.ALLIES`, `vg.SPECTATOR`) |
| `vg.player.alive(c)` | true when alive (not dead, not in limbo) |
| `vg.player.is_bot(c)` | true for an Omni-Bot |
| `vg.player.health(c)` | `health, max_health` |
| `vg.player.set_health(c, hp)` | health now of a living player (clamped to 1-9999); true when set, false for a dead one |
| `vg.player.set_maxhealth(c, hp)` | max health while the mode runs (nil or 0 = stock); true when set, false when the script has no running mode |
| `vg.player.set_speed(c, percent)` | speed 10-300 % while the mode runs (nil or 0 = stock); true when set, false when the script has no running mode |
| `vg.player.strip(c)` | takes every weapon and all ammo |
| `vg.player.give(c, weapon [, ammo [, clip [, select]]])` | weapon `et.WP_*` with exactly that ammo / clip (default full); `select` = take it in hand |
| `vg.player.take(c, weapon)` | removes a weapon |
| `vg.player.ammo(c, weapon)` | `ammo, clip, has` |
| `vg.player.set_ammo(c, weapon, ammo, clip)` | sets both |
| `vg.player.weapon(c)` | weapon in hand (`et.WP_*`) |
| `vg.player.respawn(c)` | a living player respawns at once, a dead one goes to limbo; spectators are ignored |

Speed and max health set by a mode are reset when it stops.

### `vg.team`

| Function | Returns / effect |
|---|---|
| `vg.team.set(c, team)` | moves him (no death counted, no balance check); the first move remembers his team and the mode's end puts him back. True when he is on that team |
| `vg.team.count(team [, alive_only])` | players on a team |

### `vg.timer`

| Function | Returns |
|---|---|
| `vg.timer.after(ms, fn)` | id; `fn(level_time)` runs once after `ms` (0 to 86 400 000) |
| `vg.timer.every(ms, fn)` | id; `fn(level_time)` runs every `ms` (50 to 86 400 000) |
| `vg.timer.cancel(id)` | true when it existed (only the calling script's own timers) |

At most 64 timers on the server. Timers belong to the script, not to a
mode: they keep running after the mode stops, until cancelled or the
script is unloaded. An error in a timer cancels it and disables the
script's running mode.

### Storage, XP, cvars, misc

| Function | Returns / effect |
|---|---|
| `vg.store(c)` | a Lua table for this player (0-63), per script; wiped when a mode of the script starts or stops and when he leaves while one of its modes is registered |
| `vg.xp.add(c, amount [, reason])` | battle-sense XP, 1-1000 (else an error); default reason "game mode" |
| `vg.cvar.get(name)` | string value; for `vg_lua_*` the map setting wins |
| `vg.cvar.int(name)` | integer value (same rule) |
| `vg.cvar.set(name, value)` | only `vg_lua_*` (others: `et.trap_Cvar_Set`) |
| `vg.mapsetting(key)` | this map's value for a key (`.vgfun` / worldspawn), or nil |
| `vg.time()` | level time in ms |
| `vg.fun()` | true on a fun server (`vg_fun 1`) |
| `vg.API` | 1 (this API's version; check it for future changes) |

## Texts and languages

The server sends one text to everybody; each client shows it in its
own language (`cl_lang`). A text is

- a string: shown as is, in every language;
- `{ en = "...", de = "..." }` (or the array form `{ "English", "Deutsch" }`):
  English and German (`de` optional);
- the result of `vg.tr(key, ...)`.

`vg.tr` formats like `string.format` and looks the German text up in a
table the script fills with `vg.i18n.add`:

```lua
vg.i18n.add{
    ["Round %d: %s leads"] = "Runde %d: %s führt",
}
vg.cp(vg.tr("Round %d: %s leads", round, vg.player.name(c)))
```

The German text must use the same `%` conversions in the same order.
A value may also be `{ de = "...", en = "..." }`; its `en` then replaces
the English text of that key.
`vg.i18n.get(key, lang)` returns the raw text (`lang` `"en"` or `"de"`).
Texts are cut to 255 bytes (HUD lines) or the message limit.

## Cvars and map settings

Besides the five round cvars every mode may declare up to 16 own cvars:

```lua
cvars = { vg_lua_oitc_teams_lives = "3" }                     -- map form
cvars = { { name = "vg_lua_oitc_teams_lives", default = "3" } }  -- list form
```

Names must start with `vg_lua_`, use `[a-z0-9_]` and be shorter than
48 characters. They are created when the mode registers (not archived),
and every `vg_lua_*` cvar can be set per map in the map's `.vgfun` file
or worldspawn (see the fun-map documentation):

```
// maps/oasis.vgfun
vg_lua_oitc_teams_lives 5
vg_lua_oitc_teams_roundtime 300
```

`vg.cvar.get` / `vg.cvar.int` return the map value first. Read cvars
when you need them (e.g. in `on_prep`), not once at load time, so an
admin's change takes effect at the next round.

## games.log

Every Lua mode writes the framework's lines (`VG_Mode: select ...`, the
stats line at map end) plus:

```
VG_Mode: lua mode=oitc-teams registered file=example_oitc.lua
VG_Mode: lua mode=oitc-teams begin file=example_oitc.lua rounds=5 roundtime=240 minplayers=2
VG_Mode: lua mode=oitc-teams round=1 start players=8
VG_Mode: lua mode=oitc-teams round=1 end winner=allies mvp=-1 axiswins=0 allieswins=1
VG_Mode: lua mode=oitc-teams rounds=5 reached, map ends
VG_Mode: lua mode=oitc-teams stop reason=deselected rounds=1 axiswins=0 allieswins=0
VG_Mode: lua mode=oitc-teams unregistered reason=unload      (also: shutdown, error)
VG_Mode: lua error mode=oitc-teams file=example_oitc.lua callback=on_death error="..."
VG_Mode: lua slow mode=oitc-teams callback=on_think ms=8
VG_Mode: mode=oitc-teams rounds=5 axiswins=2 allieswins=3 winner=allies lua=1 file=example_oitc.lua kills=31
```

`vg.log(event, fields)` adds `VG_Mode: lua mode=<running mode or -> event=<event> k=v ...`;
keys are cut to `[a-z0-9_]`, values lose blanks and quotes, so the
line stays parsable. The `stats()` callback's string is appended to the
stats line.

## Errors and the guard

- **A Lua error** in a callback or a timer disables the mode: its hooks
  stop at once, `on_end` is not called, players get one line ("Game
  mode: X stopped after a script error, playing the normal game"), the
  console shows the error with a traceback, games.log gets
  `VG_Mode: lua error ...`, and at the next frame the mode leaves the
  registry. The server plays the normal game; teams moved by the mode
  are restored. Fix the script and `lua_restart`.
- **An endless loop** hits the instruction budget and is an error like
  any other (`instruction budget of the callback used up`), also inside
  `pcall`.
- **A slow `on_think`**: 5 ms or more in one frame logs
  `VG_Mode: lua slow ...` (at most every 30 s); 20 slow frames in a row
  (one second) disable the mode.
- **A bad register table** is an error at load time: the script does not
  load, the console says which field is wrong.

## et.* in VanguardMod

The `et` table is ETLegacy's unchanged Lua API; its reference is the
ETLegacy documentation: <https://etlegacy-lua-docs.readthedocs.io/>.
Its callbacks (`et_InitGame`, `et_ClientCommand`, `et_Obituary`, ...)
work as usual next to a Lua mode. Points to know in VanguardMod:

- Use the `vg` functions for what they cover: they keep the mode's
  state right (e.g. `vg.team.set` restores teams, `vg.player.give` gives
  exact ammo, `vg.player.set_speed` is undone when the mode stops).
- `et.gentity_set` writes are not undone when your mode stops.
- `et.G_Damage` inside `on_damage` calls `on_damage` again (nesting
  limit 4): guard against it.
- The client command `vgml_sync` (a client asks for its HUD lines
  again) is handled by VanguardMod before `et_ClientCommand` runs.
- Weapons and means of death: `et.WP_*`, `et.MOD_*` constants.

## Examples

- `lua/modes/hello_mode.lua` (pk3; source `etmain/lua/modes/` in this
  repository): three rounds of 60 s, kills score team points, the
  round clock decides. About 60 lines; copy it to start a mode.
- `lua/modes/example_oitc.lua`: One in the Chamber, team edition,
  registered as `oitc-teams` (until v0.21.0: `oitc`; since v0.22.0 One
  in the Chamber is a built-in free-for-all mode, `vg_mode oitc`, see
  [GAME_MODES.md](GAME_MODES.md#one-in-the-chamber), and a Lua mode may
  not take a built-in name). Knife
  and a pistol with one bullet, a pistol hit kills, a kill refills the
  bullet, three lives per round, own loadout, no pickups, per-player
  HUD, XP, map-settable cvars, `vg.log` events and stats fields. The
  manual chapter "Lua scripting" walks through it.

## Debugging

- `lua_status` shows loaded scripts and their hashes; the console shows
  load errors with file and line.
- Errors in callbacks print a traceback to the console.
- `vg.print("x=" .. tostring(x))` or `et.G_Print` for quick values;
  `vg.log` for values you want in games.log.
- `!mode` shows the running mode, its round, phase and round wins.
- Test with bots: `bot maxbots 8` (Omni-Bot).

## Files

| File | What |
|---|---|
| `src/game/g_vg_lua.{c,h}` | the `vg` library, the 8 Lua mode slots, hooks into the framework |
| `src/game/g_vg_luacore.{c,h}` | game-free part: protected call with budget, text arguments, the register-table check, `vg.tr` / `vg.i18n` |
| `src/game/bg_vg_luamode.{c,h}` | SDK-free: round machine, text / log / cvar checks, `on_think` guard |
| `src/game/g_lua.c` | ETLegacy's Lua API; hook points marked `VANGUARDMOD` |
| `src/cgame/cg_vg_mode.c` | the `vgml` HUD lines and Lua mode titles |
| `etmain/lua/modes/` | the shipped scripts (packed into the mod pk3) |
| `misc/luals-definitions/vanguard.lua` | LuaLS definitions of `vg.*` for editors |
| `tests/lua/` | unit tests (round machine, binding with the bundled Lua, the shipped scripts) |
