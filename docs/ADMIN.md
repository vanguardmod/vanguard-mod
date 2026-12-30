# VanguardMod admin system — design

Owner decision (2026-12-05): VanguardMod gets its **own** admin system,
built into the game module (qagame). No Lua suite: release builds were
configured with `FEATURE_LUA=OFF` at the time, and an admin system is too
central to depend on an optional scripting layer (Lua scripts are
available since v0.15.0, but stay optional and admin-loaded). Phase 2 adds the in-game admin
menu on top of the same commands (see [In-game admin menu](#in-game-admin-menu)
and [GUI plan](#gui-plan)).

This document is the design reference. The user-facing description is
chapter 3 ("Server Admin") of the manual
([vanguardmod/vanguard-manual](https://github.com/vanguardmod/vanguard-manual)).

Clean-room note: the design and code are VanguardMod's own. Command
names (`!kick`, `!ban`, `!setlevel`, `!put`, ...) and the idea of
numbered levels with permission letters follow the public documentation
of the "shrubbot" family of admin systems, because ET admins know them
(phase 2 adds `!finger`, `!seen`, `!ac` and `!report` in the same spirit).
No code from closed mods is used; the permission letters are
VanguardMod's own and do **not** match any other mod one to one.

## Contents

- [Overview](#overview)
- [Identity](#identity)
- [Levels and permissions](#levels-and-permissions)
- [Issuing commands](#issuing-commands)
- [Targeting players](#targeting-players)
- [Commands (phase 1)](#commands-phase-1)
- [Commands (phase 2)](#commands-phase-2)
- [Map records](#map-records)
- [Maps](#maps)
- [Word filter](#word-filter)
- [House rules](#house-rules)
- [Custom commands (v0.25.8)](#custom-commands-v0258)
- [Bot control (v0.14.0)](#bot-control-v0140)
- [Game modes: !mode (v0.18.0)](#game-modes-mode-v0180)
- [Server banners (v0.16.0)](#server-banners-v0160)
- [Level editor (v0.16.0)](#level-editor-v0160)
- [In-game admin menu](#in-game-admin-menu)
- [Admin panel](#admin-panel)
- [Admin menu protocol](#admin-menu-protocol)
- [Storage](#storage)
- [Name history](#name-history)
- [Local bans and global bans](#local-bans-and-global-bans)
- [Logging and privacy](#logging-and-privacy)
- [Security](#security)
- [Cvars](#cvars)
- [Code layout and tests](#code-layout-and-tests)
- [GUI plan](#gui-plan)
- [Phase 3](#phase-3)

## Overview

- Players get a **level** (0..N, default 0). Each level has a name, an
  optional greeting and a set of **permissions**.
- Admins type `!commands` in chat (or in the console as `/!command`);
  the server console and rcon run the same commands with unlimited
  rights.
- An admin can only act on players of a **lower** level.
- State lives in two plain text files in the mod's home directory: the
  **levels file** (configuration, hand- or tool-edited) and the
  **admin database** (admins, local bans, mutes, warnings; written by
  the mod). Every action is appended to the **admin log**.

## Identity

Admins and banned players are identified by **`guid_sha256`**: the
lowercase hex SHA-256 of the client's `cl_guid` (etkey hash), computed
by `VG_GuidSha256Hex` in `src/game/vg_hash.c` — the same value the
global ban list and the website (`/vg_link`) use. Consequences:

- The raw `cl_guid` is **never** written to a file or log by the admin
  system. Files and logs only hold the hash.
- A player without a valid `cl_guid` (empty, `unknown`, `NO_GUID`, not
  32 hex characters — validated like `/vg_link` does) has no identity:
  always level 0, cannot be promoted, cannot be banned locally (kick
  still works; IP bans remain available through the engine's `addip`).
- Bots have no identity either (level 0, kick/put/mute work, ban is
  refused).
- In-game lists show a **short id**: the first 8 hex characters of the
  hash. It is enough to tell players apart and to target one
  (`#1a2b3c4d`), and reveals nothing new (the hash is not reversible).
- Website accounts (phase 3): `/vg_link` already ties `guid_sha256` to
  a vanguardmod.com account, so a later website admin panel can grant
  levels per account without any new identity in the mod.

## Levels and permissions

A level is a number (0 = everybody, higher = more trusted), a name, a
greeting and a permission set. Levels are defined in the levels file:

```ini
[level]
level    = 2
name     = Moderator
greeting = ^3Moderator ^7[n] ^3has connected
flags    = help admintest time listplayers kick mute warn put spec999 showbans
```

### Permission names and letters

Every command has a permission named after it. A few permissions are not
commands. Each permission also has a single-letter alias for admins used
to letter strings (key `letters`, see below).

| Permission | Letter | Grants |
|------------|--------|--------|
| `help` | `h` | `!help` |
| `admintest` | `a` | `!admintest` |
| `time` | `t` | `!time`, `!uptime`, `!maplist` (v0.25.8), `!stats`, `!records`, `!rate` (after v0.25.8) |
| `listplayers` | `i` | `!listplayers` |
| `kick` | `k` | `!kick` |
| `ban` | `b` | `!ban` with a duration |
| `permban` | `P` | `!ban` without a duration (permanent) |
| `unban` | `u` | `!unban` |
| `showbans` | `B` | `!showbans` |
| `mute` | `m` | `!mute`, `!unmute` |
| `warn` | `w` | `!warn` |
| `put` | `p` | `!put` |
| `spec999` | `S` | `!spec999` |
| `setlevel` | `s` | `!setlevel` |
| `levlist` | `l` | `!levlist`, `!levinfo` |
| `readconfig` | `G` | `!readconfig` |
| `lock` | `K` | `!lock`, `!unlock` |
| `shuffle` | `f` | `!shuffle` |
| `swap` | `W` | `!swap` |
| `restart` | `r` | `!restart` |
| `map` | `M` | `!map` |
| `nextmap` | `n` | `!nextmap` |
| `cancelvote` | `c` | `!cancelvote` |
| `passvote` | `V` | `!passvote` |
| `rename` | `R` | `!rename` |
| `finger` | `F` | `!finger` (phase 2) |
| `seen` | `E` | `!seen` (phase 2) |
| `adminchat` | `A` | `!ac` / `/ac`, and **receiving** admin chat and player reports (phase 2) |
| `report` | `T` | `!report` (phase 2; meant for everybody) |
| `slap` | `x` | `!slap` (v0.13.0, fun mode only, see [Fun commands](#fun-commands-v0130)) |
| `fling` | `y` | `!fling` (v0.13.0, fun mode only) |
| `launch` | `L` | `!launch` (v0.13.0, fun mode only) |
| `throw` | `o` | `!throw` (v0.13.0, fun mode only) |
| `pip` | `j` | `!pip` (v0.13.0, fun mode only) |
| `pop` | `O` | `!pop` (v0.13.0, fun mode only) |
| `burn` | `U` | `!burn` (v0.13.0, fun mode only) |
| `lol` | `D` | `!lol` (v0.13.0, fun mode only) |
| `war` | `X` | `!war` (v0.14.0, fun mode only, see [Weapon wars and insanity switches](#weapon-wars-and-insanity-switches-v0140)) |
| `insanity` | `N` | `!insanity` (v0.14.0, fun mode only); `!hns` (v0.16.0, see [Hide 'n Seek](#hide-n-seek-hns-v0160)) |

| `bot` | `I` | `!bot` (v0.14.0, Omni-bot control, see [Bot control](#bot-control-v0140)) |
| `banner` | `d` | `!banner` and the admin menu's BANNERS page (v0.16.0, see [Server banners](#server-banners-v0160)) |
| `leveledit` | `C` | `!level` and editing on the admin menu's LEVELS page (v0.16.0, see [Level editor](#level-editor-v0160)); **not** part of `*` |
| `mode` | `g` | `!mode` (v0.18.0, fun mode only, see [Game modes](#game-modes-mode-v0180)); also the console commands `/vg_tj_zone` (Trickjump courses) and `/vg_bp_place` (Blueprint layouts, v0.25.0, see [Blueprint layouts](#blueprint-layouts-vg_bp_place-vg_bp_drop-v0250)) |
| `freeze` | `1` | `!freeze`, `!unfreeze` (v0.25.8, fun mode only, see [More fun commands](#more-fun-commands-v0258)) |
| `disorient` | `2` | `!disorient`, `!orient` (v0.25.8, fun mode only) |
| `gib` | `Q` | `!gib` (v0.25.8, fun mode only) |
| `glow` | `Y` | `!glow` (v0.25.8, fun mode only) |
| `poison` | `v` | `!poison` (v0.25.8, fun mode only) |
| `shake` | `J` | `!shake` (v0.25.8, fun mode only) |
| `rocket` | `4` | `!rocket` (v0.25.8, fun mode only) |
| `moon` | `5` | `!moon` (v0.25.8, fun mode only) |
| `party` | `6` | `!party` (v0.25.8, fun mode only) |
| `switch` | `7` | `!switch` (v0.25.8, fun mode only) |
| `revive` | `H` | `!revive` (v0.25.8, fun mode only) |
| `give` | `e` | `!give`, `!medpack`, `!ammopack` (v0.25.8, fun mode only) |
| `dw` | `3` | `!dw` (v0.25.8, fun mode only) |
| `pause` | `8` | `!pause`, `!unpause` (v0.25.8) |
| `spec` | `q` | `!spec` (v0.25.8) |
| `resetxp` | `9` | `!resetxp` (v0.25.8), `!givexp` (after v0.25.8) |
| `crybaby` | `z` | `!crybaby`, `!chicken` (after v0.25.8, fun mode only) |
| `disguise` | `0` | `!disguise` (after v0.25.8, fun mode only) |
| `immune` | `!` | cannot be targeted by anyone but the console |

Two keys hold the permissions of a level; both are optional and they
add up:

- `letters = ahtik` — one character per permission, as admins of
  letter-based systems are used to. `*` inside the string grants
  everything except `immune` and `leveledit`; after a `-`, the following letters are
  removed (`*-sG`).
- `flags = help kick ban` — permission **names**, space-separated,
  read left to right after `letters`: a name grants it, `*` grants
  everything except `immune` and `leveledit`, `-name` removes
  (`* -setlevel`).

Why two keys and not letters mixed into `flags`: a misspelt name such
as `kik` consists only of valid letters (k, i) and would silently grant
the wrong permissions. Keeping letters in their own key makes every
token unambiguous. `immune` is never part of `*`, so a broad grant
cannot make a level untouchable by accident; the same holds for
`leveledit` (v0.16.0): rewriting the permission table is the owner's
decision and must be granted by name.

Unknown tokens are reported once at load time and ignored.

### Protection rule

An admin may target a player only if the admin's level is **strictly
higher** than the target's level and the target does not have
`immune`. The console/rcon is above every level and ignores `immune`.
`!setlevel` additionally limits the new level to below the admin's own.
Self-targeting is allowed for harmless commands (`!put` yourself) and
refused for kick/ban.

### Default levels

If the levels file does not exist, the mod writes this default and uses
it:

| Level | Name | Flags |
|-------|------|-------|
| 0 | Guest | `help admintest time report` |
| 1 | Regular | + `listplayers seen` |
| 2 | Moderator | + `kick mute warn put spec999 showbans finger adminchat` |
| 3 | Admin | + `ban unban lock shuffle swap restart map nextmap cancelvote passvote rename levlist pause spec` |
| 4 | Senior Admin | `*` (everything but `immune` and `leveledit`) |
| 5 | Server Owner | `* immune leveledit` |

An admin record whose level is not defined in the levels file keeps
its number (protection still works) but has no permissions; the load
reports it.

**Upgrading from phase 1:** the mod writes the default levels only when
the levels file is missing, so an existing `vg_adminlevels.cfg` keeps
its permissions. Levels with `*` get the four new permissions
automatically; for the others add them by hand (or with the config
builder) and run `!readconfig` — at least `report` for level 0, so
players can call an admin.

**Upgrading to v0.25.8:** levels with `*` get the 16 new permissions
automatically; give them to other levels by name. An existing levels file
is not changed.

**Upgrading to v0.13.0:** the eight fun commands (`slap fling launch
throw pip pop burn lol`) are granted only by `*` (levels 4 and 5 of the
default file). Give them to lower levels by name (`flags = ... pip pop`)
if you want; they also need `vg_fun 1` and `vg_fun_tyranny 1`.

**Upgrading to v0.14.0:** `war` and `insanity` are granted only by `*`
as well. They need `vg_fun 1`, but not `vg_fun_tyranny`.

**Upgrading to v0.14.0:** `bot` (`!bot`, letter `I`) is granted only by
`*` as well, so after the update only levels 4 and 5 of the default
file can change the bots. Add `bot` to a lower level's `flags` if your
admins should manage bots, or remove it with `*-I` / `* -bot`.

**Upgrading to v0.16.0:** `banner` (letter `d`) is part of `*`, so
levels 4 and 5 of an existing file can edit the server banners at once.
`leveledit` (letter `C`) is **not** part of `*`: an existing
`vg_adminlevels.cfg` keeps working, but nobody can edit levels in the
game until the owner adds `leveledit` to his level by hand
(`flags = * immune leveledit`) and runs `!readconfig`. Fresh servers
get it on level 5 from the default file.

**Upgrading to v0.18.0:** `mode` (`!mode`, letter `g`) is part of `*`,
so levels 4 and 5 can switch the game mode at once. Add `mode` to a
lower level's `flags` if more admins should, or remove it with `*-g`.
`!hns` keeps the `insanity` permission as before.

## Issuing commands

| Source | Syntax | Rights |
|--------|--------|--------|
| Chat (say, team, fireteam) | `!kick foo spam` | the player's level |
| Client console | `/!kick foo spam` | the player's level |
| Client console, admin chat | `/ac text` (= `/!ac text`) | the player's level |
| In-game admin menu | buttons send `/!kick 3 ...` | the player's level |
| Server console / rcon | `!kick foo spam` or `vg_adm kick foo spam` | unlimited ("console") |
| Bootstrap | `vg_admin_setlevel <player> <level>` | console/rcon only |

- A chat line whose first word is a **known** admin command is
  consumed: it is not shown to other players (an admin's `!ban` must
  not announce itself before it happens), the result is printed to the
  issuer, and public effects are announced by the command. A `!word`
  that is not a command stays normal chat (`!!!`, `!gg`).
- A command the issuer may not use answers "no permission" (logged),
  so probing is visible to admins.
- Muted players can still use admin commands (an admin may be muted by
  mistake; rate limits still apply).
- `!help` lists only the commands the issuer may use; `!help CMD` shows
  the syntax.
- Tab completion (phase 2): at every map start, and whenever the level
  changes, the server sends the client its level and the commands it
  may use (`vgadm_perms`, see [Admin menu protocol](#admin-menu-protocol)).
  cgame registers them as console commands, so `/!k<Tab>` completes to
  `/!kick`, and after a command `<Tab>` offers the names of the
  connected players (names with a blank, `;`, `"` or `\` are left out:
  a crafted name must not run a command in the admin's console; the
  slot number always works).

## Targeting players

A target argument is resolved in this order:

1. **Slot number** — all digits (`!kick 3`). Exact and unambiguous.
2. **Short id** — `#` + at least 4 hex characters of `guid_sha256`
   (`!ban #1a2b3c4d 1d`). Phase 2: `!ban`, `!finger` and `!seen` also
   reach players who are **not connected**: a `#id` that matches nobody
   here is looked up in the database (history, admins, bans, mutes,
   warnings). Offline it needs at least 8 hex digits (the short id) and
   must name exactly one stored identity; a full 64-digit id that is
   stored nowhere (from another server's log or the website) is accepted
   for `!ban`. A connected player always wins over a stored one.
3. **Name** — color codes are stripped and case is ignored. An exact
   name match wins; otherwise a substring match. If more than one
   player matches, nothing happens and the matches are listed with slot
   numbers and short ids, so the admin can repeat the command with the
   slot.

This is the anti-impersonation rule: a player who copies an admin's or
a victim's name can never redirect a command — two equal names are
ambiguous, and the slot/short id are unique.

## Commands (phase 1)

`<player>` = target as above, `<duration>` = number + unit
(`30s`, `10m`, `2h`, `7d`, `1w`, combinable: `1h30m`), or `perm`.
A plain number without a unit is refused (is `7` seven minutes or
seven days?).

| Command | Syntax | What it does |
|---------|--------|--------------|
| `!help` | `[command]` | list allowed commands / show one |
| `!admintest` | | announce your level publicly |
| `!time` | | server time (UTC and local) |
| `!listplayers` | | slot, level, short id, team, mute/warn marks, name |
| `!kick` | `<player> [reason]` | drop the player (no ban) |
| `!ban` | `<player> [duration] [reason]` | local ban; no duration = permanent (needs `permban`) |
| `!unban` | `<ban#>` | remove a local ban by its number |
| `!showbans` | `[page]` | list local bans (number, name, short id, expiry, by, reason) |
| `!mute` | `<player> [duration] [reason]` | mute chat and voice chat; persists across reconnects |
| `!unmute` | `<player>` | lift a mute |
| `!warn` | `<player> <reason>` | warn; shows the player's warning count |
| `!put` | `<player> <r\|b\|s>` | move to axis / allies / spectators (bots: axis / allies only, see below) |
| `!spec999` | | move every player with ping 999 to spectators |
| `!setlevel` | `<player> <level>` | set a connected player's level |
| `!levlist` | | list defined levels |
| `!levinfo` | `<level>` | permissions of one level |
| `!readconfig` | | reload levels file and database |
| `!lock` / `!unlock` | | lock/unlock both teams |
| `!shuffle` | | shuffle teams by XP (restarts the map) |
| `!swap` | | swap teams |
| `!restart` | | restart the map (`map_restart`) |
| `!map` | `<mapname>` | change map (name validated, must exist); the rotation goes on after it (v0.25.8, before that the server stayed on this map) |
| `!nextmap` | | advance the map rotation (`vstr nextmap`) |
| `!pause` / `!unpause` | | referee pause of the running match; it goes on after 10 seconds (v0.25.8) |
| `!spec` | `<player>` | go to the spectators and watch this player; a team locked against spectators stays locked (v0.25.8) |
| `!resetxp` | `<player>` | XP and skills back to zero (v0.25.8) |
| `!maplist` | `[part of a name]` | the maps installed on the server, the running one in green, and the next one of the rotation; for everybody with `time` (v0.25.8) |
| `!uptime` | | how long the server and the map have been running (v0.25.8) |
| `!givexp` | `<player> <1-1000> [skill]` | give XP; skill: `battle` (default), `engineer`, `medic`, `signals`, `light`, `heavy`, `covert`. Needs `vg_fun 1` and a running match; the team score does not change. Permission `resetxp` |
| `!stats` | `[player]` | kills, deaths, headshots, accuracy, revives and damage on this map; without a name your own. Permission `time` |
| `!records` | `[mapname]` | the best players of this server on a map, see [Map records](#map-records). Permission `time` |
| `!maps` | `enable\|disable\|pin\|unpin <maps>`, `date <map> <from> <until>`, `on\|off`, ... | which maps are played, see [Maps](#maps). Permission `map` |
| `!rate` | `[good\|bad]` | say whether you like the map; without a word what the others think. Permission `time` |
| `!spree` | | who is on a kill streak right now, the best streak of the map in brackets, and your own. Permission `time` |
| `!userlist` | `[part of a name]` | the 15 last seen stored players with id, level and last visit. Permission `finger` |
| `!userdelete` | `<#id>` | delete a stored player who is not here: level, names and warnings. Refused while he is banned or muted. Permission `setlevel` |
| `!teamstats` | | both teams side by side: players, kills, deaths, damage, headshots, accuracy, revives. Permission `time` |
| `!country` | `[player]` | the country players connect from (the flag of the scoreboard; IPv6 players and those with `cg_allowGeoIP 0` are "unknown"; off with `g_countryflags 0`). Permission `time` |
| `!resetmyxp` | `yes` | your own XP and skills back to zero. Permission `time` |
| `!dewarn` | `<player\|#id> [all]` | take back the last warning, or all. Permission `warn` |
| `!note` | `<player\|#id> [text]` | write a note about a player for the other admins; without a text read the notes. He learns nothing of it. Kept in the admin file, up to 512 notes. Permission `warn` |
| `!delnote` | `<player\|#id> <number\|all>` | delete a note (numbers: `!note <player>`), or all. Permission `warn` |
| `!baninfo` | `<ban#>` | one local ban in detail: who, when, by whom, until when, why. Permission `showbans` |
| `!subnetban` | `<player\|address[/bits]> [duration] [reason]` | ban a whole network, see [Subnet bans](#subnet-bans). Permission `ban`, for a permanent one also `permban` |
| `!subnets` | `[page]` | list the banned networks. Permission `showbans` |
| `!rmsubnetban` | `<number>` | lift one. Permission `unban` |
| `!cancelvote` / `!passvote` | | cancel / pass the running vote |
| `!rename` | `<player> <new name>` | change a player's name |

#### Subnet bans

For the player who comes back with a new GUID and a new address of the
same provider (after v0.25.8). `!subnetban <player> 7d reason` bans the
network he is in: the /24 of an IPv4 address (256 addresses), the /56 of
an IPv6 address. An admin can also type a range, `!subnetban
192.0.2.0/24 7d`, down to one address (`/32`, IPv6 `/128`) and at most
`/16` (IPv6 `/32`).

- **It can hit neighbours** of the same provider, so use a duration.
- Stored admins (level above 0) always get in. Nobody can ban the network
  he is in himself. Bots and local players are never affected.
- Everybody from that network who is on the server is dropped at once.
- The list is in `vg_subnetbans.txt` next to the admin database and holds
  only the ranges, never a player's address. `!readconfig` reads it
  again. With a broken line in it the file is not changed any more until
  the line is repaired.

*Deutsch:* `!subnetban` sperrt das ganze Netz eines Spielers, `!subnets`
zeigt die Liste, `!rmsubnetban` hebt auf. Das kann auch Nachbarn beim
selben Anbieter treffen, also besser mit Dauer benutzen. Admins kommen
immer rein.

Bots never go to the spectators: `!put <bot> s` (also the admin menu's
PUT SPEC button) is refused. Stock Omni-bot scripts keep their weapon
and class tables only for Axis and Allies; a spectator bot makes them
fail (`getind` / `setind` errors), Omni-bot then drops the bot and its
bot manager adds another one. Lower `bot maxbots` to have fewer bots.
`!spec999` skips bots for the same reason.

Warnings expire after `vg_admin_warnexpire`; with `vg_admin_warnlimit`
> 0, reaching the limit kicks the player automatically.

Skipped on purpose: joke commands (`!slap`, `!lol`, `!gib`, ...).

## Commands (phase 2)

| Command | Syntax | What it does |
|---------|--------|--------------|
| `!finger` | `<player\|#id>` | level and level name, short id, online slot or "offline", first/last seen (UTC), aliases, active warnings, mute and local ban with end time. Read-only: no protection rule, self allowed |
| `!seen` | `<name\|#id>` | searches every stored name (old aliases too, color codes and case ignored), newest visit first, at most 5 lines: short id, newest name, "online now (slot n)" or "3d 4h ago", other names |
| `!ac` | `<message>` | admin chat: goes to every connected player whose level has `adminchat` and to the server console; also `/ac <message>`; logged |
| `!report` | `<player> <reason>` | sends "X reports Y (slot, short id): reason" to every connected admin with `adminchat`; the reporter learns how many admins got it ("no admin is online, logged" otherwise); logged. No protection rule (reporting an admin must be possible), no self-report, one report per 30 s per player |
| `!ban` | `#<id> [duration] [reason]` | offline ban: same duration and `permban` rules and the same protection rule (the stored level counts); nobody is dropped, the ban applies at the next connect. Confirmed to the issuer only (an absent player is not named in public chat) |

## Fun commands (v0.13.0)

Code: `src/game/g_vg_fun_admin.c`; headless test
`tests/fun_c/admin_smoke.sh`. The classic "tyranny" toys, for fun
servers only. Each command needs **all** of:

1. its own permission (table above; default only via `*`);
2. `vg_fun 1` **and** `vg_fun_tyranny 1`. `vg_fun_tyranny` is a fun
   cvar, so on a cup server (`vg_fun 0`) it is always off, whatever is
   written in it, and maps cannot set it;
3. a per-admin cooldown (`vg_fun_tyranny_cooldown`, ms; the console has
   none) and, for the target `all`, `vg_fun_tyranny_all 1`;
4. the protection rule: higher or equal levels and `immune` players are
   never affected, also not by `all` (silently skipped there).

Every use is announced to everybody in the chat (players should know
it was an admin, not a bug) and written to the admin log, one line per
target. Not during the intermission. Targets must be alive on a team
(`!pip` also works on wounded players).

| Command | Syntax | What it does |
|---------|--------|--------------|
| `!slap` | `<player\|all>` | `vg_fun_tyranny_slap_damage` damage (default 10, never lethal unless `vg_fun_tyranny_slap_kill 1`) and a push of `vg_fun_tyranny_slap_force` in a random direction |
| `!fling` | `<player\|all>` | throws the player in a random direction at `vg_fun_tyranny_fling_speed` (default 1500); the landing can hurt (normal fall damage) |
| `!throw` | `<player\|all>` | the same along his view direction |
| `!launch` | `<player\|all>` | the same straight up |
| `!pip` | `<player\|all>` | a harmless shower of sparks at his feet |
| `!pop` | `<player\|all>` | knocks his helmet off (the stock helmet loss, no damage); "no helmet left" if it is already gone |
| `!burn` | `<player\|all>` | sets him on fire like a flamethrower hit (stock burn damage, can kill; counts as self-inflicted) |
| `!lol` | `<player\|all>` | drops a ring of `vg_fun_tyranny_lol_count` (default 6, max 16) live grenades of his team around him; they are his grenades (his kills, friendly-fire rules apply). Refused while fewer than 128 entity slots are free |

| Cvar | Default | Range | Meaning |
|------|---------|-------|---------|
| `vg_fun_tyranny` | `0` | 0/1 | the switch; needs `vg_fun 1` |
| `vg_fun_tyranny_cooldown` | `2000` | 0..60000 ms | per-admin wait between two fun commands |
| `vg_fun_tyranny_all` | `0` | 0/1 | allow `all` as target |
| `vg_fun_tyranny_slap_damage` | `10` | 0..100 | slap damage |
| `vg_fun_tyranny_slap_kill` | `0` | 0/1 | a slap may kill |
| `vg_fun_tyranny_slap_force` | `400` | 0..2000 | slap push (units/s) |
| `vg_fun_tyranny_fling_speed` | `1500` | 100..3000 | fling/throw/launch speed (units/s) |
| `vg_fun_tyranny_lol_count` | `6` | 1..16 | grenades of `!lol` |

They work typed (`!slap name`), from the console (`vg_adm slap 3`) and
from the **FUN page** of the admin menu (FUN tab, see
[FUN panel](#fun-panel-v0130)).

### More fun commands (v0.25.8)

Same rules as above: permission, `vg_fun 1`, `vg_fun_tyranny 1`, cooldown,
protection rule, `all` only with `vg_fun_tyranny_all 1`; never on a cup
server. Code: `src/game/g_vg_fun_fx.c`. No client change is needed, ET
2.60b players see the effects too.

| Command | Arguments | Effect |
|---------|-----------|--------|
| `!freeze` | `<player\|all> [seconds]` | cannot move, look or shoot, and cannot be hurt meanwhile; the same command again lets one player go |
| `!unfreeze` | `<player\|all>` | let go |
| `!disorient` | `<player\|all> [seconds]` | view upside down; again = back to normal |
| `!orient` | `<player\|all>` | view back to normal |
| `!glow` | `<player\|all> [seconds]` | coloured light in the team's colour; again = off |
| `!moon` | `<player\|all> [seconds]` | a quarter of the gravity; again = off |
| `!poison` | `<player\|all> [seconds]` | 5 health points per second (default 10 s, at most 60, can kill); a health pack or `!medpack` cures |
| `!shake` | `<player\|all> [seconds]` | shakes the screen (default 5 s, at most 60) |
| `!gib` | `<player\|all>` | blows him to pieces, also while frozen or spawn-protected |
| `!rocket` | `<player\|all>` | flies up with sparks and explodes; the explosion hurts nobody else |
| `!party` | `[seconds\|off]` | everybody: changing colours, half gravity and harmless fireworks (default 30 s, at most 120) |
| `!switch` | `<player> <player>` | the two swap places (both alive and standing) |
| `!revive` | `<player\|all>` | revives the wounded (not from limbo) |
| `!give` | `<player\|all> <health\|ammo\|charge\|helmet\|all>` | full health, ammo, a full charge bar, the helmet, or everything |
| `!medpack` / `!ammopack` | `<player\|all>` | short for `!give ... health` / `ammo` |
| `!dw` | `<player\|all>` | drops the primary weapon |
| `!crybaby` | `<player\|all> [seconds]` | cries like a baby, for everybody nearby to hear; again = off (after v0.25.8) |
| `!chicken` | `<player\|all> [seconds]` | clucks like a chicken; again = off (after v0.25.8) |
| `!disguise` | `<player\|all>` | wears the enemy's uniform, whatever his class, until he shoots or dies; again = off. Not for a carrier of the objective (after v0.25.8) |

- `vg_fun_tyranny_time` (default `30`, 1..600): seconds of `!freeze`,
  `!disorient`, `!glow`, `!moon`, `!crybaby` and `!chicken` when none
  are given.
- Every effect ends with the player's life, at the intermission and when
  `vg_fun_tyranny` is switched off. A match pause stops the clocks.
- `!revive`, `!give`, `!dw`, `!switch` and `!disguise` are refused while a game mode
  runs: Gun Game, Freeze Tag and the others have their own rules for
  weapons and lives.
- `!freeze` is not the bot freeze of the BOT FREEZE page (test aid for
  bots) and not Freeze Tag.

*Deutsch:* Weitere Spaßbefehle, gleiche Regeln wie oben: einfrieren,
Bild auf den Kopf, leuchten, Mondschwerkraft, vergiften, wackeln,
zerfetzen, Rakete, Party für alle, Plätze tauschen, wiederbeleben,
Leben/Munition geben, Waffe fallen lassen. Dauer in Sekunden als zweites
Argument, sonst `vg_fun_tyranny_time` (30). Alle Effekte enden mit dem
Tod des Spielers.

`!crazygravity [on|off]` and `!crazyspeed [on|off]` (after v0.25.8) switch
`vg_fun_crazygravity` and `vg_fun_crazyspeed`: every 30 seconds a new
random gravity or running speed for everybody. They change a server
setting, so they need the permission `insanity` and `vg_fun 1`, not
`vg_fun_tyranny`.

## Map records

After v0.25.8. At the end of a map the best human player per kind goes
into `vg_records.txt` in the server's `vanguard/` folder: most kills, most
headshots, most damage, most revives and best accuracy (from 100 shots).
A beaten record is announced to everybody; `!records [mapname]` shows
them.

- `vg_records` (default `1`): `0` = no records, no file.
- Kills against bots count. Bots themselves never get a record.
- Only in the normal game with one map at a time (objective and map
  vote). Not in a campaign, stopwatch or a game mode, where the numbers
  mean something else. No revive records with `vg_fun_poison 1`.
- **Data:** map, value, date and the player's name; no id and no IP
  address. `!userdelete` does not touch this file. Delete a line, or the
  whole file to start over; no restart needed.

*Deutsch:* Am Ende einer Karte werden die Besten in `vg_records.txt`
gespeichert (Kills, Kopftreffer, Schaden, Wiederbelebungen,
Trefferquote). `!records` zeigt sie, `vg_records 0` schaltet das ab. Datei
löschen = von vorn anfangen. Gespeichert wird nur der Name, keine Id und
keine IP.

## Maps

Which maps does the server play, when, and which of them do the players
like? Everything is off by default; with `vg_maps 0` nothing changes.

| Cvar | Default | Meaning |
|---|---|---|
| `vg_maps` | `0` | 1 = the server counts how often and when a map is played and with how many players, writes `maplist.txt`, and offers only active maps in the map vote (`g_gametype 6`) and in `/callvote map` |
| `vg_maps_rotation` | `0` | 1 = the next map is the active one that has waited longest, instead of the order in the server config. In the normal game and with map voting; campaign, stopwatch, last man standing and a map veto keep their own order |
| `vg_maps_rate` | `0` | 1 = in warmup the players are asked "Do you like this map?" and answer with the vote keys, or at any time with `!rate good` / `!rate bad` |

A map is **active** when it is installed, switched on and, if it has
days, in them. New maps are switched on. A map that is switched off stays
on the server; admins can still go to it with `!map`.

| Command | Effect |
|---|---|
| `!maps` | how many maps are active, and the next one |
| `!maps on` / `off` | `vg_maps` (also `!maps rotation on`, `!maps rate on`) |
| `!maps enable <maps>` / `disable <maps>` | switch maps on or off, blanks or commas between them |
| `!maps pin <maps>` / `unpin <maps>` | always in the map vote (as `vg_mapvote_include`) |
| `!maps date <map> <from> <until>` | play it only between these days; `!maps date <map> always` takes them away |
| `!maps write` | write `maplist.txt` now |

Days: `12-01`, `01.12.` = every year, also over New Year (`!maps
date my_xmas 12-01 01-06`); `2026-12-01` or `01.12.2026` = only once. The
clock of the server counts.

**MAPS page** of the admin menu (MAPS tab or `/vg_adminmenu maps`): the
list with all numbers and a search field. SWITCH ON / OFF (or a double
click) and PIN only mark a map in yellow, SAVE sends all marks at once.
At the right are the days of the selected map and the three switches of
the server.

**What is counted:** a map counts as played when its round ends, or when it
is left after five minutes, and only if there were human players. The
average counts the humans in the teams.

**Map vote:** without `vg_maps` the vote only knows the first 64 map files.
With it every active map has the same chance, however many there are, and
`g_minMapAge` goes by the numbers above. `g_excludedMaps` still works.

**Files** in the mod folder: `maplist.txt`, the list for people, written at
the start and the end of every map (one line per map, so 500 maps stay
under 100 KB); `vg_maps.txt`, switches and numbers (edit it only while the
server is stopped); `vg_mapratings.txt`, who rated what, so that everybody
counts once per map - only the first eight characters of the hashed GUID,
no name and no IP address. Deleting it keeps the totals.

A map name with blanks or other signs that are not safe in a console
command is not in the list; the server console names it at the start.

## Word filter

Stars out words in the chat and in player names. Off while the lists are
empty (the default). Works in fun mode and on cup servers. *Deutsch weiter
unten.*

| Cvar | Default | Meaning |
|---|---|---|
| `vg_censor` | `""` | words for the chat, separated by commas |
| `vg_censor_names` | `""` | words for player names |
| `vg_censor_allow` | `""` | words that are fine although an entry hits them |
| `vg_censor_tolerant` | `1` | 1 = also find disguised words |
| `vg_censor_penalty` | `0` | what happens to the player, see below |
| `vg_censor_mutetime` | `60` | seconds of the mute |
| `vg_censor_xp` | `5` | XP he loses |

**Words.** An entry is a whole word, upper and lower case are the same:
`ass` hits "you ASS!" but not "assassin". `*` stands for any letters or
none, `?` for exactly one:

```
set vg_censor       "ass, *fuck*, b?tch, go home"
set vg_censor_allow "fuckingham"
```

Up to 128 entries of up to 30 letters per list, and at most about 1000
characters per list; the server console says how many entries it left out.

**Tolerant** finds `a$$`, `a55`, `asss`, `a.s.s` and `a s s`, too. Plain
numbers are never hit ("455 hp"), and colour codes never hide a word.
`vg_censor_allow` is always compared exactly. The time per chat line has a
fixed upper limit whatever a player types, which is why there are no regular
expressions.

**Where:** global, team and fireteam chat and the text of voice chats;
renames and the name at the connect. The log shows the starred text and one
extra line with the original:
`vg_censor: chat client=3 word="ass" text="..."`.

**Penalty**, add up:

| Value | Penalty |
|---|---|
| 1 | dies |
| 2 | is kicked (bad name only) |
| 4 | is blown to pieces |
| 8 | is muted for `vg_censor_mutetime` seconds |
| 16 | loses `vg_censor_xp` XP, but never a skill level |
| 32 | burns |

1, 4, 16 and 32 change the match and are left out on cup servers
(`vg_fun 0`). A bad name is punished once, not with every settings change.
The mute is the one of `!mute`: it survives a reconnect and `!unmute` lifts
it. With `vg_admin 0`, or for a player without an id, it ends with the map
at the latest. Admins with the permission `immune` are not filtered. Bots
are filtered but never punished.

Code: `src/game/g_vg_censor_core.{c,h}` (matching, test `tests/censor/`),
`g_vg_censor.c`.

*Deutsch:* Der Wort-Filter ersetzt Wörter im Chat (`vg_censor`) und in Namen
(`vg_censor_names`) durch Sterne. Ohne Liste ist er aus. Ein Eintrag trifft
nur das ganze Wort; `*` steht für beliebig viele Buchstaben, `?` für genau
einen. `vg_censor_allow` nimmt Wörter aus. Mit `vg_censor_tolerant 1` findet
er auch `a$$`, `a55`, `asss`, `a.s.s` und `a s s`. Strafen in
`vg_censor_penalty` zusammenzählen: 1 stirbt, 2 Kick (nur Namen), 4 zerfetzt,
8 stumm für `vg_censor_mutetime` Sekunden, 16 verliert `vg_censor_xp` XP,
32 brennt. Auf Cup-Servern (`vg_fun 0`) entfallen 1, 4, 16 und 32. Admins
mit dem Recht `immune` sind ausgenommen.

## House rules

Settings for running a server: private messages, limits against spam and
abuse, XP that wears off, votes, settings by number of players, notices, a
watermark and a menu of your own. **All off by default.** They work with
`vg_fun 0` too. A change counts within half a second; the files are read at
map start. *Deutsch weiter unten.*

### Players

| Cvar | Default | Meaning |
|---|---|---|
| `vg_privatemsg` | `0` | 1 = private messages: `/m <player> <text>`, `/mt` for team mates only, `/r <text>` to answer |
| `vg_ignore_max` | `-1` | how many players somebody can `/ignore` per map, -1 = no limit |
| `vg_rename_max` | `-1` | name changes per map, -1 = no limit; admins with `rename` are free |
| `vg_mute_rename` | `1` | 0 = no name change while muted |
| `vg_ip_max` | `0` | players from the same address at a time, 0 = no limit |
| `vg_level_min` | `0` | admin level needed to join, 0 = everybody |
| `vg_kick_ban` | `0` | how long `!kick` keeps a player out (`90`, `15m`, `3h`, `2d`) |
| `vg_teamhits_kick` | `0` | percent of a player's hits that may be on team mates before he is kicked, 0 = off |
| `vg_teamhits_min` | `6` | hits before that counts |
| `vg_teamhits_ban` | `0` | how long that kick keeps him out |
| `vg_dropmsg` | `""` | text behind every kick and ban message, e.g. where to complain |
| `vg_admin_hidden` | `""` | ids (as in `!listplayers`) of admins who are shown as level 0 and without a country flag |

A private message may name several players (part of a name) and is held to
the mute, the word filter, the flood protection and the ignore list. The
text is not written to the game log; a server with `developer 1` shows every
command a player types. Flame hits count a tenth and mines half in
`vg_teamhits_*`, a revive takes two team hits off, admins with `immune` are
never kicked, and `/teamhits` shows a player his own numbers.

### XP

| Cvar | Default | Meaning |
|---|---|---|
| `vg_xp_max` | `0` | at this many XP a player starts again from 0, 0 = never |
| `vg_xp_warn` | `90%` | from where he is warned: `90%`, `950` or `-75` (75 before), 0 = no warning |
| `vg_xp_max_bots` | `0` | the same limit for bots |
| `vg_xp_decay` | `0` | XP every skill loses per minute while playing |
| `vg_xp_decay_floor` | `0` | no skill falls below this |
| `vg_xp_decay_class` | `1` | 0 = the skill of the class he plays does not decay |
| `vg_xp_decay_keep` | `0` | skills that never decay: 1 battle sense, 2 engineering, 4 first aid, 8 signals, 16 light weapons, 32 heavy weapons, 64 covert ops |

Not in warmup, for spectators, in Last Man Standing or in a game mode.

`vg_xp_idle` (`0`): no XP for killing a player who has not moved, looked around
or fired for this many seconds. Bots always count as awake.

### Votes

| Cvar | Default | Meaning |
|---|---|---|
| `vg_vote_timelimit_max` | `0` | the longest time limit players can vote, in minutes (then also not 0 = endless); referees are free. 0 = no limit |
| `vg_vote_block` | `""` | seconds from the start of the map before a vote is possible: `nextmap=300 map=600 *=60` (`*` = all others) |
| `vg_vote_wait` | `0` | seconds between two votes of one player |
| `vg_vote_mute` | `0` | how long a voted mute lasts (`3h`), 0 = as before: until he leaves |
| `vg_vote_teams` | `0` | 1 = admins with `cancelvote` see how each team voted, 2 = everybody |
| `vg_vote_custom` | `0` | 1 = votes of your own, `/callvote custom <name>`, from `vg_votes.cfg` |
| `vg_mapvote_include` | `""` | maps that are always in the map vote (`oasis radar`), whatever `g_excludedMaps`, `g_minMapAge`, the player numbers or the draw for the `g_maxMapsVotedFor` places say; never the map just played. More of them than places: the draw decides among them |

`vg_votes.cfg` has the format of the [custom commands](#custom-commands-v0258):

```
[command]
command = panzer
exec    = set team_maxRockets 0
desc    = No more panzerfausts
```

`desc` is what the players read; with `levels` only these admin levels may
call it.

### Settings by number of players

`vg_playercfg "players.cfg"` runs the lines of the file that fit the players
in the two teams, at map start and when the number has changed for ten
seconds. Bots count; `vg_playercfg_bots 0` leaves them out.

```
set g_friendlyFire 1

[players 0-10]
set team_maxMortars 0
[/players]

[players 11-*]
set team_maxMortars 1
[/players]
```

Lines outside a block always run. A block with a broken head is skipped and
named on the console. The three files of this section are only read from the
server's disk, never out of a pk3: a downloaded map cannot bring its own.

### An empty server

`vg_empty_exec "exec public.cfg"` with `vg_empty_time 10` runs that line on the
server console ten minutes after the last player has left (bots do not count):
load a config, change the map, or `quit` where the host restarts the server. It
runs once, then not again before somebody has been here. After a server start
it waits for the first player, so a `quit` cannot loop.

### Names, teams, chat, mines

| Cvar | Default | Meaning |
|---|---|---|
| `vg_name_min` | `0` | shortest name, colours and blanks do not count. Who joins with a shorter one is called "Player 3" until he takes a longer one |
| `vg_teamchange_wait` | `0` | seconds between two changes of the side during the match. The first team of a player and going to the spectators are always free; admins can move him any time |
| `vg_balance` | `0` | from this difference on (at least 2) the teams are evened: the next player of the bigger team who dies goes to the other side, of several the one who joined last. Everybody is told first. Each player at most once, bots too, never a referee; not in Last Man Standing and game modes other than Team Deathmatch. 0 = off |
| `vg_balance_time` | `30` | seconds the teams have to be uneven before that |
| `vg_chat_shortcuts` | `0` | 1 = in a chat line `[h]` becomes the player's health, `[a]` his ammo, `[w]` weapon, `[c]` class, `[l]` place on the command map, `[k]` who killed him last, `[v]` whom he killed last, `[n]` his name |
| `vg_mine_charge` | `1` | who gets charge back when a landmine is taken back instead of armed: 1 = whoever does it (stock, which lets players hand their charge on), 2 = only the one who threw it, 0 = nobody. Works on cup servers |

### Inactivity and notices

| Cvar | Default | Meaning |
|---|---|---|
| `vg_inactive_follow` | `0` | 1 = spectators who watch a player are not dropped for inactivity |
| `vg_inactive_always` | `0` | 1 = `g_spectatorInactivity` drops spectators also while the server is not full |
| `vg_inactive_admins` | `0` | 1 = admins with `immune` are left alone |
| `vg_objective_notice` | `0` | 1 = everybody reads who built, planted, defused or destroyed what |
| `vg_mine_notice` | `0` | found landmines: 0 a notice for each, 1 one sum when the binoculars go down, 2 none, 3 both |
| `vg_gib_notice` | `0` | 1 = everybody reads who gibbed whom |
| `vg_obituary` | `1` | 0 = nobody reads who killed whom |
| `vg_lastkill` | `0` | 1 = in the intermission everybody reads the last kill of the round |
| `vg_start_sound` | `""` | a sound for the start of the round: `sound/....wav` or `.ogg` that the clients have (a pk3 of yours). Each player hears it once when he is in the game, so nobody misses it while the map loads (up to 45 seconds after the start) |
| `vg_uneven_diff` | `0` | from this difference on everybody is told that the teams are uneven, 0 = off |
| `vg_uneven_time` | `30` | seconds between two of these |

### Watermark and your own menu

| Cvar | Default | Meaning |
|---|---|---|
| `vg_watermark` | `""` | a picture at the bottom right, by its path in a pk3 of yours (`watermark/logo`), twice as wide as high |
| `vg_watermark_time` | `0 0` | seconds until it fades and how long the fading takes, 0 = it stays |
| `vg_servermenu` | `0` | 1 = `/servermenu` opens up to nine lines from `vg_servermenu.cfg`, chosen with the number keys |

One line per entry, `text | command`:

```
Records of this map | !records
Play the next map | callvote nextmap
```

The command goes to the server as if the player had typed it and is never
run on his own machine; only commands the server knows are taken (admin
commands with `!`, `say`, `callvote`, `team`, `class` ...). The server writes
an example file when there is none.

### On the player's side

| Cvar | Default | Meaning |
|---|---|---|
| `cg_vgWatermark` | `1` | 0..1, how strong the server's watermark is drawn |
| `cg_vgDynamite` | `1` | 0 = no dynamite list (`vg_fun_dynamite_timer`) |
| `cg_vgStance` | `0` | 1 = the word "crouched" or "prone" above the health |
| `cg_vgWeaponList` | `-1` | small list of the carried weapons: -1 after a number key on servers with [kinds of mines](VG_FUN_MODE.md#kinds-of-mines-and-smoke-grenades), 0 never, 1 after a number key, 2 after every change, 3 always; more settings [there](VG_FUN_MODE.md#the-weapon-list-on-the-screen) |
| `cg_vgNextWeapon` | `0` | weapon after the panzerfaust, a smoke grenade or adrenaline: 0 stock order, 1 knife, 2 pistol, 3 main weapon, 4 grenade, 5 the one before |
| `cg_vgGrenadeWarning` | `1` | 0 = no grenade warning (`vg_fun_grenade_warn`) |
| `cg_vgWoundedNames` | `1` | 0 = no names over wounded team mates (`vg_fun_wounded_names`) |
| `cg_vgFollowFireteam` | `0` | whom you watch from limbo: 1 your fireteam first, 2 only your fireteam |
| `cg_vgEffectDistance` | `0` | bullet marks and smoke farther away than this are not drawn, 0 = all |

Code: `src/game/g_vg_house.c`, `g_vg_house_more.c`, `g_vg_house_core.{c,h}` (test
`tests/house/`), `src/cgame/cg_vg_extras.c`.

*Deutsch:* Hausregeln für den Betrieb eines Servers, **ab Werk alle aus**,
auch auf Cup-Servern nutzbar. **Spieler:** private Nachrichten
(`vg_privatemsg 1`, dann `/m Name Text`, `/mt`, `/r`), Grenzen für `/ignore`,
Namenswechsel und Spieler pro Adresse, Mindest-Level zum Betreten, Sperrzeit
nach `!kick`, Kick bei zu vielen Treffern auf Mitspieler, Zusatztext bei Kick
und Bann, unsichtbare Admins. **XP:** Neustart bei einer Höchstzahl mit
Vorwarnung, XP-Verfall pro Minute. **Abstimmungen:** Sperrzeit nach
Map-Start (`vg_vote_block "nextmap=300 *=60"`), Wartezeit pro Spieler, Dauer
einer abgestimmten Stummschaltung, Ergebnis nach Teams, eigene Abstimmungen
aus `vg_votes.cfg`, Maps, die immer zur Wahl stehen. **Einstellungen nach
Spielerzahl:** `vg_playercfg` mit Blöcken `[players 0-10]` ... `[/players]`.
**Meldungen:** Missionsziele, gefundene Minen als Summe, Zerfetzte, ungleiche
Teams, Todesmeldungen abschaltbar. **Untätigkeit:** Zuschauer und Admins
ausnehmen. **Wasserzeichen** (`vg_watermark`) und ein **eigenes Menü** des
Servers (`/servermenu`, Datei `vg_servermenu.cfg`). Spieler stellen selbst
ein: `cg_vgWatermark`, `cg_vgDynamite`, `cg_vgStance`, `cg_vgWeaponList`,
`cg_vgFollowFireteam`, `cg_vgEffectDistance`. **Außerdem für den Server:** letzter Abschuss der
Runde (`vg_lastkill`), Ton zum Start (`vg_start_sound`), Teams ausgleichen
(`vg_balance`), Kürzel wie `[h]` im Chat (`vg_chat_shortcuts`), Namenslänge
(`vg_name_min`), Wartezeit beim Teamwechsel (`vg_teamchange_wait`), Befehl für
den leeren Server (`vg_empty_exec`, `vg_empty_time`), keine XP für untätige
Opfer (`vg_xp_idle`), längste Spielzeit per Abstimmung
(`vg_vote_timelimit_max`), Ladung zurückgenommener Minen (`vg_mine_charge`) und
Notizen zu Spielern (`!note`, `!delnote`).

## Custom commands (v0.25.8)

Your own `!` commands live in `vg_admincmds.cfg` in the server's
`vanguard/` folder. The server writes a commented example when the file is
missing; `!readconfig` loads changes.

```
[command]
command = pizza
exec    = cp "[n] ^7orders a big pizza for everyone!"
desc    = order a pizza
levels  = 1 2 3 4 5

[command]
command = hug
exec    = cp "[n] ^7hugs [1?]^7!"
desc    = hug a player
syntax  = <player>
levels  = 1 2 3 4 5
```

| Key | Meaning |
|-----|---------|
| `command` | name without `!`: a-z and 0-9, up to 20 characters |
| `exec` | one server console line |
| `levels` | **every** admin level that may use it (`0` = everybody without a level; higher levels are not added by themselves) |
| `desc`, `syntax` | shown by `!help <command>` (optional) |

Placeholders in `exec`: `[n]` name and `[i]` slot of the player who typed
it, `[1]` to `[9]` his words, `[1?]` to `[9?]` the matching player's name
(no match = a message, nothing runs). At most 32 commands.

- A built-in command always wins; a custom one with its name is ignored
  and reported in the console.
- Names and typed words lose every quote, `;`, `$`, `/`, `*`, `%` and
  backslash before they reach the console, so a player cannot add a
  second command. Still put them inside quotes, and never write
  `exec = [1]`: that would let the player choose the command.
- **`exec` runs with full console rights**, whatever the level of the
  player. Give a command that changes settings only to levels you trust.
- The file is read from the folder only, never from a pk3: a downloaded
  map cannot bring commands of its own.
- Same rate limit and admin log as the other commands.

*Deutsch:* Eigene Befehle stehen in `vg_admincmds.cfg` (Beispiel wird
automatisch angelegt, `!readconfig` lädt neu). `levels` muss **jedes**
erlaubte Level nennen. `exec` läuft mit vollen Konsolenrechten, also
Befehle, die etwas verstellen, nur vertrauten Leveln geben.

## Weapon wars and insanity switches (v0.14.0)

`!war [mode|off]` sets the weapon war (`vg_fun_weaponwar`, from the
next spawn) and `!insanity [feature] [0|1]` lists or switches the
"insanity" fun features (instant spawn, unlimited ammo, unlimited
charge, rocket/mortar cam, guided/homing rockets, dog tags, poison,
killer health, kickable dynamite, killer cam). Without arguments both
show the current state.

- They can only set the cvars of their two tables (the whitelist in
  `src/game/bg_vg_funwar.c`); a cvar name is never taken from the admin.
- Gates: the permission (`war` / `insanity`, only `*` by default), fun
  mode (`vg_fun 1`; on a cup server they refuse with a message), not
  during the intermission. No `vg_fun_tyranny` and no target: they
  change server settings like rcon, nobody is hurt.
- Every change is announced to all players and written to the admin
  log (`war smoke`, `insanity ammo 1 (vg_fun_infiniteammo 0 -> 3)`).
  Since v0.15.0 the announcement names the switch in each player's
  language ("insanity: wahke switched on: killer cam", German
  "Insanity: wahke hat eingeschaltet: Killerkamera") instead of the
  command word; the log keeps the command word.
- Modes, switch names and what each one sets: `docs/VG_FUN_MODE.md`,
  section "Weapon wars, cameras, `!war` and `!insanity` (v0.14.0)".
- **Fire support (v0.25.0):** `!insanity firesupport
  <default|1-600|nolimit>` (aliases `fire`, `arty`, `airstrikes`) sets
  `vg_fun_nocharge_firesupport`, the airstrike / artillery budget per
  team and minute while no charge cost is on (default 30; never lower
  than the stock budget). Its value words are a whitelist of their own
  (`vg_FS_Parse`, `src/game/bg_vg_funwar.c`); same permission
  `insanity`, gates, announcement and log line (`insanity firesupport
  (vg_fun_nocharge_firesupport 30 -> 60)`). Details:
  `docs/VG_FUN_MODE.md`, "Fire support with no charge cost".
- **Aim down sights (v0.25.0):** `!insanity ads` (aliases
  `aimdownsights`, `ironsights`, `sights`) switches `vg_fun_ads`; the
  strength (`vg_fun_ads_spread`, `_speed`, `_zoom`, `_time`, `_weapons`)
  stays as configured. Announced as "aim down sights" (German "Zielen
  über Kimme und Korn"). Since the owner's sniper decision (2026-12-13)
  the default weapon mask is `23`: the covert ops' sniper rifles (K43,
  Garand, bit 32) and the FG42 (bit 64) do not aim unless you add them
  (`vg_fun_ads_weapons 119` = every group); bit 8 is retired, so a
  `31` saved by a dev3 server means the same as the new default.
  `/vg_funinfo` names the sniper rifles / FG42 while they are on.
  Players aim with the stock Alt Weapon key (MOUSE2) on weapons without
  an alt function, or with a `+vg_ads` key. Details:
  `docs/VG_FUN_MODE.md`, "Fun mode: aim down sights".

## Hide 'n Seek: `!hns` (v0.16.0)

`!hns` shows the state of the fun mode Hide 'n Seek (switch, round,
phase, time left, seeking team, hiders left, round wins). `!hns on|off`
switches it (`vg_fun_hns`; exactly like `!insanity hns 1/0`, same
permission `insanity`, same gates and announcement), `!hns restart`
cancels the running round (logged as aborted, e.g. when a hider is stuck
in a wall) and the next one starts after the short pause. Not in Last
Man Standing. The FUN panel has a **HIDE+SEEK** button in the weapon-war
row. Rules, settings, bots and log lines: `docs/VG_FUN_MODE.md`, section
"Hide 'n Seek (v0.16.0)".

## Bot control (v0.14.0)

Code: `src/game/g_vg_admin_bot.c` (command, state cache), the parser in
`src/game/g_vg_admin_core.c` (`vg_Admin_BotParse`,
`vg_Admin_BotConsole`) and the Omni-bot glue in
`src/game/etbot/g_etbot_interface.cpp`. `!bot` lets an admin control
the Omni-bots without rcon: one permission, `bot` (letter `I`), for all
subcommands - a level that may change the bot count may also look at
it. Default only for levels 4 and 5 (`*`): the bot population changes
the game for everybody, and Omni-bot keeps it across map changes (it
saves its settings to `omni-bot.cfg`).

| Subcommand | Syntax | What it does |
|------------|--------|--------------|
| `status` | `!bot` or `!bot status` | bots (Axis/Allies), human players, slots; minbots, maxbots, difficulty, move skill; team balance and humans vs bots. Not logged |
| `add` | `!bot add [auto\|axis\|allies] [any\|soldier\|medic\|engineer\|fieldops\|covertops]` | one more bot; without team and class Omni-bot chooses both. Short forms `r`/`b`, `s`/`m`/`e`/`f`/`c` and the numbers 0..2 / 0..5 also work |
| `kick` | `!bot kick <slot\|name>` | kicks one **bot**; a human is refused ("use !kick for players", which has the protection rule, reason and ban options) |
| `kickall` | `!bot kickall` | sets minbots and maxbots to off (-1) and kicks every bot - without the first two Omni-bot would add bots again within seconds (the stock vote menu does the same) |
| `minbots`, `maxbots` | `!bot minbots <n>`, `!bot maxbots <n>` (`min`/`max`) | Omni-bot keeps at least `minbots` bots and fills the server up to `maxbots` players (humans count); `-1` = off. Clamped to -1..sv_maxclients-1 |
| `difficulty` | `!bot difficulty <-1..6>` (`diff`) | aim and reaction; -1 = random per bot. Clamped |
| `moveskill` | `!bot moveskill <0..4>` | combat movement; 4 = random per bot. Clamped |
| `balance` | `!bot balance <on\|off>` | Omni-bot moves bots to keep the teams even |
| `versus` | `!bot versus <axis\|allies> [1..10]`, `!bot versus off` (`vs`) | humans vs bots: all bots on one team, the humans on the other, `n` bots per human (default 3) |
| `freeze` | `!bot freeze [0-7\|off\|on\|targets\|statues]`, `!bot freeze move\|fire\|turn [on\|off]` | v0.25.0, **test / practice**: bots stop moving, shooting and / or turning (cvar `vg_bot_freeze`, see [Bot freeze](#bot-freeze-v0250-test--practice)). Alone: shows the state (not logged) |
| `limit` | `!bot limit`, `!bot limit <class\|weapon> <n\|off>`, `!bot limit off` | how many bots of a team may play a class or carry a weapon, see [Bot limits](#bot-limits). Alone: shows the limits (not logged) |

**Security.** Only the subcommands above exist; anything else is
"unknown subcommand" plus the usage, and nothing reaches the server
console. Every number is a strict decimal (no `+`, no `6;quit`, no
overflow) and is **clamped** into its range rather than refused - the
reply says so ("9 is outside -1..6, using 6"). The console text is
assembled by `vg_Admin_BotConsole` only from fixed words and the
parsed integers; `!bot kick` resolves the target with the normal
matcher and sends the **slot number**, never the typed text.
`tests/admin` pins the exact console text of every subcommand and the
refusal of out-of-range values even when they do not come from the
parser.

**Omni-bot's own rules, said up front.** Omni-bot ties minbots and
maxbots together (`minbots` cannot exceed the current `maxbots`, which
also means "maxbots off forces minbots off"; `maxbots` cannot go below
`minbots`). The command applies the same rule before sending, so
announcement, admin log and reply name the value that takes effect and
explain why. `!bot add` with maxbots set warns that Omni-bot may remove
the extra bot again; `!bot kick` warns that Omni-bot may refill;
`!bot versus` warns when `g_teamForceBalance` would keep bots out of
their team. Humans vs bots uses Omni-bot's `botwar` command, not
`humanteam` (the stock `humanteam` sets the BOT team).

**Announce and log.** Every change is announced to everybody in the
chat ("bot: maxbots set to 6 by Name") and written to the admin log
(`bot ok ... args="maxbots 6"`, `bot ok ... target="Name" args="kick"`;
parse errors as `bot usage`, a human target as `bot denied`). `status`
is neither announced nor logged.

**Without Omni-bot** (`omnibot_enable 0`, or the library failed to
load) every subcommand answers "Omni-bot is not running on this server"
(German: "Omni-bot läuft auf diesem Server nicht.") and logs
`bot failed`; the BOTS button of the admin menu is greyed.

**Cup mode: allowed.** `!bot` works on cup servers as well (`vg_fun 0`
does not switch it off, unlike the fun commands): it is server
administration, like `!map` - leagues that play with bots, or warm up
with them, need it, and leagues without bots do not run Omni-bot at
all (then the command only says it is not running). Who may use it is
decided by the levels file, as for every admin command.

**How the state is read.** Omni-bot answers its console commands one
frame later, so their output cannot be captured. The glue instead runs
a short read-only gm snippet through Omni-bot's `script_run` (called
directly with an argument array, so no console tokenizer touches the
quotes), which prints one tagged line with the eight values; the glue
takes that line out of the console and `vg_Admin_BotParseState`
accepts exactly eight integers. The server reads it every 2 s and
0.3 s after every change, keeps the bot and human counts itself, and
pushes `vgadm_bot` to panel clients only when something changed.

### Bot limits

Keep classes and weapons free for the players: **per team and for bots
only**. Players are never limited by these settings (that is what
`team_maxPanzers` and its relatives do, and they count bots and players
together).

| Cvar | Word for `!bot limit` | Limits |
|------|-----------------------|--------|
| `vg_bot_max_soldier`, `_medic`, `_engineer`, `_fieldops`, `_covertops` | `soldier`, `medic`, `engineer`, `fieldops`, `covertops` | bots playing the class |
| `vg_bot_max_panzer` | `panzer` | Panzerfaust / Bazooka |
| `vg_bot_max_flamer` | `flamer` | flamethrower |
| `vg_bot_max_mg` | `mg` | MG 42 / Browning |
| `vg_bot_max_mortar` | `mortar` | mortar |
| `vg_bot_max_riflegrenade` | `riflegrenade` | the engineer's rifle with grenades |
| `vg_bot_max_sniper` | `sniper` | scoped K43 / Garand |
| `vg_bot_max_fg42` | `fg42` | FG42 |

`-1` = no limit (default, everything as without this feature), `0` =
never, `n` = at most n bots of a team. Values above 32 count as 32.

- **In the game:** admin menu, BOTS, BOT LIMITS (permission `bot`), or
  `!bot limit soldier 1`, `!bot limit panzer 0`, `!bot limit off`.
- **A refused bot** gets another class with room (the one with the fewest
  bots, at a tie the engineer) or the submachine gun of its class. If
  there are more bots than places, no bot is left out: the class that is
  exceeded least takes it, never one with limit 0 (unless all are 0).
- **When:** from each bot's next spawn on; no bot is killed for a change.
  The cvars are archived and stay for the next maps; a value in the
  server config wins at the next server start.
- A weapon that a bot picks up from the ground is not counted.
- Fewer bots with more players is `!bot maxbots <n>`: Omni-bot fills up to
  that many players, humans included.

Code: `src/game/g_vg_botlimits.c` (hooks in `ClientSpawn` and the
Omni-bot interface), decisions in `g_vg_botlimits_core.c`
(`tests/botlimits`), page `etmain/ui/vg_adminbotlimits.menu`.

### Bot freeze (v0.25.0, test / practice)

Code: `src/game/g_vg_botfreeze.c` (the game glue) and
`src/game/g_vg_botfreeze_core.c` (every decision, SDK-free, unit-tested
in `tests/botfreeze`). **A test and practice tool**, not a match
setting: bots that stand still, hold fire and / or keep their view, as
targets for aim, weapon and hitbox tests. Off by default.

**The switch:** the cvar `vg_bot_freeze`, a bit mask.

| Value | Bit | What the bots no longer do |
|-------|-----|----------------------------|
| `1` | no movement | walk, strafe, jump, crouch, go prone (a prone bot stays prone), sprint, lean, "use"; a bot on a mounted MG42 / AA gun / tank gets off it |
| `2` | hold fire | attack, alternate fire, throw, plant (dynamite, mines, satchel), call airstrikes / artillery, reload; a shot or throw already on its way (grenade cooked, panzer charging) is cancelled without using ammo; a bot on a mounted gun gets off it |
| `4` | no turning | every bot keeps the view it had at the moment the freeze began; a bot that respawns keeps its spawn view |
| `0` | — | off (default): bots move and fight normally again at once |

Typical values: **3 = standing targets** (they still turn to look at
you), **7 = statues**. Values outside 0..7 are clamped (9 → 7, -1 → 0)
and written back, so the cvar always shows what is in force. Not
archived: a server restart switches it off; a map change keeps it (the
server log notes "still on at map start").

**How it works:** Omni-bot keeps running unchanged; the game filters
each bot's command (`ClientThink`, right after the engine hands it
over) before movement, weapons or "use" see it. Therefore `0` resumes
normal play the very next frame, and a bot respawns frozen
immediately. Only bots (`SVF_BOT`) are filtered - **humans are never
affected**. Frozen bots stay ordinary players: they take damage, die,
can be revived, tap out and respawn as always. Two Omni-bot side
effects are handled: its stuck detection would make a bot that wants
to walk "kill" itself every few seconds - that command is dropped
while the bots may not move - and `g_inactivity` does not move frozen
bots to the spectators.

**Who can switch it:**

- rcon / server console: `set vg_bot_freeze 3` - always works (also
  without Omni-bot and on cup servers).
- Admins with the `bot` permission (letter `I`, levels 4 and 5 by
  default): `!bot freeze ...` (table above) or the BOT FREEZE page
  (below). `on` / `targets` = 3, `statues` / `all` = 7, `off` /
  `none` = 0; `move`, `fire`, `turn` (or `stand`, `shoot`, `look`)
  switch one bit, alone they flip it. Like every `!bot` subcommand it
  needs Omni-bot running.

**Announce and log:** every change, from any source, is announced to
all players in the chat in their language ("bot: Bots frozen (no
movement, hold fire) by Name" / "bot: Bots eingefroren (keine
Bewegung, kein Feuer) von Name"; "Bot freeze off: bots move and fight
normally again"), and written to the server log as
`VG_BotFreeze: <old> -> <new> (<bits>) by <name | server console / rcon>`.
`!bot freeze` also writes the admin log (`bot ok ... freeze 3`).

**Cup servers: allowed.** Like `!bot` itself: only rcon or an admin
with `bot` can switch it, every change is announced and logged, and it
is off unless someone turns it on.

### BOT FREEZE page (v0.25.0)

The owner's request: the freeze "has to be in its own menu with a
GUI". The **BOT FREEZE** tab of the admin pages (German EINFRIEREN; or
`/vg_adminmenu freeze`, bindable) opens `etmain/ui/vg_adminbotfreeze.menu`;
ESC returns to the admin menu. Same gate as BOTS: live only if the
admin's level holds `bot` and Omni-bot runs; otherwise greyed, and a
click says which is missing. While the freeze is on, a **green bar
over the tab** shows it on every admin page.

- **Status:** bots, Axis / Allies, human players (as on BOTS), the
  column BOT FREEZE ON / OFF and the state as a sentence ("Bots frozen:
  no movement, hold fire"), green while it is on. Live: the server
  pushes a change within a frame, whoever made it (rcon included).
- **Toggles:** BOTS DON'T MOVE, BOTS HOLD FIRE, BOTS DON'T TURN (German
  BOTS BEWEGEN SICH NICHT, BOTS SCHIESSEN NICHT, BOTS DREHEN SICH
  NICHT), each with a green frame and an ON / OFF chip for its live
  state. A click sends `!bot freeze <bit> on|off` - the explicit
  opposite of what it shows, so it does what its frame promised even if
  someone else changed the mask a moment before.
- **Presets:** OFF (0), STANDING TARGETS (3), STATUES (7); the preset
  that matches the mask is framed green.
- **Bots:** the basics of the BOTS page with the same commands and
  selectors - min bots, max bots, difficulty (each with SET), team and
  class for ADD BOT, KICK ALL BOTS. Kicking one selected bot, team
  balance and humans vs bots stay on the BOTS page.
- **Last results:** the sent line and the server's replies.

No hotkey letters on this page, so a stray key cannot flip a toggle
during a test.

### BOTS panel

The **BOTS** tab of the admin pages (hotkey B) opens
`etmain/ui/vg_adminbots.menu`; ESC returns to the admin menu. It is
live only if the
admin's level holds `bot` **and** Omni-bot runs; otherwise it is
greyed, and Enter, a click or the hotkey only say which of the two is
missing.

- **Status:** refreshed live. Since the menu redesign (stage 3) four
  stat columns - BOTS, AXIS / ALLIES, HUMAN PLAYERS, SLOTS (cvars
  `ui_vg_admbot_nbots`, `_nteams`, `_nhumans`, `_nslots`) - and a line
  with minbots, maxbots, difficulty, team balance, humans vs bots
  (`ui_vg_admbot_st2`); while Omni-bot does not run, one sentence
  instead (`ui_vg_admbot_st1`).
- **Add a bot:** team (auto, Axis, Allies) and class (any, soldier ...
  covert ops) selectors and ADD BOT (hotkey A; German BOT HINZUFÜGEN,
  H).
- **Kick:** KICK SELECTED BOT (hotkey K; German G) kicks the player
  selected in the admin menu's list if it is a bot ("The selected
  player is not a bot." otherwise); KICK ALL BOTS (hotkey L; German A)
  sends `!bot kickall`.
- **Settings:** min bots, max bots and difficulty selectors, preset
  from the server's values when the panel opens, each with APPLY; team
  balance ON / OFF; humans vs bots BOTS ON AXIS / BOTS ON ALLIES / OFF.
- **Last results:** the sent line (`> !bot maxbots 6`) and the
  server's replies; the change itself is announced in the chat.

The hotkeys are the `^_`-underlined letters of the labels: ETL
registers them when a menu opens, from the translated text, so German
has its own letters. The buttons only send `!bot ...` with fixed words
and the selector values; the server checks everything again.

## Game modes: !mode (v0.18.0)

`!mode` is the admin door of the game-mode framework (design:
[`GAME_MODES.md`](GAME_MODES.md)). Permission `mode` (letter `g`, part
of `*`); like `!war` it needs fun mode (`vg_fun 1`) and refuses during
the intermission.

- `!mode` — the running mode, where the choice comes from (`cvar`,
  `map`, `map-legacy`, `legacy`), the mode's status lines and the list
  of modes.
- `!mode <name>` — switch to a mode (`!mode hns` = Hide 'n Seek); sets
  `vg_mode`. The mode starts its first round after its own countdown.
  The words are those of `docs/GAME_MODES.md` (`hns`, `gungame`,
  `zombie`, `trickjump`, `lms`, `duel`, `oitc`; since v0.25.0 also
  `juggernaut`, `freezetag` and `blueprint`; `tdm` and `dm` in the next release),
  plus any Lua mode the
  server loaded. `!mode blueprint` on a map without a Blueprint layout is
  allowed (the reply warns that the map has no build sites yet): the map
  plays the normal game until the layout is placed with `/vg_bp_place`
  (below) and the race is started with `!mode restart`. A vote for it on
  such a map is refused.
- `!mode none` (also `off`, `normal`) — back to the normal game:
  `vg_mode ""` and every old switch (`vg_fun_hns`) `0`.
- `!mode restart` — restart the running mode's round (for Hide 'n Seek
  the same as `!hns restart`).

A map that sets a mode in its `.vgfun` / worldspawn (`vg_mode`, or the
old `vg_fun_hns 1`) keeps it for the rest of the map; the reply says so
and the log line is `overridden`. `!hns on|off` and `!insanity hns 1|0`
keep working and keep `vg_mode` in line (on selects `hns`, off clears a
`vg_mode hns`). Log lines: `!mode hns` → `ok mode hns`.

### Blueprint layouts: /vg_bp_place, /vg_bp_drop (v0.25.0)

Blueprint (`docs/GAME_MODES.md`, "Blueprint") needs a layout per map:
where the Foundry, the two build sites and the team bases are. The
layouts of oasis, radar, railgun and goldrush ship with the mod; for any
other map an admin places one in game with `/vg_bp_place`. These are
console commands (`/vg_bp_place ...`, not `!`), like Trickjump's
`/vg_tj_zone`: they act on the admin's own position and view, which a
chat command from the admin panel or rcon could not give.

- **Who:** the permission `mode` (letter `g`, the one `!mode` needs), or a
  referee. Everybody else gets "not allowed".
- **When:** while Blueprint is selected (`!mode blueprint`), in any phase,
  also while the map plays the normal game because it has no layout yet.
  While a race runs, a change needs the extra word `force` and aborts the
  race (no winner; the mode waits for players again), so nobody changes
  the field in the middle of a race by accident.
- **Commands:** `foundry [radius]`, `site axis|allies [radius]` (the
  models face where you look), `base axis|allies`, `spawn axis|allies`
  (extra spawn point, at most 16 per team) / `spawn <team> clear`,
  `camera axis|allies` (victory camera: your eye and view), `del
  foundry|site <team>|base <team>|camera <team>|all`, `list`, `reload`,
  `check`. Every item is placed at your feet; placing one that exists
  moves it. The full table and the checks are in `docs/GAME_MODES.md`,
  "Blueprint layouts".
- **Storage:** every change writes `blueprint/<map>.vgbp` in
  `fs_homepath` at once (temporary file + rename) and re-runs the check
  (floor, headroom, model footprint, hazards, distance balance between the
  teams, spawn pool size, entity and model headroom). A layout in
  `fs_homepath` overrides the shipped one; delete the file to go back to
  the shipped layout (`/vg_bp_place reload`).
- **Log:** every change is logged with the admin's slot and the new
  layout hash (`VG_BP: place client=0 set=site axis ... layout=5e6f7a8b`),
  so a layout change is always traceable.

`/vg_bp_drop` is a player command (no permission): it drops the salvage
you carry as a pile at your feet, so a faster team mate can take it over
(1 s cooldown).

## Server banners (v0.16.0)

Rotating messages the server shows by itself: a welcome line, the
website, a key-binding hint, a warmup note. Each banner has its own
position and conditions; the rotation shows one banner every
`vg_banners_interval` seconds (10..3600, default 90), in file order or
at random (`vg_banners_order 0/1`; random never repeats the last one
while there is another candidate). The first banner comes one interval
after the map start. `vg_banners 0` stops the rotation; `!banner test`
still works.

Per banner:

| Field | Values | Meaning |
|-------|--------|---------|
| `position` | `chat`, `center`, `top`, `popup`, `console` | chat line, centre print (`cp`), banner line at the top (`bp`), popup message on the left (`cpm`), console only (never the notify lines; new client command `vgcon` prints with `[skipnotify]`) |
| `text` | up to 200 characters | English text with colour codes and placeholders |
| `text_de` | optional | German text: a player with `cl_lang de` gets it instead |
| `enabled` | `0`/`1` | `0` keeps the banner in the list but out of the rotation |
| `phase` | `any`, `warmup`, `match`, `intermission` | only in this game phase |
| `mode` | `any`, `cup`, `fun` | only with `vg_fun 0` / only with `vg_fun 1` |
| `team` | `any`, `axis`, `allies`, `spectators` | only players of this team get it (sent per player) |
| `minplayers`, `maxplayers` | 0..64, `0` = no limit | players on Axis and Allies |

Placeholders, filled in on the server when the banner is shown:
`{hostname}`, `{map}`, `{nextmap}` (follows `vstr` chains of the map
rotation up to 8 steps; `-` when unknown, e.g. in a campaign),
`{players}`, `{maxplayers}` (`sv_maxclients` minus private slots),
`{version}` (`mod_version`), `{time}` (server time, HH:MM). `{{` gives
a literal `{`; unknown names stay as they are. Inserted values are
cleaned (no quotes or control bytes).

The German text travels in a bilingual `vg_Tr` segment (reserved msgid
`{lang}`, see [docs/I18N.md](I18N.md)): the server does not know the
client's language, so every client gets both texts and cgame picks one
by its latched `cl_lang`. A banner without `text_de` is sent as plain
text.

**Commands** (permission `banner`; every change is written at once and
logged):

| Command | Does |
|---------|------|
| `!banner` / `!banner list` | status line and the numbered list |
| `!banner add <position> <text>` | append a banner |
| `!banner edit <n> <field> <value>` | change one field (`text`, `de`, `position`, `on`, `phase`, `mode`, `team`, `minplayers`, `maxplayers`); `de -` clears the German text |
| `!banner set <n\|new> <on> <pos> <phase> <mode> <team> <min> <max> <text> [<german text>]` | the whole banner in one command (what the BANNERS page sends) |
| `!banner del <n>` | delete |
| `!banner move <n> <up\|down\|new number>` | reorder |
| `!banner test <n>` | show it now regardless of its conditions: to the issuer only, or to everybody from the console |
| `!banner on` / `off` | the rotation (`vg_banners`) |
| `!banner interval <s>` / `order <seq\|random>` | `vg_banners_interval` / `vg_banners_order` |
| `!banner reload` | read the file again (after a hand edit) |

**BANNERS page** of the admin menu (BANNERS tab or
`/vg_adminmenu banners`, bindable in Options → Controls →
VANGUARDMOD): the list, NEW / MOVE UP / MOVE DOWN / DELETE / TEST, an
edit form with English and German text (each with a colour preview
line), selectors for position, shown, phase, mode, team and min/max
players, SAVE BANNER, interval and order with SET, and a small mock
screen that marks where the chosen position appears. Every button sends
one `!banner` command, so the server checks, rate-limits, writes and
logs exactly as for a typed command; its answer appears under LAST
RESULTS and the list refreshes. Hotkeys N (new), T (test), S (save);
German: N, T, S.

**Storage:** `vg_banners_file` (default `vg_banners.cfg` in the mod
folder of the homepath), a text file in the style of the levels file:

```
# vg_banners 1
[banner]
enabled = 1
position = chat
text = ^7Welcome to {hostname}^7! Map ^3{map}^7, next ^3{nextmap}
text_de = ^7Willkommen auf {hostname}^7! Karte ^3{map}^7, danach ^3{nextmap}
phase = any
mode = any
team = any
minplayers = 0
maxplayers = 0
```

The file is the import/export format at the same time: edit it by hand
(then `!banner reload` or change the map), copy it to another server,
or let the config builder write it. Unknown keys and bad lines are
reported and skipped, a banner without text is dropped, everything else
loads. Writes go through the same safe path as the levels file (see
[Level editor](#level-editor-v0160)). If the file exists but cannot be
read at map start, the mod does not overwrite it (every `!banner`
change answers "NOT saved") until it is fixed and reloaded. At most 32
banners.

Why a text file and not the database: banners must work in every build
(the database is optional), stay editable with any editor, and be the
same file the config builder and the official server packages ship.

## Level editor (v0.16.0)

`!level` and the admin menu's LEVELS page edit `vg_adminlevels.cfg`
from the game. Viewing needs `levlist` (or `leveledit`), editing needs
`leveledit`, the admin list of a level needs `setlevel` (or
`leveledit`).

| Command | Does |
|---------|------|
| `!level list` | levels with admin count, letters and name |
| `!level add <n> <name>` | new level without permissions |
| `!level del <n>` | delete a level |
| `!level name <n> <name>` / `!level greeting <n> <text\|->` | rename / greeting (`[n]` = player name, `[l]` = level name; `-` clears) |
| `!level perms <n> <letters\|->` | set the whole permission set (letters, `-` = none; what the LEVELS page sends) |
| `!level grant <n> <names...>` / `!level revoke <n> <names...>` | add / remove permissions by name |

**Safety rules**, enforced on the server for typed commands and the GUI
alike (`vg_AdminLvl_*` in `g_vg_admin_core.c`, unit-tested):

1. **Rank:** a player edits only levels **below** his own (the console
   edits every level).
2. **Grant:** nobody can give a permission his own level lacks;
   removing is allowed, keeping one he lacks is allowed.
3. **Top level:** the highest level cannot be deleted or lose a
   permission while an admin holds it — not even from the console, so a
   typo cannot lock the owner out (edit the file by hand for that). An
   empty top level (e.g. a level added above the owner's by mistake) is
   not protected and can be removed again.
4. **Level 0** cannot be deleted.
5. **In use:** a level that stored admins hold cannot be deleted; move
   them first (`!setlevel`).

Every change and every refused attempt goes to the admin log with who
did what (`level ok ... args="perms 3: +permban -kick"`, `level denied
... args="del 0: zero"`).

**Safe write** (`vg_Admin_WriteTextFile`, also used by the banners):
the file name is checked, the existing file is opened for appending
first (a read-only file answers "NOT saved, nothing changed: ... is
read-only" and the levels in memory go back to the state before the
edit), the old file is copied to `<name>.YYYYMMDD-HHMM.bak` (one backup
per minute; the engine cannot delete files, so old backups stay until
the owner removes them), and the new content is written to a temporary
file and renamed over the old one. Then everything is reloaded
(`!readconfig` behaviour), so every player gets his new command list at
once. Levels are stored as permission names (`flags`), in the shorter
of a plain list or `* -missing extras`.

**LEVELS page** (LEVELS tab or `/vg_adminmenu levels`): the
levels with their admin count; for the selected level a check list of
all permissions with readable labels (`[x]` granted, `[ ]` not, `[-]`
the admin cannot grant it), TOGGLE (or double-click) and SAVE
PERMISSIONS (one `!level perms` per save, so the rate limit of 5
commands per 10 s is never in the way), rename and greeting fields, NEW
LEVEL / DELETE LEVEL, and the stored admins of the level (short id,
name, slot or "offline"; 10 per page) with SET LEVEL, which sends
`!setlevel #<shortid> <n>`. Without `leveledit` the page is view-only.
Hotkeys T (toggle), S (save); German U, S.

`!setlevel` accepts `#<shortid>` for stored admins who are offline
(v0.16.0); the change is logged and answered, but not announced.

## In-game admin menu

`/vg_adminmenu` (bind it: `bind F9 vg_adminmenu`) opens the admin menu
for a player the server reports with a level above 0; for everybody else
it prints "You have no admin level on this server". The menu
(`etmain/ui/vg_admin.menu`, code `src/ui/ui_vg_admin.c`) shows:

- **Player list:** slot, name, team, admin level, marks (`M` muted,
  `W<n>` warnings, `B` bot), refreshed on open, after every action and
  with REFRESH. Names and teams come from the public player
  configstrings; level and marks from `vgadm_list`, which the server
  answers only for `listplayers`.
- **Inputs:** framed boxes for reason (kick, ban, mute, warn, report)
  and new name (rename), and a duration selector (10 minutes, 30 minutes,
  1 hour, 1 day, 1 week, permanent; click = next value, right-click =
  previous).
- **Player buttons:** FINGER, KICK, BAN, MUTE CHAT, UNMUTE CHAT, WARN,
  PUT AXIS / ALLIES / SPEC, RENAME, REPORT, SHOW BANS, REFRESH, LIST
  PLAYERS, under a "PLAYER // <name>" line with the selected player.
- **Last results (v0.12.0):** a box with the server's answers to this
  admin's commands (the same rows as the panel's RESULTS tab), so the
  result of a button is visible without the console. Since v0.13.1 a
  long answer continues on the next row instead of being cut at the
  right edge.
- **Match buttons:** RESTART THIS MAP, LOAD NEXT MAP, LOCK / UNLOCK
  BOTH TEAMS, SHUFFLE TEAMS, SWAP SIDES, CANCEL VOTE, PASS VOTE,
  SPEC 999, and the MAP LIST of installed maps with CHANGE MAP.
- **Tab row (stage 3, see [Admin pages](#admin-pages-menu-redesign-stage-3)):**
  ADMIN MENU, INFO PANEL (the [admin panel](#admin-panel)), FUN (the
  [FUN panel](#fun-panel-v0130)), BOTS (the [BOTS panel](#bots-panel),
  hotkey B), BANNERS ([server banners](#server-banners-v0160)) and
  LEVELS ([level editor](#level-editor-v0160)). They replace the
  INFO PANEL, FUN ..., BOTS ..., BANNERS ..., LEVELS ... and CLOSE
  buttons of the old window.
- **Permission state (v0.11.1):** a button whose command is not in the
  admin's own `vgadm_perms` list is greyed out; hovering it shows "Not
  allowed at your admin level", clicking it only prints that line.
  Without `map` the map list is replaced by a one-line note. The UI
  keeps one non-archived cvar per button command
  (`ui_vg_admp_<command>` = 1/0, set from the list cgame passes on);
  forging one only re-enables a button the server still refuses.
  REFRESH is always active (`vgadm_list` answers every admin). When the
  admin's level changes while the menu is open, the list is refreshed
  at once.

Every button sends the **same client command** an admin could type,
always with the **slot number** (`!kick 3 reason`, `!ban 3 1d reason`,
`!put 3 r`, `!map oasis`), so permissions, the protection rule, the
rate limit and the log stay in one place on the server; the greying is
only a convenience, the server still answers "no permission" to a
command the level lacks. The menu never
puts a player name into a command (names are chosen by players). Text
typed into the menu is cleaned before it goes into the client's command
buffer (`;`, line breaks, `"`, `\`, `//`), and again on the server.

Labels are English in the menu file; the UI translates every menu text
at load time through the mod's language catalog (`cl_lang`), so the
German menu needs only the catalog entries. A label whose English text
is already an upstream ETLegacy msgid gets upstream's German (our
`assets/locale/de.po` must not repeat it); where that German does not
match the community wording ("KARTEN NEUSTART", "SPERRE TEAMS",
"Stufe", "STUMM"), the label uses its own English ("RESTART THIS MAP",
"LOCK BOTH TEAMS", "Lvl", "MUTE CHAT") so the catalog can say "MAP NEU
STARTEN", "TEAMS SPERREN", "Level", "STUMMSCHALTEN".

Opening: `vg_adminmenu` does what `UI_SetActiveMenu` does for the stock
in-game menus - take the keys (`KEYCATCH_UI`), close open menus, open
`vg_admin` on the modal stack - and, since v0.11.1, also sets the
cursor visible and clears `cl_bypassMouseInput`. Before, the menu kept
the cursor state of the last menu (after a quick-chat, team or class
menu, or on a client that connected directly, no cursor was drawn), so
the mouse looked dead.

Since v0.12.0 the ESC menu has an **ADMIN** entry under EXIT for
players whose `ui_vg_adminlevel` is not 0 (the window grows by one row
and the logo moves down; everybody else sees the stock menu). It runs
`vg_adminmenu`.

### Admin pages (menu redesign stage 3)

Since the menu redesign (stage 3) the admin windows are full-screen
pages of the in-game shell (`etmain/ui/vg_shell.h`; the shared parts in
`etmain/ui/vg_adminpage.h`): the rail on the left with ADMIN marked,
the crumb "IN GAME // ADMIN", a page head "ADMIN // <TAB>" with the
title, "Your admin level: N · <level name>" at the top right, the tab
row ADMIN MENU / INFO PANEL / FUN / BOTS / MAPS / BANNERS / LEVELS / BOT
FREEZE (the last since v0.25.0, MAPS after v0.25.8) and key
hints at the bottom right. Nothing changed in what the pages can do:
every button, field, list, hotkey and `/vg_adminmenu [panel|fun|bots|
maps|banners|levels|freeze]` works as before, and a button the level lacks is
still greyed with its tooltip (a greyed twin item under the live one).

- **Tabs:** FUN, BOTS and BOT FREEZE follow the same gates as their old buttons
  (greyed with the reason as tooltip; Enter, a click or B only say
  why). BANNERS and LEVELS always open; their buttons are greyed
  instead.
- **ESC:** on the admin menu and the INFO PANEL back to the game (as
  before); on FUN, BOTS, BANNERS, LEVELS and BOT FREEZE back to the
  admin menu.
- **Level name:** the name comes from the LEVELS data, so it shows
  once the LEVELS page has been opened in this session (only the
  number before that) - the UI does not ask the server for the level
  list on every page open (its rate limit).
- **Key hints:** "ESC back to game / back", "ENTER run" (Enter on a
  focused admin button runs its command at once) and, on the admin
  menu, "UP/DOWN player" (the arrow keys move through the player list
  while it has the focus).

### FUN panel (v0.13.0)

The FUN tab of the admin pages opens a page
(`etmain/ui/vg_adminfun.menu`) with one button per
[fun command](#fun-commands-v0130): SLAP, FLING, THROW, LAUNCH, PIP,
POP, BURN, LOL (German: OHRFEIGE, SCHLEUDERN, WERFEN, HOCHSCHIESSEN,
FUNKEN, HELM AB, ANZÜNDEN, GRANATENRING). ESC returns to the admin menu
with the selection kept.

- **Target:** the player selected in the admin menu's list (slot and
  name at the top). The buttons send `!<command> <slot>`.
- **All players:** a tick box shown only while the server has
  `vg_fun_tyranny_all 1`; ticked, the buttons send `!<command> all`.
  Otherwise the line says "Sending to all players is off on this
  server." The UI clears the box when the server turns `all` off.
- **Button state:** a button is live only if the admin's level holds
  that command **and** the server runs `vg_fun 1` + `vg_fun_tyranny 1`.
  Otherwise it is greyed; Enter or a click on it prints which of the two
  is missing. The FUN tab itself is live only if at least one of
  the eight is; it is greyed on cup servers and for levels without any
  fun command.
- **Last results:** each button writes the sent line (`> !slap 2`);
  on success the command only announces to everybody in the chat, a
  refusal (cooldown, protection rule) appears under it.

The UI learns the server state from `vgadm_fun` (see
[Admin menu protocol](#admin-menu-protocol)); it asks again
(`vgadm_perms`) every time the admin menu or the FUN panel opens, so a
`vg_fun_tyranny` change during the game is picked up without
reconnecting. The cvars are `ui_vg_admf_<command>`, `ui_vg_admf_any`,
`ui_vg_admfunall` (from the server) and `ui_vg_adm_funall` (the tick
box); like every admin menu cvar they only change what is drawn, the
server checks every command again.

**WEAPON WAR and INSANITY rows (v0.14.0).** Below the eight commands:
one button per war mode (PANZER ... PISTOL, OFF; sends `!war <mode>`)
and one per [`!insanity` switch](#weapon-wars-and-insanity-switches-v0140)
(INSTANT SPAWN ... KILLER CAM; a click toggles it, `!insanity <name>
on|off`). The running war mode and every switch that is on have a green
frame. The rows need the permission (`war` / `insanity`) and `vg_fun 1`,
not `vg_fun_tyranny`; otherwise they are greyed and a click says why.
The FUN tab opens the page if any of its buttons is usable;
`/vg_adminmenu fun` opens it directly (bindable:
`bind F10 "vg_adminmenu fun"`). The
state comes from `vgadm_war` (sent with `vgadm_fun`, and again to the
admin right after each change, so the frames move at once); cvars
`ui_vg_admw_live`, `ui_vg_admi_live`, `ui_vg_admw_cur`,
`ui_vg_admi_<switch>`.

**FIRE SUPPORT (v0.25.0).** The rest of the third INSANITY row,
under the NO CHARGE column: a label and four buttons STANDARD, 30 / MIN,
60 / MIN, NO LIMIT (`!insanity firesupport default|30|60|nolimit`, sent
by `uiScript vgAdmin fire <value>`; same permission `insanity`). The
button matching the server's `vg_fun_nocharge_firesupport` is green
(cvar `ui_vg_admi_firesupport`, from the fourth field of `vgadm_war`);
another value (e.g. 45 set over rcon) frames none of them.

**AIM DOWN SIGHTS (v0.25.0).** A fourth INSANITY row, first column:
the `!insanity ads` toggle (cvar `ui_vg_admi_ads`, bit 17 of
`vgadm_war`), same permission, gates and green frame as the other
switches. The GAME MODE row moved down one row to make room. Its tooltip
says that sniper rifles and the FG42 do not aim by default (since
2026-12-13).

**GAME MODE row (menu redesign stage 3).** Under the insanity rows:
**GUN GAME** (`!mode gungame`), **ZOMBIE** (`!mode zombie`),
**TRICKJUMP** (`!mode trickjump`, since v0.21.0; its course is placed
with `/vg_tj_zone`, same permission, see `docs/GAME_MODES.md`),
**LAST MAN** (`!mode lms`, Last Man Standing, since v0.21.0),
**1V1 DUEL** (`!mode duel`, since v0.21.0),
**ONE IN CHAMBER** (`!mode oitc`, One in the Chamber, since v0.22.0),
since v0.25.0 **JUGGERNAUT** (`!mode juggernaut`) and **FREEZE TAG**
(`!mode freezetag`, Freeze Tag: killed players freeze, team mates thaw
them; both since v0.25.0) and **NORMAL GAME**
(`!mode none`, the last cell; it moved from column 7 to 9, so the row
of nine cells is full). Blueprint (v0.25.0) adds a
second GAME MODE row under it: **BLUEPRINT** (`!mode blueprint`, the
race to build a structure around the Foundry; a map needs a layout,
placed with `/vg_bp_place`, see
[Blueprint layouts](#blueprint-layouts-vg_bp_place-vg_bp_drop-v0250))
in its first cell, **TEAM DEATHMATCH** (`!mode tdm`) and **DEATHMATCH**
(`!mode dm`) next to it; the other cells are free for later modes. The LAST
RESULTS box below moved down by one row and now shows the newest line
only (it scrolls to the newest result after every click; the admin
panel keeps the full history). They
need the `mode` permission (letter `g`, the same as the chat command;
cvar `ui_vg_admm_live`), not `vg_fun 1` on the client side - the server
checks the mode list, `vg_mode_allow` and cup servers itself and
answers in the chat. HIDE+SEEK stays the `!insanity hns` toggle in the
weapon-war row.

## Admin panel

Since v0.12.0. Nothing an admin needs should require the console. The
panel (`etmain/ui/vg_adminpanel.menu`, code in `src/ui/ui_vg_admin.c`)
opens with the INFO PANEL tab of the admin pages or `/vg_adminpanel`
(bindable) and has three sub-tabs (RESULTS, BANS, ADMIN CHAT, under the
tab row since stage 3):

- **RESULTS:** the answers to every admin command of this admin - menu
  buttons and typed ones - newest at the bottom, each answer under a
  `> !command` header, long lines wrapped. Up to 256 rows; CLEAR empties
  it.
- **BANS:** one page (10) of local bans as a table (number, short id,
  time left, name, banned by, reason) with PREVIOUS PAGE, NEXT PAGE,
  RELOAD and UNBAN for the selected row (`!unban <number>`, then the
  page is reloaded). Needs `showbans` (UNBAN: `unban`); without it the
  table says so. Global ban-list bans are not listed (they are not this
  server's to lift).
- **ADMIN CHAT:** incoming admin chat (`/ac`) and player reports
  (`!report`) with the local time, and a field + SEND TO ADMINS to answer with
  `/ac`. A "new: N" marker next to the tabs counts lines that arrived
  while the tab was not open.

Above the tabs, on every tab: a search field (name, part of a name,
slot or `#id`) with FINGER and SEEN (FINGER without a text uses the
player selected in the admin menu), and PLAYER LIST, LEVELS
(`!levlist`), LEVEL INFO (`!levinfo` of the level typed in the search
field, else the admin's own), HELP, ADMIN TEST, TIME. Their answers go
to RESULTS. All buttons follow the level like the admin menu's.

**Console and chat stay unchanged:** the server sends the panel data in
addition to the normal `print`/`chat` output, and only to a client that
announced it understands it (userinfo `cg_vgadmpanel`, a USERINFO cvar
cgame registers); older clients never see an unknown command. Each tab
is its own menuDef, because a permission-aware button already uses its
one `cvarTest`; the shared top part is the `PANELTOP` macro.

## Admin menu protocol

Defined in `src/game/bg_vg_admin_proto.{c,h}` (a `bg_` file: compiled
into qagame and cgame, and into the unit tests).

| Direction | Command | Content |
|-----------|---------|---------|
| server → client | `vgadm_perms <level> [command ...]` | the client's level and the admin commands it may use; sent at every `ClientBegin`, after `!setlevel` (to the target) and after `!readconfig` (to everybody); `vgadm_perms 0` with `vg_admin 0`. cgame passes level and validated names on to the UI as `vgadm_ui_perms` (tab completion, button state) |
| server → client | `vgadm_fun <tyranny> <all>` | v0.13.0, only to admins (level > 0) with a panel client, right after `vgadm_perms`: `tyranny` 1 if the fun commands can run (`vg_fun 1` and `vg_fun_tyranny 1`), `all` 1 if they accept `all` (`vg_fun_tyranny_all 1`); each 0 or 1, anything else counts as 0. cgame passes them on as `vgadm_ui_fun` (FUN panel) |
| server → client | `vgadm_war <funmode> <mode> <bits> <firesupport>` | v0.14.0, same audience and moment as `vgadm_fun`, and to the admin after each `!war` / `!insanity` change: `funmode` 1 with `vg_fun 1`; `mode` the index of the running war mode in the table of `src/game/bg_vg_funwar.c` (0 = off); `bits` bit *i* = `!insanity` switch *i* (table order) is on; `firesupport` (v0.25.0) the effective `vg_fun_nocharge_firesupport`, -1..600. cgame range-checks all four (out of range = 0; a missing fourth field = 0) and passes them on as `vgadm_ui_war` (FUN panel) |
| client → server | `vgadm_perms` | ask for `vgadm_perms` (and `vgadm_fun`) again; sent by cgame at start and by the admin menu / FUN panel when they open; one answer per second |

| server → client | `vgadm_bot <on> <bots> <axis> <allies> <humans> <maxclients> <minbots> <maxbots> <difficulty> <moveskill> <balance> <versus> <ratio> <freeze>` | v0.14.0, to every admin with a panel client right after `vgadm_fun`, and to admins whose level holds `bot` again whenever the state changes. `on` 0 = Omni-bot not running, 1 = running but settings not read yet, 2 = all fields valid; `versus` 0 off, 1/2 = bots on Axis/Allies; `freeze` (since v0.25.0) = the `vg_bot_freeze` mask 0..7, valid also with `on` 0, pushed within a frame of a change. 14 integers, each range-checked by `vg_AdmProto_ParseBot` (counts 0..64, min/max -1..64, difficulty -1..6, moveskill 0..4, freeze 0..7; a 13-field line from an older server is dropped); cgame passes them on as `vgadm_ui_bot` (BOTS and BOT FREEZE pages), the UI checks them again |
| client → server | `vgadm_perms` | ask for `vgadm_perms` (and `vgadm_fun`, `vgadm_bot`) again; sent by cgame at start and by the admin menu / FUN panel when they open; one answer per second |
| client → server | `vgadm_list` | request the player list (permission `listplayers`, one answer per second) |
| server → client | `vgadm_list <first> <slot>:<level>:<shortid>:<marks> ...` | one entry per connected player, 16 per command, `first` = 1 on the first chunk; `-` for no short id / no marks |
| server → client | `vgadm_out <command> "<text>"` | v0.12.0, only to panel clients: the reply to a command THIS client issued, the same chunk (with `vg_Tr` segments, lines split by `\n`) as the `print` it also gets; `<command>` = `[a-z0-9]` name or `-` |
| server → client | `vgadm_chat <kind> "<text>"` | v0.12.0: an admin chat line (`ac`) or report (`report`), with the normal `chat` line, to every admin holding `adminchat` |
| client → server | `vgadm_bans <page>` | v0.12.0: one page of local bans (permission `showbans`, one answer per second, not logged) |
| server → client | `vgadm_bans <page> <pages> <total>` then `vgadm_ban <num> <shortid> <secsleft> "<name>" "<by>" "<reason>"` | header + one command per ban (10 per page); `secsleft` -1 permanent, 0 expired |
| client → server | `vgadm_banners` | v0.16.0: the banner list (permission `banner`, one answer per second); also pushed to the issuer after every `!banner` change |
| server → client | `vgadm_bnrs <on> <interval> <order> <count> <writable>` then `vgadm_bnr <num> <enabled> <pos> <phase> <mode> <team> <min> <max> "<text>" "<text_de>"` | header (5 integers, `vg_AdmProto_ParseBannerHdr`) + one line per banner (8 integers, `vg_AdmProto_ParseBanner`); texts raw (colour codes, placeholders) |
| client → server | `vgadm_levels` | v0.16.0: the levels (permission `levlist` or `leveledit`, two answers per second) |
| server → client | `vgadm_lvls <mylevel> <canedit> 1 <count> <myletters>` then `vgadm_lvl <level> <admins> <letters> "<name>" "<greeting>"` | header + one line per level; letters checked by `vg_AdmProto_ValidLetters` (`[A-Za-z0-9!]`, each once, or `-`) |
| client → server | `vgadm_lvladm <level> <page>` | v0.16.0: stored admins of a level (permission `setlevel` or `leveledit`; two per second, a request inside the limit is kept and served when allowed - the latest one wins) |
| server → client | `vgadm_lvlah <level> <page> <pages> <total>` then `vgadm_lvla <level> <shortid> <slot> "<name>"` | header + up to 10 admins; `slot` -1 = offline |

Trust model: the client is never trusted — `vgadm_perms` only decides
whether the menu opens and what tab-completes; the server checks every
command again. In the other direction cgame copies server data into its
own console (the UI module cannot receive server commands), so every
field is validated strictly (slot 0..63, level digits, short id exactly
8 lower-case hex digits, marks `[A-Z0-9]`, command names `[a-z0-9]`) and
the console text is rebuilt from the validated values: a broken or
hostile server cannot inject a command through it.

The panel texts (v0.12.0) cannot be "rebuilt" - they are free text with
player names and reasons - so they take a different road: cgame checks
every number by range and every name by character class
(`vg_AdmProto_ParseInt`, `vg_AdmProto_ValidSid`,
`vg_AdmProto_ValidCmdName`, `vg_AdmProto_ValidChatKind`), translates
the text into the player's language (`vg_TrDecode`), removes control
bytes and quotes (`vg_AdmProto_CleanText`) and passes it to the UI
**hex-encoded** (`vgadm_ui_out <cmd> <hex>`, `vgadm_ui_chat`,
`vgadm_ui_bans`, `vgadm_ui_ban`). A hex string has no `;`, quote or
line break, so no text can end the console command or start another,
and it arrives byte for byte (colour codes included). The UI decodes
(`vg_AdmProto_HexDecode` refuses odd length, non-hex, NUL and
overlength) and cleans again: anybody can type `vgadm_ui_out x 41` into
his own console, and the worst it does is put a line into his own
panel. All helpers are SDK-free, compiled into qagame, cgame and the
UI, and pinned by `tests/admin` (one block per message type).

## Storage

### Decision: plain text files, not SQLite

When this was decided (v0.11.0), the mod modules were built without
SQLite: in `cmake/ETLBuildMod.cmake` qagame only linked SQLite together
with Lua (`FEATURE_LUASQL`), and using it would have meant compiling and
shipping SQLite into qagame for all seven release platforms — a sizeable
binary and build-matrix change for a data set of a few hundred records.
Since v0.15.0 the release modules do carry SQLite (for XP save, prestige
and skill rating in `vg_progress.db`, see `docs/BUILDING.md`), so the
size argument is gone, but the admin data stays in text files on
purpose: the points below still decide it, and admins edit these files
by hand. The text files win on the points that matter here:

- **Robustness:** a line-based format with sections survives partial
  edits; unknown keys and sections are skipped, a bad record is
  reported and dropped, the rest loads. Writes go to a temporary file
  that is renamed over the database (atomic on POSIX; the engine's
  rename falls back to copy+delete on Windows). At every map start the
  loaded database is also written to `<db>.bak`.
- **Backup and migration:** copying one file is the backup; `diff`
  shows what changed. Files start with a version line
  (`# vg_admindb 1`); the parser ignores unknown keys, so a newer mod
  can add fields without breaking older files, and a format change
  bumps the version.
- **Tooling:** the levels file is meant to be generated by the
  config builder (server-tools) and edited by hand; both are trivial
  with text.
- **v0.15.0 note:** the release modules now do carry SQLite (for XP
  save, prestige and skill rating, in a separate `vg_progress.db`). The
  points above still hold for admin data, so the admin database stays a
  text file.
- **Multi-server sharing (phase 3):** a shared SQLite file on a network
  share is unsafe (file locking over NFS/SMB) and does not reach servers
  on other hosts anyway. Sharing will go through the website backend
  (sync of admins and bans by `guid_sha256`), which works the same for
  any local storage. Two servers on one host must use different
  `fs_homepath`s or different `vg_admindb` names.

### Files

Both live in `fs_homepath/<fs_game>/` (e.g. `~/.etlegacy/vanguard/`).

**Levels file** (`vg_adminlevels`, default `vg_adminlevels.cfg`) —
configuration. The mod only writes it once, with the defaults, when it
is missing.

```ini
# vg_adminlevels 1
[level]
level    = 0
name     = Guest
greeting =
letters  =
flags    = help admintest time
```

**Admin database** (`vg_admindb`, default `vg_admin.db`) — written by
the mod on every change (the name history lazily, see
[Name history](#name-history)); safe to edit by hand while the server
is stopped (or followed by `!readconfig`).

```ini
# vg_admindb 1
[admin]
id      = <64 hex: guid_sha256>
name    = last known name
level   = 5
by      = console
created = 1764933000

[ban]
num     = 1
id      = <64 hex>
name    = name at ban time
reason  = wallhack
by      = AdminName
created = 1764933000
expires = 1765537800      # 0 = permanent

[mute]
id = ... name = ... reason = ... by = ... created = ... expires = ...

[warn]
id = ... name = ... reason = ... by = ... created = ...

[player]                  # phase 2: name history
id    = <64 hex>
first = 1764930000        # first visit
last  = 1764933000        # last visit (connect, map start, disconnect)
alias = newest name       # repeatable, newest first, at most 6
alias = older name
```

Times are Unix seconds (UTC). Limits per file: 32 levels, 1024
admins, 1024 bans, 256 mutes, 1024 warnings, 2048 `[player]` records
of 6 names each; values are sanitised and truncated (names 35, reasons
127 characters). Expired bans, mutes and warnings are pruned on load
and on save. The version line stays `# vg_admindb 1`: phase 1 mods
skip the unknown `[player]` section (but would drop it on their next
save).

## Name history

Phase 2 remembers, per identity (`guid_sha256`), the names a player
used and when he was first and last here. It feeds `!seen`, `!finger`
and the offline `!ban #id`.

- **What is stored:** the hashed id, the first and the last visit, up
  to 6 names (newest first; the oldest falls off). Never an IP, never
  the raw GUID. Bots and clients without a valid `cl_guid` are not
  recorded.
- **When:** at every `ClientBegin` (connect and map start), on a name
  change during the map (checked once per second), and at disconnect
  ("last seen" is the time he left). A name that differs only in color
  codes or case updates the spelling of the existing entry.
- **Saving:** the history changes all the time, so it is not written on
  every change: at most once a minute while it has changes, at map end
  (`G_ShutdownGame`), and with every other database save.
- **Retention:** `vg_admin_historyexpire` (default `90d`): a player not
  seen for that long is dropped at the next map start. `perm` (or `0`)
  keeps everybody; `off` records nothing and removes the stored history
  at the next map start (`!seen` then says so). The table holds 2048
  players; when it is full, the one seen longest ago makes room.
- Bans, mutes, warnings and admin records are not affected by the
  retention; `!finger` shows their names even without history.

## Local bans and global bans

Two ban sources, kept strictly apart:

| | Local ban (this system) | Global ban |
|--|--|--|
| Who decides | an admin on this server | the VanguardMod project (signed centrally) |
| Scope | this server (this database) | global: every server, through the signed global ban list |
| Storage | `vg_admin.db` `[ban]` | `vanguardmod/banlist.txt` (signed list, verified on load and re-checked on disk every minute; `banlist.good` = the server's copy of the last valid list) |
| Lifted by | `!unban` | the VanguardMod project only (appeal) |

Both are checked in `ClientConnect` at the same place, before anything
of the player becomes visible: the local check runs first, then the
global ban-list gate (`VG_Banlist_ClientConnect`). The refusal text
names its source ("Banned from this server (local ban #12) ..." vs. the
global ban message with its `WG-XXXX-XXXX` ban id and appeal link), so a
player and the support team know where to turn. The local system never
reads or edits the global list and vice versa. With `vg_admin 0` local
bans are **not** enforced (the whole system is off).

## Logging and privacy

`vg_adminlog` (default `vg_admin.log`, empty = off) gets one line per
admin action, including refused ones:

```
2026-12-05T14:03:11Z kick ok actor="Admin" actor_id=1a2b3c4d level=5 target="Cheater" target_id=9f8e7d6c args="spam"
```

- `level=-1` and `actor_id=console` mark the server console/rcon.
- Identities are the 8-character short id in the log (enough to find
  the full record in the database); never the raw GUID, never IPs.
- Names and arguments are sanitised (quotes, control characters) so a
  crafted name cannot forge log lines.
- Retention: the database prunes expired records itself; the name
  history follows `vg_admin_historyexpire` (see
  [Name history](#name-history)). The log is append-only; rotate it
  with the host's tools (e.g. logrotate, keep 30-90 days) — the manual
  describes this.
- Phase 2: an offline target is logged with its name and short id like
  a connected one (`target_id=1a2b3c4d`, never the full id); `!ac`
  messages and `!report` reasons are logged as `args`.
- `games.log` gets a short `vg_admin:` line per action as well, so
  existing log parsers see admin actions.

## Security

- **Rate limit:** at most 5 commands per 10 seconds per player
  (console unlimited); excess is refused and logged once. Phase 2 adds
  one `!report` per 30 s per player and one `vgadm_list` answer per
  second.
- **No console injection:** commands act through game functions
  (`trap_DropClient`, `SetTeam`, session flags). The few that go through
  the server console use fixed strings (`map_restart 0`, `vstr nextmap`,
  `shuffle_teams`, ...); the only user value that reaches the console is
  the map name of `!map`, which must match `[A-Za-z0-9_-]` and exist as
  `maps/<name>.bsp`. Every user text that is printed to clients
  (reasons, names) is sanitised: `"` -> `'`, `;` -> `,`, `\` -> `/`,
  control characters -> space.
- **File names:** the file cvars are checked (no `..`, no absolute
  path, no `.pk3`/`.so`/`.dll`/`.dylib`/`.exe`, only
  `[A-Za-z0-9_./-]`); a bad value is refused with a warning and the
  default is used.
- **Anti-impersonation:** see [Targeting players](#targeting-players);
  the issuer is always identified by `guid_sha256`, never by name.
- **First admin (bootstrap):** nobody has a level after installation.
  The server owner promotes the first admin from the server console or
  rcon: `vg_admin_setlevel <slot|name> 5` (or `!setlevel` from rcon).
  There is no in-game "claim admin" password.
- **Failure modes:** a missing database is normal (fresh install) and
  is created on the first change. The engine cannot tell "missing" from
  "unreadable", so the guard is on the content: a database file that
  yields parse errors and not a single valid record (wrong
  `vg_admindb`, damaged file) is never overwritten — saving stays
  disabled, with a console message, until the file is fixed and
  `!readconfig` succeeds. Single bad records are dropped and reported;
  the rest loads and is saved normally.

## Cvars

| Cvar | Default | Flags | Meaning |
|------|---------|-------|---------|
| `vg_admin` | `1` | archive | master switch: `0` = no admin commands, no local ban check |
| `vg_adminlevels` | `vg_adminlevels.cfg` | archive | levels file (read at map start / `!readconfig`) |
| `vg_admindb` | `vg_admin.db` | archive | admin database |
| `vg_adminlog` | `vg_admin.log` | archive | admin action log, empty = off |
| `vg_admin_warnexpire` | `1d` | archive | how long a warning counts (duration syntax) |
| `vg_admin_warnlimit` | `0` | archive | warnings until automatic kick, `0` = never |
| `vg_admin_historyexpire` | `90d` | archive | phase 2: how long the name history of a player is kept after his last visit (duration syntax); `perm`/`0` = forever, `off` = no history |
| `vg_records` | `1` | archive | after v0.25.8: keep map records in `vg_records.txt` (`!records`); 0 = off |
| `vg_banners` | `1` | archive | v0.16.0: banner rotation on/off |
| `vg_banners_interval` | `90` | archive | seconds between two banners (10..3600) |
| `vg_banners_order` | `0` | archive | `0` file order, `1` random (no repeat) |
| `vg_banners_file` | `vg_banners.cfg` | archive | the banners file (same name rules as the other admin files) |

Client-side (phase 2, set by the menu, not archived): `ui_vg_adminlevel`
(the level the server announced, shown in the menu), `ui_vg_adm_reason`,
`ui_vg_adm_duration`, `ui_vg_adm_newname` (the menu's input fields);
v0.16.0: `ui_vg_admban_*` (BANNERS page form) and `ui_vg_admlvl_*`
(LEVELS page fields).

Server commands: `vg_adm <command> [args]` (prefix-less), `!<command>`,
`vg_admin_setlevel <player> <level>`. Client commands: `/!<command>`,
`/ac <text>`, `/vg_adminmenu` (UI), `vgadm_list` (used by the menu).

## Code layout and tests

| File | Content |
|------|---------|
| `src/game/g_vg_admin_core.{c,h}` | SDK-free core: permissions, flags/letters parser, duration parser/formatter, text sanitiser, name cleaning, player matching, protection rule, file-name check, map-name check, tokenizer, database model + text format (parse/write), prune |
| `src/game/g_vg_admin.c` | game glue: cvars, file I/O, chat/console dispatch, rate limit, connect check, greeting, mute expiry, log, core commands |
| `src/game/g_vg_admin_cmds.c` | moderation and match commands; phase 2: `!finger`, `!seen`, `!ac`, `!report`, offline `!ban` |
| `src/game/g_vg_admin_bot.c` | v0.14.0: `!bot` (Omni-bot control): command, Omni-bot state cache, `vgadm_bot`; the Omni-bot side (`Bot_Vg_Loaded`, `Bot_Vg_QueryState`) is in `src/game/etbot/g_etbot_interface.cpp` |
| `src/game/g_vg_botfreeze.c`, `g_vg_botfreeze_core.c` | v0.25.0: bot freeze (`vg_bot_freeze`, `!bot freeze`): usercmd filter, announcements and log (glue); bit rules, view capture, move rotation (core, `tests/botfreeze`) |
| `etmain/ui/vg_adminbotfreeze.menu` | v0.25.0: BOT FREEZE admin page |
| `src/game/bg_vg_admin_proto.{c,h}` | phase 2: admin menu wire protocol (format + validators), shared by qagame and cgame |
| `src/cgame/cg_vg_admin.{c,h}` | phase 2: receives `vgadm_perms`/`vgadm_list`, registers `!commands` for tab completion, completes player names, hands validated data to the UI |
| `src/ui/ui_vg_admin.{c,h}`, `etmain/ui/vg_admin.menu`, `etmain/ui/vg_adminpanel.menu`, `etmain/ui/vg_adminfun.menu` | phase 2: the in-game admin menu (`/vg_adminmenu`, feeders `FEEDER_VG_ADMINPLAYERS`/`FEEDER_VG_ADMINMAPS`, `uiScript vgAdmin <action>`); v0.12.0: the admin panel (`/vg_adminpanel`, feeders `FEEDER_VG_ADMINOUT`/`FEEDER_VG_ADMINCHAT`/`FEEDER_VG_ADMINBANS`), the ESC-menu ADMIN entry (`etmain/ui/ingame_main.menu`); v0.13.0: the FUN panel (`vgadm_ui_fun`, `uiScript vgAdmin funopen / fun <command> / fundenied`); v0.14.0: the BOTS panel (`etmain/ui/vg_adminbots.menu`, `vgadm_ui_bot`, `uiScript vgAdmin botsopen / bot <action> / botsdenied`) |
| `src/game/g_vg_banner_core.{c,h}` | v0.16.0: SDK-free banner core: names, text cleaning, placeholders, nextmap walk, conditions, rotation, edit operations, file format |
| `src/game/g_vg_banner.c` | v0.16.0: banner glue: cvars, load/save, rotation in `vg_Admin_Frame`, sending per position and language, `!banner`, `vgadm_bnrs`/`vgadm_bnr` |
| `src/game/g_vg_admin_levels.c` | v0.16.0: `!level` (level editor glue: backup/restore, safe write, reload, log), the paced GUI list sender (`vg_AdminGui_Frame`: banners, levels, admins of a level, 4 lines per frame) |
| `src/ui/ui_vg_admin_pages.c`, `etmain/ui/vg_adminbanners.menu`, `etmain/ui/vg_adminlevels.menu` | v0.16.0: BANNERS and LEVELS pages (feeders `FEEDER_VG_ADMBANNERS`, `FEEDER_VG_ADMLEVELS`, `FEEDER_VG_ADMLVLPERMS`, `FEEDER_VG_ADMLVLADMINS`; `uiScript vgAdmin bnr... / lvl...`); the UI's copy of the permission table is checked against the core by `tests/admin/test_permtable.py` |
| `src/game/g_vg_maps.{c,h}`, `g_vg_maps_core.{c,h}`, `bg_vg_maps.{c,h}`, `src/ui/ui_vg_admin_maps.c`, `etmain/ui/vg_adminmaps.menu` | `vg_maps`: hooks, files and `!maps`; the tables and decisions; dates and rows shared with the menu; the MAPS page. Tests: `tests/maps/` |
| `tests/banners/` | v0.16.0: unit tests of the banner core and the bilingual `vg_Tr` segment (`run_tests.sh`, C90, in CI) |
| `tests/admin/` | unit tests of the core and the protocol (`run_tests.sh`, C90 `-pedantic -Werror`, like `tests/vg_link`; in CI) and the headless smoke test (`smoke.sh <etlded> <qagame.so> <mod-dir> <etmain>`: own `etlded` on port 27993 with a throw-away homepath, Omni-bots, a seeded name history, every phase 1 and phase 2 command and `!bot` over rcon; run by hand) |

What the smoke test cannot cover headless: commands issued by a real
player (chat and `/!cmd`, permission refusals, rate limit, greeting) and
a local ban of a real `cl_guid` at connect — bots have no identity. The
decisions behind those paths are in the core and unit-tested; the
player-side glue still needs a manual check with a real client before
the release (checklist: `!help` as level 0 shows only help/admintest/
time; `!kick` as level 0 is refused and logged as `denied`; six fast
commands trigger the rate limit; `!ban <you> 1m` from a second admin
refuses the reconnect with "local ban #N" until it expires; `!mute`
survives a reconnect). Phase 2 adds, for a real client: `/vg_adminmenu`
as level 0 prints the refusal, as admin opens the menu with levels and
marks filled in; each button acts on the selected slot; `/!k<Tab>`
completes; `/ac hi` reaches a second admin; `!report` from a level 0
player reaches the admins; `!seen`/`!finger` show the real player's
history after a reconnect with another name.

Like `/vg_link`, the core is split from the glue so CI can test it
without building the game.

## GUI plan

a. **In-game admin menu** — done in phase 2, see
   [In-game admin menu](#in-game-admin-menu).
b. **Config builder** (server-tools): edit levels (name, greeting,
   permission checkboxes from the table above) and write
   `vg_adminlevels.cfg`; set the cvars. Since v0.16.0 levels and
   banners can also be edited in the game (LEVELS / BANNERS pages).
c. **Website remote admin** (later): manage admins and bans by
   `guid_sha256`/linked account on vanguardmod.com; needs a backend
   channel to the server, so it waits for that.

## Phase 3

Done in phase 2: `!finger`, name/alias history and `!seen`, admin chat
(`!ac`, `/ac`), `!report`, offline ban by id, the in-game admin menu
and `/!` tab completion. Still open:

- multi-server shared database through the website backend
- website remote admin (manage admins and bans per linked account)
- optional salted IP hash for evasion checks (privacy review first)
- `!rename` lock, `!nextmap` preview, per-user permission overrides
- offline `!mute` by id (offline `!setlevel #id` came in v0.16.0)

(Per-permission buttons came in v0.11.1, the console-free admin panel
and the ESC-menu entry in v0.12.0.)
