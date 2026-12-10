-- SPDX-License-Identifier: GPL-3.0-or-later
-- SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
--
-- vanguard.lua — LuaLS (lua-language-server) definitions of the
-- VanguardMod Lua game-mode API, the global table `vg` (since v0.21.0).
--
-- Written by hand, unlike generated.lua next to it (ETLegacy's `et.*`
-- API, regenerated from the C sources by clang-regenerate-luals-
-- definitions.py). Keep it in step with src/game/g_vg_lua.c,
-- src/game/g_vg_luacore.c and docs/LUA.md: every function there has an
-- entry here, so editors complete and type-check `vg.*` calls.
--
-- Use: add this folder to "workspace.library" of your LuaLS settings.

---@meta vanguard

---A text for players: a plain string (shown as is to everybody), or a
---table with an English and a German text. Clients pick by their
---language (cl_lang); a missing `de` falls back to `en`.
---@alias vg.Text string|{en: string, de?: string}|string[]

---A round winner: "axis", "allies", "draw", "none" (round cancelled)
---or the client number of the player who won it.
---@alias vg.Winner "axis"|"allies"|"draw"|"none"|integer

---The VanguardMod Lua API (game modes written in Lua).
---@class vg
---@field API integer version of this API (1 in v0.21.0)
---@field AXIS integer team number of the Axis (1)
---@field ALLIES integer team number of the Allies (2)
---@field SPECTATOR integer team number of the spectators (3)
vg = {}

-- ------------------------------------------------------------------
-- Messages, log, misc
-- ------------------------------------------------------------------

---Console line (and notify area) for everybody or one client.
---@param text vg.Text
---@param client? integer
function vg.print(text, client) end

---Chat line without a sender.
---@param text vg.Text
---@param client? integer
function vg.chat(text, client) end

---Centre print.
---@param text vg.Text
---@param client? integer
function vg.cp(text, client) end

---Popup line at the left (cpm).
---@param text vg.Text
---@param client? integer
function vg.cpm(text, client) end

---Banner line at the top of the screen.
---@param text vg.Text
---@param client? integer
function vg.banner(text, client) end

---One games.log line `VG_Mode: lua mode=<mode> event=<event> k=v ...`.
---Keys are cut to [a-z0-9_], values are cleaned and lose blanks.
---@param event string
---@param fields? table<string, string|number|boolean>
function vg.log(event, fields) end

---Per-player table of the running mode. Wiped when a mode starts or
---ends and when the player leaves.
---@param client integer
---@return table
function vg.store(client) end

---The value the current map sets for a key (.vgfun file or worldspawn),
---or nil.
---@param key string
---@return string|nil
function vg.mapsetting(key) end

---Level time in milliseconds.
---@return integer
function vg.time() end

---True on a fun server (vg_fun 1).
---@return boolean
function vg.fun() end

---Translates an English key with string.format arguments.
---@param key string English text, string.format syntax
---@param ... any
---@return {en: string, de: string}
function vg.tr(key, ...) end

-- ------------------------------------------------------------------
-- vg.i18n
-- ------------------------------------------------------------------

---@class vg.i18n
vg.i18n = {}

---Adds German texts: { ["English %d"] = "Deutsch %d", ... }.
---@param map table<string, string>
function vg.i18n.add(map) end

---The text of a key in a language ("en" returns the key).
---@param key string
---@param lang? "en"|"de"
---@return string
function vg.i18n.get(key, lang) end

-- ------------------------------------------------------------------
-- vg.mode
-- ------------------------------------------------------------------

---The table passed to vg.mode.register.
---@class vg.ModeSpec
---@field name string 1..23 chars [a-z0-9-], not none/off/normal/0; the vg_mode / !mode / vote word
---@field title? vg.Text display name (default: the name)
---@field rounds? integer rounds per map, 0 = until the map ends (0..999, default 0)
---@field round_time? integer seconds per round, 0 = no round clock (0..86400, default 0)
---@field prep_time? integer countdown seconds before a round (0..600, default 10)
---@field end_time? integer seconds the round result stays up (0..120, default 5)
---@field min_players? integer players on Axis+Allies needed for a round (1..64, default 2)
---@field respawn? "stock"|"instant"|"round" respawn rule during a round (default "stock")
---@field round_respawn? boolean fresh spawn for everybody at round start (default true)
---@field blocks_objective? boolean objectives cannot end the map (default true)
---@field own_hud? boolean hide the shared mode line, show only vg.hud lines (default false)
---@field no_lms? boolean do not run on Last Man Standing (default false)
---@field cvars? table extra vg_lua_* cvars: { vg_lua_x = "default" } or { { name = "vg_lua_x", default = "1" } }
---@field on_start? fun() the mode starts running on this map
---@field on_end? fun(reason: string) the mode stops: "deselected", "warmup", "intermission", "mapend", "unload" (not after an error or at shutdown)
---@field on_prep? fun(round: integer) the countdown of a round begins
---@field on_round_start? fun(round: integer) a round begins (after the fresh spawns)
---@field on_round_end? fun(round: integer, winner: "axis"|"allies"|"draw"|"player"|"none", mvp: integer) a round ended; mvp -1 = none
---@field on_round_timeout? fun(round: integer, reason: "time"|"maptime"): vg.Winner|nil the round clock ran out
---@field can_spawn? fun(client: integer): boolean|nil may this player spawn now (nil = the respawn rule)
---@field on_loadout? fun(client: integer): boolean give weapons yourself; true = handled
---@field on_spawn? fun(client: integer, revived: integer) a player spawned (revived 1 = by a medic)
---@field can_pickup? fun(client: integer): boolean|nil false = no weapon pickups
---@field on_damage? fun(target: integer, attacker: integer, damage: integer, mod: integer): integer|nil new damage
---@field on_death? fun(victim: integer, attacker: integer, mod: integer) attacker -1 = the world
---@field on_team_join? fun(client: integer, team: integer): integer|false|nil team wish: false refuses, a team number places
---@field on_disconnect? fun(client: integer) a player left
---@field on_think? fun(level_time: integer) every server frame while the mode runs (keep it short)
---@field stats? fun(): string extra "k=v k=v" fields of the map's VG_Mode stats line

---@class vg.mode
vg.mode = {}

---Registers a game mode. Raises an error for a bad table, a taken
---name or when all 8 Lua mode slots are used.
---@param spec vg.ModeSpec
---@return true
function vg.mode.register(spec) end

---Name of the selected mode (built-in or Lua), or nil.
---@return string|nil
function vg.mode.current() end

---Names of all known modes, built-in first.
---@return string[]
function vg.mode.list() end

---Name of this script's running mode, or nil.
---@return string|nil
function vg.mode.running() end

-- ------------------------------------------------------------------
-- vg.round
-- ------------------------------------------------------------------

---@class vg.RoundInfo
---@field phase "off"|"wait"|"prep"|"play"|"end"
---@field round integer
---@field max_rounds integer 0 = no limit
---@field time_left integer milliseconds until the phase ends, 0 = open (no clock)
---@field axis_wins integer
---@field allies_wins integer
---@field winner "axis"|"allies"|"draw"|"player"|"none" winner of the last round
---@field mvp integer -1 = none

---@class vg.round
vg.round = {}

---Ends the running round. Team wins can name an MVP.
---@param winner vg.Winner
---@param mvp? integer
---@return boolean ended
function vg.round.finish(winner, mvp) end

---Cuts the countdown (or the result display) short.
---@return boolean
function vg.round.start() end

---The current phase ends in `seconds` (0 = no end).
---@param seconds integer
---@return boolean
function vg.round.set_time(seconds) end

---State of this script's running mode, or nil.
---@return vg.RoundInfo|nil
function vg.round.info() end

-- ------------------------------------------------------------------
-- vg.hud
-- ------------------------------------------------------------------

---@class vg.hud
vg.hud = {}

---Sets HUD line 1..3 under the mode line (nil clears it). Without a
---client for everybody; a per-client line wins over the global one.
---@param line integer 1..3
---@param text vg.Text|nil
---@param client? integer
function vg.hud.set(line, text, client) end

---Clears all lines (of one client, or everybody's).
---@param client? integer
function vg.hud.clear(client) end

-- ------------------------------------------------------------------
-- vg.player
-- ------------------------------------------------------------------

---@class vg.player
vg.player = {}

---Connected client numbers, optionally of one team.
---@param team? integer
---@return integer[]
function vg.player.list(team) end

---@param client integer
---@return string
function vg.player.name(client) end

---@param client integer
---@return integer team 1 Axis, 2 Allies, 3 spectator
function vg.player.team(client) end

---@param client integer
---@return boolean
function vg.player.alive(client) end

---@param client integer
---@return boolean
function vg.player.is_bot(client) end

---@param client integer
---@return integer health
---@return integer max_health
function vg.player.health(client) end

---Health of a living player now (1..9999).
---@param client integer
---@param hp integer
---@return boolean
function vg.player.set_health(client, hp) end

---Max health while the mode runs (nil = stock).
---@param client integer
---@param hp integer|nil
---@return boolean
function vg.player.set_maxhealth(client, hp) end

---Movement speed in percent while the mode runs (10..300, nil = stock).
---@param client integer
---@param percent integer|nil
---@return boolean
function vg.player.set_speed(client, percent) end

---Takes every weapon and all ammo.
---@param client integer
function vg.player.strip(client) end

---Gives a weapon (et.WP_*) with exact ammo / clip (default: full).
---@param client integer
---@param weapon integer
---@param ammo? integer
---@param clip? integer
---@param select? boolean
function vg.player.give(client, weapon, ammo, clip, select) end

---@param client integer
---@param weapon integer
function vg.player.take(client, weapon) end

---@param client integer
---@param weapon integer
---@return integer ammo
---@return integer clip
---@return boolean has
function vg.player.ammo(client, weapon) end

---@param client integer
---@param weapon integer
---@param ammo integer
---@param clip integer
function vg.player.set_ammo(client, weapon, ammo, clip) end

---The weapon in hand (et.WP_*).
---@param client integer
---@return integer
function vg.player.weapon(client) end

---Fresh spawn for a living player, back to limbo for a dead one.
---@param client integer
function vg.player.respawn(client) end

-- ------------------------------------------------------------------
-- vg.team
-- ------------------------------------------------------------------

---@class vg.team
vg.team = {}

---Moves a player; the old team is restored when the mode stops.
---@param client integer
---@param team integer
---@return boolean
function vg.team.set(client, team) end

---@param team integer
---@param alive_only? boolean
---@return integer
function vg.team.count(team, alive_only) end

-- ------------------------------------------------------------------
-- vg.timer
-- ------------------------------------------------------------------

---@class vg.timer
vg.timer = {}

---Runs fn(level_time) once after ms (0..86400000). At most 64 timers per server.
---@param ms integer
---@param fn fun(level_time: integer)
---@return integer id
function vg.timer.after(ms, fn) end

---Runs fn(level_time) every ms (50..86400000).
---@param ms integer
---@param fn fun(level_time: integer)
---@return integer id
function vg.timer.every(ms, fn) end

---@param id integer
---@return boolean existed
function vg.timer.cancel(id) end

-- ------------------------------------------------------------------
-- vg.xp
-- ------------------------------------------------------------------

---@class vg.xp
vg.xp = {}

---Battle-sense XP (1..1000, else an error) for a player; reason defaults to "game mode".
---@param client integer
---@param amount integer
---@param reason? string
function vg.xp.add(client, amount, reason) end

-- ------------------------------------------------------------------
-- vg.cvar
-- ------------------------------------------------------------------

---@class vg.cvar
vg.cvar = {}

---A cvar's value; for vg_lua_* the map setting wins.
---@param name string
---@return string
function vg.cvar.get(name) end

---@param name string
---@return integer
function vg.cvar.int(name) end

---Sets a vg_lua_* cvar (others: et.trap_Cvar_Set).
---@param name string
---@param value string|number
function vg.cvar.set(name, value) end
