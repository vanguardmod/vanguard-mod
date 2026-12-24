# VanguardMod

[![ci](https://github.com/vanguardmod/vanguard-mod/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/vanguardmod/vanguard-mod/actions/workflows/ci.yml)
[![release](https://github.com/vanguardmod/vanguard-mod/actions/workflows/release.yml/badge.svg)](https://github.com/vanguardmod/vanguard-mod/actions/workflows/release.yml)

A competitive Wolfenstein: Enemy Territory mod for the
[ETLegacy](https://www.etlegacy.com) runtime (ETLegacy 2.83.2 tree;
players' clients: ET: Legacy 2.83.x to 2.86.2, 32- and 64-bit, see
`docs/INSTALL_CLIENT.md`),
built for cup/ESL play and for relaxed public servers from the same
binaries. VanguardMod is **not** a fork of NoQuarter, NitMod, Jaymod,
silEnT or ETPub: it is the upstream ETLegacy source with VanguardMod
additions on top (marked `VANGUARD` / `vg_` so the diff against
upstream stays auditable).

Website: <https://vanguardmod.com>

## Status

<!-- Keep this section short and update it with every release: it is
     the first thing people read, and the old README claimed
     "no gameplay code yet" long after v0.7 shipped. -->

- **Latest release: [v0.25.8](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.8)**
  (2026-12-23): **more admin commands.** `!freeze`, `!disorient`,
  `!rocket`, `!moon`, `!party`, `!revive`, `!give` and more; your own
  commands in `vg_admincmds.cfg`; `!map` keeps the map rotation.
- **[v0.25.7](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.7)**
  (2026-12-21): **bugfix release.** No more big ring over the screen after
  a panzerfaust shot on servers with infinite ammo; ET 2.60b players who
  drop on big maps (too little memory) now get the fix shown in the error
  window.
- **[v0.25.6](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.6)**
  (2026-12-21): **bugfix release.** The server browser keeps the server
  you clicked while the list loads, so JOIN connects to it.
- **[v0.25.5](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.5)**
  (2026-12-21): **bugfix release.** A single click on a server in the
  browser now always selects that server, so JOIN connects to it.
- **[v0.25.4](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.4)**
  (2026-12-20): **bugfix release.** Players you cannot see (server
  anti-wallhack) no longer appear on top of you on the compass and the
  command map.
- **[v0.25.3](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.3)**
  (2026-12-20): **bugfix release.** Maps can no longer change the mouse cursor
  (`vg_map_ui_remap`), the server browser joins the server you selected,
  aim down sights works with the silenced pistols, no more "ghost" enemies
  on the compass (`vg_map_spotenemies`), and the `+stats` / `+topshots` /
  `+objectives` windows no longer cover each other.
- **[v0.25.2](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.2)**
  (2026-12-17): **bugfix release.** Mistakes in a map no longer stop the
  server (tested with 2994 maps from wolffiles.eu), and `vg_tie_limit`
  ends maps that never finish because the score is tied.
- **[v0.25.1](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.1)**
  (2026-12-16): **bugfix release.** Map downloads no longer hang at a map
  change, no server crash at the end of maps without a camera point for
  the winning team, players with the original ET 2.60b can join again
  (`g_guidCheck`), bots keep the team the game mode gave them, waypoints
  for teuthonia_final and 1v1dm.
- **[v0.25.0](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.25.0)**
  (2026-12-15): **Juggernaut, Freeze Tag and Blueprint.** Three new game
  modes for fun servers (`/callvote mode juggernaut|freezetag|blueprint`,
  VOTE > MISC > GAME MODE), aim down sights on the Alt Weapon key
  (`vg_fun_ads`, off by default), bot freeze for aim practice
  (`vg_bot_freeze`, `!bot freeze`), more fire support with no charge
  cost, medal icons and a new `+stats` window. ET: Legacy clients are
  recognised again. Dev functions removed: `vanguard_dev`,
  `vanguard_hitbox_debug`, `vanguard_diag_dump` and the hitbox debug
  overlay are gone. Pk3: `vanguard_v000.025.000.pk3`.
- **Previous:** [v0.24.1](https://github.com/vanguardmod/vanguard-mod/releases/tag/v0.24.1)
  (2026-12-09): **Map veto and knife round texts.** Bugfix release for
  v0.24.0: the German veto panel and veto / knife round messages name
  both teams correctly. Pterodactyl needs egg
  v1.3.1 or later since v0.16.0 (in the panel: **Update Egg**, never
  Import Egg).

## Screenshots

<!-- Images live in vanguardmod/vanguard-media (© VanguardMod, all rights
     reserved) and are shown here straight from that repo, never copied
     into this GPL repo. Keep them current: after a release that changes
     one of these screens, swap in the new media file (file names and
     versions: the folder INDEX.md files in the media repo). State of
     2026-12-08 (mod v0.20.0): media#60 re-shot the menus, admin pages,
     chat looks, scoreboard, banner, Gun Game / Hide 'n Seek / Zombie,
     dog tag and trip mine limbo shots and the Hide 'n Seek GIFs with the
     published v0.20.0 release build (same file names; the history below
     says where the older versions came from). Before that, 2026-12-07
     (mod v0.19.2): the typing-bar shot comes from the
     published v0.19.2 release build at the new default chat text size
     1.25 (media#58). Looks A and C, the main menu hub (v0.19.0 news) and
     the Gun Game HUD come
     from the published v0.19.0 release build (media#54: 1920x1080,
     version label v0.19.0, no DEVELOPMENT BUILD tag, only the test
     client and bots on screen). ESC overview, server browser, VOTE >
     MISC, key bindings and the BANNERS / LEVELS pages are the v0.18.0
     release shots (media#53); those screens did not change in v0.19.0.
     Dog tag models since v0.14.0; trip mine shots with the owner's trip
     mine models (media#43). The hider cam GIF is the v0.17.1 feature
     shot (media#50), the same one the manual uses. The two Zombie
     shots come from the rig run of the Zombie branch before v0.20.0
     (media#59, 1600x900, bots only); the VOTE > MISC shot with the
     ZOMBIE row came with media#60. 2026-12-08 (mod v0.21.0): media#66
     added the Trickjump, Last Man Standing, 1v1 Duel and One in the
     Chamber shots and re-shot VOTE > MISC (every mode button) and the
     key bindings page (TRICKJUMP section) with a v0.21.0
     release-version build. 2026-12-08 (mod v0.22.0): media#69 re-shot
     the Lua HUD for the `oitc-teams` rename; media#70 added the built-in
     One in the Chamber and the Hide 'n Seek no-map-clock shots and
     re-shot VOTE > MISC (ONE IN THE CHAMBER row) with a v0.22.0
     release-version build. 2026-12-09 (mod v0.24.0): media#73 added the
     cup/ folder; the knife round side choice and the map veto panel
     shown below come from the published v0.24.0 release build (goldrush,
     bots only). No other shown screen changed in v0.23.0 / v0.24.0.
     2026-12-15 (mod v0.25.0): media#9 added the Juggernaut, Freeze Tag,
     Blueprint, aim down sights, BOT FREEZE page, +stats window and medal
     scoreboard shots (1920x1080, bots only, no version string in the
     image); the VOTE > MISC cell now shows the GAME MODE rows crop
     (`menus-esc-vote-gamemode.png`, third row new in v0.25.0) instead
     of the full v0.22.0 page. -->

### Trailer

<!-- Music trailer from vanguardmod/vanguard-media (videos/trailer-music{,-de}.mp4,
     mod v0.19.0 footage, © VanguardMod, not covered by this repository's
     GPL). GitHub READMEs do not play repository MP4 files inline, and
     GitHub's file page does not play them on a phone either, so the
     poster links to the media repo's player on GitHub Pages (built from
     vanguardmod/vanguard-media site/; phones get a 720p copy, desktops 1080p).
     The GitHub file links stay as a fallback. Music:
     "Trap Epic" by Anton Vlasov (Pixabay Content License, no attribution
     required; credited anyway); licence text in the media repo's
     videos/INDEX.md. -->
<a href="https://vanguardmod.github.io/vanguard-media/"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/videos/trailer-music.png" alt="VanguardMod music trailer: poster frame of a fight on oasis, click to play the video"></a>

▶ **[Watch the trailer](https://vanguardmod.github.io/vanguard-media/)**
(2:05, plays on phones too: bot battles, server hub, trip mine, Gun Game,
hider cam, the new chat) · short feature clips (Gun Game, trip mine,
Hide 'n Seek, menus, chat) on the
[same page](https://vanguardmod.github.io/vanguard-media/#feature-clips) and in the
[media repo's video table](https://github.com/vanguardmod/vanguard-media#videos)
(Deutsch: [deutsche Fassung des Trailers](https://vanguardmod.github.io/vanguard-media/de/)) ·
file on GitHub: [EN](https://github.com/vanguardmod/vanguard-media/blob/main/videos/trailer-music.mp4) /
[DE](https://github.com/vanguardmod/vanguard-media/blob/main/videos/trailer-music-de.mp4) ·
official YouTube channel:
[youtube.com/@vanguardmod](https://youtube.com/@vanguardmod) (English).

<sub>Music: "Trap Epic" by Anton Vlasov (Pixabay, Pixabay Content License; details in [videos/INDEX.md](https://github.com/vanguardmod/vanguard-media/blob/main/videos/INDEX.md#music-trailer)).</sub>

### Screenshots

<table>
<tr>
<td colspan="2"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-main.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-main.png" alt="Main menu server hub: rail buttons, quick-join cards for the official FUN, CUP and INSANITY servers, news from the changelog, Discord and status boxes"></a><br>The main menu "server hub" (v0.19.0): quick join to the official servers, news, Discord and server status</td>
</tr>
<tr>
<td colspan="2"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/chat/chat-typing-c.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/chat/chat-typing-c.png" alt="The new chat while typing: chat window with ALL / TEAM / FIRETEAM / ADMIN tabs, input bar with the TEAM channel pill, an @mention completed with TAB, character counter and key hints"></a><br>The new chat (v0.19.0, text size v0.19.2): typing bar with channel pill, TAB to switch the channel, @ + name + TAB to mention a player</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/chat/chat-style-a.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/chat/chat-style-a.png" alt="Chat look A, rows: one dark row per message with time, ADMIN / ALL / SERVER / TEAM / FIRETEAM badge, class letter and the name in team colour"></a><br>Chat look A "Rows" (`cg_vgChatStyle 1`): time, channel badge, class, team colour</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/chat/chat-style-c.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/chat/chat-style-c.png" alt="Chat look C, window: chat history in a window with ALL / TEAM / FIRETEAM / ADMIN tabs"></a><br>Chat look C "Window" (`cg_vgChatStyle 3`) with channel tabs; also Minimal (default) and Classic</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-esc-main.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-esc-main.png" alt="The redesigned in-game menu (ESC): match bar, menu rail, the running match with map picture, your team and class, news, Discord and server"></a><br>The redesigned in-game menu (ESC, v0.18.0): match, you, news and server at a glance</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-browser-nopreview.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-browser-nopreview.png" alt="Server browser listing VanguardMod servers with the VG badge; the detail panel shows the NO PREVIEW card for a map that is not installed"></a><br>Server browser (v0.18.0): every mod listed, NO PREVIEW card for maps you do not have yet</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/cup/cup-kniferound-side.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/cup/cup-kniferound-side.png" alt="Knife round won: KNIFE ROUND Axis won - choosing the side 0:28, your team chooses /side stay, swap, attack or defence"></a><br>Knife round (cup, `vg_kniferound 1`, v0.24.0): the winning team picks its side with `/side`</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/cup/cup-veto-panel.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/cup/cup-veto-panel.png" alt="Map veto panel in a bo3 veto: Allies BAN 1:28, battery and goldrush picked, radar and railgun banned, oasis and fueldump free; centre print Your turn: BAN a map /veto map"></a><br>Map veto (cup, `ref veto start bo3`, v0.24.0): bans and picks with `/veto &lt;map&gt;`</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-juggernaut-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-juggernaut-hud.png" alt="Juggernaut: the banner JUGGERNAUT with the crowned player's name, weapon and score, the leader line below, the flamethrower firing at a bot"></a><br>Juggernaut (`vg_mode juggernaut`, v0.25.0): one player wears the crown, everybody hunts them</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-freezetag-thaw.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-freezetag-thaw.png" alt="Freeze Tag: an ice-blue frozen team mate, the thaw bar Thawing 31% under the crosshair, round line and players standing per team"></a><br>Freeze Tag (`vg_mode freezetag`, v0.25.0): the killed are frozen, team mates thaw them</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-blueprint-build.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-blueprint-build.png" alt="Blueprint: an engineer in his team's build site, Building: Antenna 16%, the stage bars of both teams, salvage count and race clock"></a><br>Blueprint (`vg_mode blueprint`, v0.25.0): two teams race to build a five-stage structure</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-adminbotfreeze-en.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-adminbotfreeze-en.png" alt="Admin menu, BOT FREEZE page: status line, toggles BOTS DON'T MOVE / BOTS HOLD FIRE / BOTS DON'T TURN and the presets"></a><br>Bot freeze for aim practice (admin menu → BOT FREEZE, `vg_bot_freeze`, `!bot freeze`, v0.25.0)</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-ads.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-ads.png" alt="Aim down sights: the MP 40 raised to the eye, the view zoomed slightly, no crosshair"></a><br>Aim down sights (fun mode, `vg_fun_ads`, v0.25.0): the weapon comes up to the eye</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-ads-hip.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-ads-hip.png" alt="The same spot without aiming: hip fire, stock view with crosshair"></a><br>The same spot from the hip, for comparison</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-stats.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-stats.png" alt="+stats: the PLAYER STATS window with WEAPONS, COMBAT, RANK and SKILLS sections, skill icons, level stars and medal icons"></a><br>The redesigned `+stats` window (v0.25.0)</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-scoreboard.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-scoreboard.png" alt="Scoreboard, XP view: one medal icon per skill with the count as a small number"></a><br>Medal icons in the scoreboard (v0.25.0)</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-esc-vote-gamemode.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-esc-vote-gamemode.png" alt="VOTE, MISC page, GAME MODE rows: NORMAL GAME, HIDE 'N SEEK, GUN GAME, ZOMBIE, TRICKJUMP, LAST MAN STANDING, 1V1 DUEL, ONE IN THE CHAMBER and the third row JUGGERNAUT, FREEZE TAG, BLUEPRINT"></a><br>Game modes (since v0.18.0, third row v0.25.0): vote for Hide 'n Seek, Gun Game, Zombie, Trickjump, Last Man Standing, 1v1 Duel, One in the Chamber, Juggernaut, Freeze Tag or Blueprint (VOTE → MISC → GAME MODE)</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-gungame-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-gungame-hud.png" alt="Gun Game HUD line: round, team score, step 1/16 Thompson, next MP40"></a><br>Gun Game (`vg_mode gungame`, v0.18.0): step, weapon and the next weapon on the HUD</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-zombie-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-zombie-hud.png" alt="Zombie HUD as a human: Humans 5 : 3 Zombies, you are HUMAN: survive!, two green-tinted zombies in front of the gun"></a><br>Zombie (`vg_mode zombie`, v0.20.0): humans against green-glowing zombies</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-zombie-last-human.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-zombie-last-human.png" alt="Zombie HUD as a zombie: Humans 1 : 7 Zombies, LAST HUMAN alert with the player's name"></a><br>Zombie: the LAST HUMAN alert</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trickjump-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trickjump-hud.png" alt="Trickjump HUD: running timer, speed in UPS and the checkpoint split against personal best and server record"></a><br>Trickjump (`vg_mode trickjump`, v0.21.0): timer, speed and splits</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trickjump-zones.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trickjump-zones.png" alt="Trickjump course zones on oasis: green start, yellow checkpoint and red finish outlines"></a><br>Trickjump: the course zones admins place in game</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-lms-hurryup.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-lms-hurryup.png" alt="Last Man Standing: round line with players left and the red HURRY UP health loss line"></a><br>Last Man Standing (`vg_mode lms`, v0.21.0): no respawn, the hurry-up ends every round</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-duel-queue.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-duel-queue.png" alt="1v1 Duel HUD: score, first to N, clock, your place in the queue and who is next"></a><br>1v1 Duel (`vg_mode duel`, v0.21.0): two fight, the others queue with `/duel`</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-oitc-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-oitc-hud.png" alt="One in the Chamber HUD: round 1 of 5, 7 of 7 left, clock, Lives 3 Bullets 1 Kills 0, a bot in front and the FIGHT! centre print"></a><br>One in the Chamber (`vg_mode oitc`, v0.22.0): one bullet, a hit kills, a kill gives the bullet back</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-lua-oitc-hud.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-lua-oitc-hud.png" alt="One in the Chamber team edition, a game mode written in Lua: mode line with Axis : Allies, lives, kills, one bullet, players still in per team"></a><br>Its team edition written in Lua (`oitc-teams`, the `lua_modules` example since v0.21.0)</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-hns-noclock.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-hns-noclock.png" alt="Hide 'n Seek without a map clock: the top-right clock counts up, the Hide 'n Seek bar shows the round time and the hiders left"></a><br>Hide 'n Seek without a map clock (v0.22.0): the round limit ends the map</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trickjump-record.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trickjump-record.png" alt="Trickjump finish with NEW SERVER RECORD"></a><br>Trickjump: a new server record</td>
</tr>
<tr>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-controls-vanguardmod-en.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-controls-vanguardmod-en.png" alt="Options, Controls, VanguardMod: the key bindings page for the mod's own commands"></a><br>Key bindings for every mod command (Options → Controls → VANGUARDMOD)</td>
<td width="50%"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/progress/progress-skill-rating.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/progress/progress-skill-rating.png" alt="Scoreboard in the Skill Rating view with win probability and map bias"></a><br>Skill rating in the scoreboard (double-TAB switches to the Prestige view)</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/gifs/fun-modes-hns-release.gif"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/gifs/fun-modes-hns-release.gif" alt="Hide 'n Seek: the seeker's blindfold lifts and the seek phase starts"></a><br>Hide 'n Seek (fun mode, v0.16.0): the seekers' blindfold lifts</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-hns-radar-ping.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-hns-radar-ping.png" alt="Hide 'n Seek: radar pings of the hiders after a taunt"></a><br>Hide 'n Seek: radar ping of the hiders after a taunt</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/banners/banners-positions-en.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/banners/banners-positions-en.png" alt="Server banners at the top, as a popup, as a centre print and in the chat"></a><br>Server banners (v0.16.0): top, popup, centre and chat at once</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-adminlevels-en.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-adminlevels-en.png" alt="Admin menu, LEVELS page: the in-game level editor with the rights of level 5"></a><br>In-game level editor (admin menu → LEVELS, `!level`)</td>
</tr>
<tr>
<td colspan="2"><a href="https://github.com/vanguardmod/vanguard-media/blob/main/gifs/fun-modes-hns-hidecam.gif"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/gifs/fun-modes-hns-hidecam.gif" alt="Hide 'n Seek hider cam: a hider presses F5, the view switches to a third-person camera that zooms out and turns once around the hider, the visibility meter reads low"></a><br>Hide 'n Seek hider cam (v0.17.1): F5 shows your own hiding spot from outside, with the visibility meter</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-hns-round-end.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-hns-round-end.png" alt="Hide 'n Seek round end: THE HIDERS WIN with the survivor count"></a><br>Hide 'n Seek: round end, XP for every hider who survived</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trip-mine-limbo.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trip-mine-limbo.png" alt="Engineer limbo weapon card with the + TRIP MINE tag"></a><br>Trip mines are engineer only since v0.16.0: "+ TRIP MINE" tag in the limbo menu</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trip-mine.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trip-mine.png" alt="Trip mines mounted on a corridor wall with Axis (red) and Allied (blue) wires"></a><br>Trip mines (fun mode): the mine on the wall with Axis and Allied wire</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-trip-mine-killfeed.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-trip-mine-killfeed.png" alt="A trip mine kill in the kill feed with the trip mine icon"></a><br>A trip mine kill in the kill feed</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-dog-tag-model.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-dog-tag-model.png" alt="VanguardMod's own Axis and Allied dog tag models"></a><br>Dog tags (fun mode), VanguardMod's own models by wahke</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/fun-modes/fun-modes-dogtag-award.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/fun-modes/fun-modes-dogtag-award.png" alt="Roll of honor with the Soul Collector award"></a><br>The "Soul Collector" award for the most dog tags</td>
</tr>
<tr>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/menus/menus-adminbanners-en.png"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-adminbanners-en.png" alt="Admin menu, BANNERS page: banner list, edit form with colour preview and the where-it-appears mock screen"></a><br>Server banners editor (admin menu → BANNERS, `!banner`)</td>
<td><a href="https://github.com/vanguardmod/vanguard-media/blob/main/gifs/fun-modes-trip-mine-switch.gif"><img src="https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/gifs/fun-modes-trip-mine-switch.gif" alt="The landmine key switches between landmine and trip mine"></a><br>Trip mine on the landmine key: press it again to switch</td>
</tr>
</table>

More screenshots, English and German, in
[vanguardmod/vanguard-media](https://github.com/vanguardmod/vanguard-media) (© VanguardMod,
all rights reserved, not covered by this repository's GPL) and in the
[manual](https://github.com/vanguardmod/vanguard-manual/releases/latest).

## Download

- **GitHub Releases:** <https://github.com/vanguardmod/vanguard-mod/releases>.
  Every tag has two archives:
  - `vanguard-<tag>-server.zip` — server modules (`qagame`/`tvgame`)
    for every [supported platform](#supported-platforms) plus the
    multi-platform `.pk3`, with
    `INSTALL.md` (= [`docs/INSTALL_SERVER.md`](docs/INSTALL_SERVER.md)).
  - `vanguard-<tag>-client.zip` — only the `.pk3` clients need, with
    `INSTALL.md` (= [`docs/INSTALL_CLIENT.md`](docs/INSTALL_CLIENT.md)).
  - The **manual** as PDF, English (`vanguardmod-manual-<manual tag>.pdf`)
    and German (`vanguardmod-manual-<manual tag>-de.pdf`), is
    attached to the release on its own and included in the server
    archive under `manual/` (not in the client archive). The
    manual release bundled is pinned in
    [`docs/MANUAL_VERSION`](docs/MANUAL_VERSION) (releases after
    v0.9.0).
- **Website:** [vanguardmod.com](https://vanguardmod.com) gets a
  downloads page (`/en/downloads`, `/de/downloads`) that lists the
  latest mod build, the manual and the config builder, read from the
  same GitHub releases.
  <!-- As of 2026-12-04 the live site is still the "coming soon" page;
       downloads, server list and ban list exist only on the website's
       staging branch. Drop this note once they are deployed. -->
  It is not live yet; until then use GitHub Releases.
- **Game server panels:** the Pterodactyl egg
  [`egg-vanguardmod.json`](https://github.com/vanguardmod/vanguard-egg/releases/latest/download/egg-vanguardmod.json)
  and the Docker image `ghcr.io/vanguardmod/gameserver` (x86_64 + ARM64)
  from [vanguardmod/vanguard-egg](https://github.com/vanguardmod/vanguard-egg)
  install the latest ETLegacy and VanguardMod releases (or pinned versions)
  with one of the official profiles cup, fun or insanity, and update them on
  reinstall. A weekly CI run there tests the latest ETLegacy with the mod.
  <!-- Why here too: v0.16.0 changed the pk3 names (zero-padded) and egg
       v1.3.0 cannot install (the panel cuts its script), so admins on an
       old egg silently keep the old mod. Same wording as the pterodactyl
       README ("Update Egg, never Import Egg"). -->
  Mod v0.16.0 and later need egg v1.3.1 or newer; to update an installed
  egg use **Update Egg** on the existing egg, never **Import Egg** (an
  import creates a second egg and the servers keep the old one).
  Manual: chapter 2, "Hosting with Pterodactyl".

## Features

### Cup mode and fun mode (`vg_fun`)

One master cvar picks the mode; it is latched, so it only changes at
the next `map_restart` and a match can never switch mode halfway.

| `vg_fun` | Mode | What it means |
|---|---|---|
| `0` (default) | cup | Every `vg_fun_*` sub-cvar is ignored and the cup default (= upstream engine value) is used. |
| `1` | fun | The `vg_fun_*` sub-cvars are live and admins can tune them. |

Kill, connect, disconnect, weapon-stats and init log lines carry
`mode=cup|fun`, so stats from the two modes are never mixed. Fun-mode
features (all off / at cup values unless `vg_fun 1`):

| Feature | Cvars | Since |
|---|---|---|
| Falldamage per band | `vg_fun_falldmg_dmg_10/15/25/50`, `vg_fun_falldmg_gib_health` | v0.7.1 |
| Double-jump (per class, height, stamina) | `vg_fun_doublejump`, `vg_fun_doublejump_height`, `_classes`, `_stamina` | v0.7.2; airborne fix + cgame prediction in v0.7.4 |
| Falldamage tier 2: landing thresholds and stun times | `vg_fun_falldmg_delta_*`, `vg_fun_falldmg_kb_*` | v0.7.4 |
| Fast-reload | `vg_fun_fastreload_multiplier` | v0.7.4 |
| Throwing knives (hold weapalt / MOUSE2 with the knife, release to throw, pick-up refills) | `vg_fun_throwknives`, `_count`, `_damage`, `_speed`, `_chargetime`, `_classes`, `_lifetime` | v0.9.0 |
| Shove with `+activate` | `vg_fun_shove`, `_strength`, `_cooldown` | v0.10.0 |
| Goomba stomp | `vg_fun_goomba`, `_damage` | v0.10.0 |
| Weapon wars (panzer / sniper / rifle / knife) | `vg_fun_weaponwar`, `_ammo_regen`, `_damage`, `_reload` | v0.10.0 |
| Headshot-only, instagib | `vg_fun_headshotonly`, `vg_fun_instagib` | v0.10.0 |
| Infinite sprint, low gravity | `vg_fun_infinitesprint`, `vg_fun_lowgrav` | v0.10.0 |
| Health / ammo regeneration | `vg_fun_regen_health`, `_regen_health_delay`, `vg_fun_regen_ammo` | v0.10.0 |
| Knockback multiplier | `vg_fun_knockback` | v0.10.0 |
| Medics drag wounded teammates | `vg_fun_dragbodies` | v0.10.0 |
| Free gravity (absolute value, e.g. moon maps) | `vg_fun_gravity` | v0.11.0 |
| Map settings for mappers (worldspawn keys / `maps/<mapname>.vgfun`) | `vg_fun_mapsettings` (operator switch) | v0.11.0 |
| Play dead (`/vg_playdead`, stock death / revive animations) | `vg_fun_playdead`, `_classes`, `_mintime`, `_maxtime`, `_cooldown`, `_getup`, `_objective`, `_bots` | v0.13.0 |
| Poison syringes (cured by health packs / cabinets / adrenaline); since v0.14.0 a green screen vignette while poisoned, client cvar `cg_vg_poisonVignette` | `vg_fun_poison`, `_damage`, `_interval`, `_duration`, `_lethal`, `_cure`, `_cooldown`, `_ammo`, `_range`, `_effects`, `_slow` | v0.13.0 |
| Dog tags (`/vg_dogtags`, kill confirmed / denied); since v0.14.0 VanguardMod's own dog tag models; since v0.15.0 a scoreboard column, +stats row, "Soul Collector" award, games.log stats block | `vg_fun_dogtags`, `_lifetime`, `_max`, `_xp`, `_deny`, `_revive`, `_announce`, `_anydeath` | v0.13.0 |
| Wounded players are slower | `vg_fun_hurtspeed`, `_start`, `_floor`, `_classes` | v0.13.0 |
| Drop / give items (`/vg_drop weapon\|nade\|clip`); since v0.14.0 VanguardMod's own clip models | `vg_fun_drop`, `_weapons`, `_cooldown`, `_teamonly`, `_lifetime`, `_nades`, `_clips`, `_max`, `_perplayer`; since v0.25.0 `_self_grace` (ms the dropper cannot take his own grenade / clip back by touch) | v0.13.0 |
| Insanity switches: instant spawn, infinite ammo, no charge cost (anti-crash: pause while entity slots run low); since v0.25.0 no charge cost also raises the airstrike / artillery budget per team and minute (default 30, `-1` = no limit, `0` = stock; never lower than stock), `!insanity firesupport` and the admin FIRE SUPPORT buttons | `vg_fun_instantspawn`, `vg_fun_infiniteammo`, `vg_fun_nocharge`, `_classes`, `_reserve`, `_firesupport` | v0.13.0; fire support budget v0.25.0 |
| Any class picks up any weapon | `vg_fun_pickany`, `_classes`, `_weapons` | v0.13.0 |
| MP40 and Thompson together | `vg_fun_bothsmg` | after v0.25.8 |
| Pack throwing (further, higher, lobs) | `vg_fun_packthrow`, `_pitch`, `_up`, `_packs` | v0.13.0 |
| Medics share adrenaline (`/vg_adrenother`, syringe, `+activate`) | `vg_fun_adrenshare`, `_range`, `_duration`, `_self`, `_xp` | v0.13.0 |
| Take over a dead teammate's class | `vg_fun_classsteal`, `_ms`, `_classes`, `_ammo`, `_keep`, `_charge`, `_limits` | v0.13.0 |
| Steal a uniform from behind (victim stays alive) | `vg_fun_livesteal`, `_ms`, `_range`, `_cone`, `_cooldown`, `_notify`, `_xp` | v0.13.0 |
| More weapon wars: grenade, riflenade, flamethrower, poison, smoke, binoculars, pliers, mortar, smg, mg, pistol | `vg_fun_weaponwar`, `_charge`, `_pliers_damage`, `_pliers_rate`, `_smoke_damage` | v0.14.0 |
| Missile cam / mortar cam (picture-in-picture, players opt out with `cg_vgMissileCam`) | `vg_fun_missilecam` | v0.14.0 |
| Killer cam (view follows your killer after death, `cg_vgKillerCam 0` opts out) | `vg_fun_killercam`, `_time` | v0.14.0 |
| Venom rotary gun (available only once its weapon assets are installed; the mod does not ship them yet) | `vg_fun_venom`, `_spinup`, `_spindown`, `_firerate`, `_damage`, `_spread`, `_clip`, `_ammo`, `_heat`, `_heat_time`, `_heat_recovery`, `_cooldown` | v0.14.0 |
| The server's own numbers: damage and blast radius per weapon group, headshots, adrenaline, medic healing, cabinets, stamina, team damage that hits back, hit sound by damage (all stock by default, players only) | `vg_fun_dmg_*`, `vg_fun_radius_*`, `vg_fun_headshot_min`, `vg_fun_adrenaline_damage`, `vg_fun_medicregen`, `_high`, `_pause`, `vg_fun_cabinet_health`, `_ammo`, `vg_fun_stamina`, `vg_fun_reflect`, `_weapons`, `vg_fun_hitvolume` | next release |
| Trip mines: engineers mount a mine on a wall, a teammate's pliers arm it like a landmine (v0.17.0, `_pliers 0` = old auto-arm), a wire spans the corridor, enemies set it off; owner / enemy engineers defuse with pliers; own mine model (first and third person) since v0.16.0, stock W:ET stand-ins for the sounds | `vg_fun_tripmines` (engineers only, landmine key 7, limbo loadout tag since v0.16.0), `_classes` (deprecated), `_arm`, `_wire`, `_damage`, `_radius`, `_delay`, `_per_player`, `_per_team`, `_wire_visible`, `_charge`, `_pliers` (v0.17.0) | v0.15.0 |
| Hide 'n Seek: rounds of hiding (seekers frozen and blind, the server does not even send them the hiders) and seeking; found hiders join the seekers; taunts (sound / radar ping) against camping; XP and `VG_HnS` log lines; Omni-bots seek (waypoints for adlernest_hns in the server ZIP since v0.17.1); `!hns on\|off\|restart`; hider cam (F5, `vg_hidecam`) with a visibility meter (`cg_vgHideMeter`) since v0.17.1; seekers hunt with a pistol + knife since v0.19.3 (`vg_fun_hns_seeker_weapon`, `class` = class weapons) | `vg_fun_hns`, `_hidetime`, `_seektime`, `_seekers`, `_infect`, `_blind`, `_taunt`, `_bots`, `_hidecam`, `_hidecam_time`, `_hidecam_cooldown` (v0.17.1), `_seeker_weapon` (default `pistol` since v0.19.3), `_maptime` (v0.22.0, default 0 = no map clock, the round limit ends the map), `_maxrounds` (default 8 since v0.22.0), ... (see `docs/VG_FUN_MODE.md`) | v0.16.0 |
| Gun Game (game mode `vg_mode gungame`, also `!mode gungame` / `/callvote mode gungame`): a weapon ladder race, each kill with your step's weapon gives the next one, the first knife kill on the last step wins; knife kills steal a step, suicides / teamkills cost one; only the step weapon + knife; HUD line with step, weapon and leader; `VG_GunGame` log lines; Omni-bots play | `vg_mode_gungame_ladder`, `_killsperstep`, `_knifesteal`, `_suicidedemote`, `_spawnprotect`, `_refill`, `_ammoregen`, `_freecharge`, `_classtools`, `_teamwin`, `_rounds`, `_respawn`, `_preptime`, `_endtime`, `_minplayers` (see `docs/GAME_MODES.md`) | v0.18.0 |
| Zombie (game mode `vg_mode zombie`, also `!mode zombie` / `/callvote mode zombie`): infection rounds; after a countdown patient zero turns into a zombie, zombies (knife only, more health, faster, higher jump, green tint) respawn, humans do not: a dead human rises as a zombie; the zombies win when every human is infected, the humans when the round time runs out; last-human alert, winner banner, XP, rounds per map; `VG_Zombie` log lines; Omni-bots play | `vg_mode_zombie_first`, `_firstpct`, `_team`, `_health`, `_speed`, `_jump`, `_damage`, `_respawn`, `_infectdelay`, `_humanweapon`, `_roundtime`, `_rounds`, `_preptime`, `_endtime`, `_minplayers`, `_tint`, `_xp_survive`, `_xp_infect`, `_xp_zombiewin` (see `docs/GAME_MODES.md`) | v0.20.0 |
| Trickjump (game mode `vg_mode trickjump`, also `!mode trickjump` / `/callvote mode trickjump`): no damage, timed runs over a course of start / finish / checkpoint zones that admins place in game (`/vg_tj_zone`, stored in `trickjump/<map>.vgtj`), splits against the personal best and the server record, records per course in `fs_homepath`, `/save` `/load` `/tjreset` `/tjtop`, HUD timer + speed meter (`cg_vgTjHud`), zone outlines; `VG_Trickjump` log lines; Omni-bots off by default | `vg_mode_trickjump_falldamage`, `_selfdamage`, `_saveslots`, `_savecooldown`, `_loadcooldown`, `_saveground`, `_cporder`, `_cprequired`, `_markers`, `_stamina`, `_bots`, `_zonesize`, `_zoneheight`, `_toplist`, `_announce`, `_loadout` (see `docs/GAME_MODES.md`) | v0.21.0 |
| Last Man Standing (game mode `vg_mode lms`, also `!mode lms` / `/callvote mode lms`): rounds without respawn (`_lives`, default 1), free-for-all or team variant (`_teams 1`, medics revive within `_revivetime`), the last one standing wins; hurry-up damage that rises until the round ends, round HUD (who is left, round, clock), winner banner, XP for kills, survival and the win, configurable loadout; `VG_LMS` log lines; Omni-bots play | `vg_mode_lms_teams`, `_lives`, `_respawn`, `_revivetime`, `_roundtime`, `_hurryup`, `_hurrydamage`, `_hurrytick`, `_rounds`, `_preptime`, `_endtime`, `_minplayers`, `_weapon`, `_xp_kill`, `_xp_survive`, `_xp_win` (see `docs/GAME_MODES.md`) | v0.21.0 |
| One in the Chamber (game mode `vg_mode oitc`, also `!mode oitc` / `/callvote mode oitc`, VOTE > MISC button): free-for-all rounds, the knife and one pistol with one bullet and no reserve, a pistol hit kills (optional headshot-only), a kill puts the bullet back, lives per round, the last one standing wins (clock end: most lives, then most kills), Last Man Standing's hurry-up; HUD with own lives / bullets / kills, banners, XP; `VG_OITC` log lines; Omni-bots hold the pistol when loaded and the knife when empty | `vg_mode_oitc_lives`, `_respawn`, `_roundtime`, `_hurryup`, `_hurrydamage`, `_hurrytick`, `_rounds`, `_preptime`, `_endtime`, `_minplayers`, `_bullets`, `_refund`, `_knife`, `_headshot`, `_xp_kill`, `_xp_win`, `_weapon` (see `docs/GAME_MODES.md`) | v0.22.0 |
| 1v1 Duel (game mode `vg_mode duel`, also `!mode duel` / `/callvote mode duel`): two players fight, the others queue as spectators (`/duel`, `/leave`), first to N round wins, winner stays or both rotate, countdown per round, the same loadout and full health for both, fixed or automatic spawn points far apart; HUD with score and queue place, banners, XP; `VG_Duel` log lines; Omni-bots queue and duel | `vg_mode_duel_wins`, `_rotation`, `_countdown`, `_roundtime`, `_endtime`, `_matchend`, `_matches`, `_weapon`, `_spawn1`, `_spawn2`, `_spawndist`, `_xp_round`, `_xp_match` (see `docs/GAME_MODES.md`) | v0.21.0 |
| Team Deathmatch (game mode `vg_mode tdm`, also `!mode tdm` / `/callvote mode tdm`, VOTE > MISC and admin FUN buttons): every enemy killed is a point for the team; target score, clock or both end the map; points for the objective, minus points for selfkills and teamkills, `/kill` off, vote for the next map; HUD score line (`cg_vgTdmHud`) | `vg_mode_tdm_type`, `_score`, `_objective`, `_negative`, `_selfkill`, `_mapvote`, `_maptime` (see `docs/GAME_MODES.md`) | next release |
| Danger zones: a covert ops marks a place through the binoculars, the team sees a red ring on the command map and is warned on walking in (`cg_vgDangerZones`) | `vg_fun_dangerzones`, `_team`, `_time`, `_radius`, `_compost` | next release |
| PPSh for both teams and a bundle grenade against trucks for experienced soldiers, both with stock models for now | `vg_fun_ppsh`, `_classes`, `_teams`, `_clip`, `_ammo`, `_rate`, `vg_fun_dmg_ppsh`, `vg_fun_bundle`, `_classes`, `_engineer`, `_heavy`, `_count`, `_cooldown`, `_damage`, `_radius`, `_vehicledamage`, `_tankdamage` | next release |
| Shotgun, Molotov cocktail, bouncing mine, gas mine and gas grenade (the mines as kinds of the landmine), poisoned throwing knives, guns without overheating, a list of the carried weapons on the screen | `vg_fun_shotgun*`, `vg_fun_molotov*`, `vg_fun_bouncemine*`, `vg_fun_gasmine*`, `vg_fun_gasnade*`, `vg_fun_throwknives_poison`, `_poison_time`, `vg_fun_noheat`; player side `cg_vgWeaponList*`, `cg_vgKindAlt`, `cg_vgKindKey` | next release |
| About sixty small rules: own mines and dynamite, blocked airstrikes, uniforms, medic and soldier weapons, SMG fire rate, dropped ammo, `/kill` limits, spawn protection, all stock by default | `vg_fun_ff_*`, `vg_fun_medic_*`, `vg_fun_airstrike_*`, `vg_fun_disguise_*`, `vg_fun_kill_*` and more, see [Small play rules](docs/VG_FUN_MODE.md#small-play-rules) | next release |
| Fast downloads straight from the game server, no web space needed (FastDL still possible), off by default | `vg_download`, `vg_download_address`, `vg_download_rate` and more, see [Downloads](docs/DOWNLOADS.md) | next release |
| House rules of a server: private messages, limits, XP decay, own votes, settings by number of players, notices, watermark, own menu, all off by default | `vg_privatemsg`, `vg_teamhits_*`, `vg_xp_*`, `vg_vote_*`, `vg_playercfg`, `vg_watermark`, `vg_servermenu` and more, see [House rules](docs/ADMIN.md#house-rules) | next release |
| Juggernaut (game mode `vg_mode juggernaut`, also `!mode juggernaut` / `/callvote mode juggernaut`, VOTE > MISC and admin FUN buttons): free-for-all, one player wears the crown as the Juggernaut (more health, takes less and deals more damage, a little faster, own weapon, default the flamethrower); whoever kills him takes the crown and a bounty; points per second with the crown and per kill, first to the win score (or the best at the map clock) wins; HUD with crown holder and scores; `VG_Jug` log lines; Omni-bots play; cup servers refuse it | `vg_mode_jug_health`, `_dmg_taken`, `_dmg_dealt`, `_speed`, `_weapon`, `_score_sec`, `_score_kill`, `_bounty`, `_winscore`, `_startdelay`, `_minplayers`, `_maptime` (see `docs/GAME_MODES.md`) | v0.25.0 |
| Freeze Tag (game mode `vg_mode freezetag`, also `!mode freezetag` / `/callvote mode freezetag`, VOTE > MISC and admin FUN buttons): team rounds, a killed player is frozen where they fell instead of dying (never gibbed, no tap-out, no damage), team mates thaw them by standing close (3 s alone, faster with more thawers, the bar decays when nobody is near), a medic's syringe adds 50 %, auto-thaw after 90 s, sudden death (no thaws) in the last 60 s; the team that freezes the whole enemy team wins the round, best of 9; ice tint, thaw bar, frozen markers on screen and command map, orbit camera while frozen; bodies in death zones / water / pits move to a dry team spawn; late joiners play from the next round; `VG_FT` log lines; Omni-bots play (only medic bots thaw so far); cup servers refuse it | `vg_mode_ft_thawtime`, `_thawradius`, `_thawsight`, `_thawstack`, `_thawmax`, `_thawdecay`, `_thawhealth`, `_thawprotect`, `_thawspot`, `_autothaw`, `_suddendeath`, `_syringe`, `_syringeboost`, `_hazard`, `_hazarddelay`, `_latejoin`, `_wins`, `_rounds`, `_roundtime`, `_timewin`, `_preptime`, `_endtime`, `_minplayers`, `_maptime`, `_weapon`, `_teamdamage`, `_mines`, `_airstrikes`, `_cleanup`, `_markers`, `_tint`, `_frozenview`, `_xp_thaw`, `_xp_survive`, `_xp_win`; client `cg_vgFtHud`, `cg_vgFtCam` (see `docs/GAME_MODES.md`) | v0.25.0 |
| Blueprint (game mode `vg_mode blueprint`, also `!mode blueprint` / `/callvote mode blueprint`, VOTE > MISC and admin FUN buttons): two teams race to build a five-stage structure (Frame, Walls, Power coupling, Antenna, Power-on) at their own build site; salvage comes from one contested Foundry (capture meter, 1 salvage per 10 s into a stock of 6 while held, catch-up for the trailing owner) and from enemy kills, and is carried on foot (a revived carrier keeps it, otherwise it drops as a pile anybody can take); engineers build with the pliers (charge bar, faster with more engineers and field-ops ammo packs), an enemy satchel or dynamite knocks a site back exactly one stage (30 s shield), a power-on that survives a 30 s countdown wins at once, otherwise stages, salvage and Foundry hold time decide after 20 minutes; base spawns, 10 s respawn; stock ET models with ET's construction look, HUD bars, world markers, zone outlines, victory camera; per-map layouts (oasis, radar, railgun, goldrush shipped) placed in game with `/vg_bp_place`, `/vg_bp_drop`; `VG_BP` log lines; Omni-bots take the Foundry, haul, build, sabotage and defuse; cup servers refuse it | `vg_mode_bp_rounds`, `_wins`, `_roundtime`, `_overtime`, `_preptime`, `_endtime`, `_minplayers`, `_maptime`, `_nosites`, `_respawn`, `_spawns`, `_spawnradius`, `_stages`, `_cost`, `_coststep`, `_buildtime`, `_buildstep`, `_buildstack`, `_buildmax`, `_chargecost`, `_builddecay`, `_powerbuild`, `_powertime`, `_powercost`, `_satchel`, `_dynamite`, `_knockdown`, `_sabotagecd`, `_sabotagefloor`, `_sabotagemargin`, `_tick`, `_stockmax`, `_capturetime`, `_capturedecay`, `_contestpause`, `_carry`, `_pickupms`, `_killdrop`, `_killdropmode`, `_killdropprot`, `_droplife`, `_dropmax`, `_carrytimeout`, `_carryspeed`, `_catchup`, `_catchupmax`, `_supplyboost`, `_supplytime`, `_supplycap`, `_siteradius`, `_foundryradius`, `_zoneheight`, `_weapon`, `_mines`, `_airstrikes`, `_cleanup`, `_xp_build`, `_xp_haul`, `_xp_sabotage`, `_xp_capture`, `_xp_save`, `_xp_win`, `_markers`, `_carriervisible`, `_victorycam`; client `cg_vgBpHud` (see `docs/GAME_MODES.md`) | v0.25.0 |
| Air control (steer in the air) and crouch slide (crouch while sprinting forward: a short slide with a fading speed boost, cooldown, no chaining); client-predicted, `!insanity aircontrol` / `!insanity slide` and the FUN panel, off in Trickjump so records stay fair | `vg_fun_aircontrol`, `_accel`, `_turn`; `vg_fun_slide`, `_boost`, `_time`, `_friction`, `_cooldown`, `_minspeed` (see `docs/VG_FUN_MODE.md`) | v0.24.0 |
| Aim down sights: the weapon comes up to the eye, slight zoom, less spread, slower walk, no sprint; per-weapon sight poses for pistols, SMGs, Kar98 / Carbine, carried MGs (sniper rifles and FG42 only if the admin adds them: off by default); the stock Alt Weapon key (MOUSE2) aims on weapons without an alt function and keeps scope / rifle grenade / silencer / MG bipod elsewhere (no rebinding), plus an optional own key `+vg_ads`; hold or toggle, client-predicted, bots never use it, `!insanity ads` and the FUN panel, off in Trickjump | `vg_fun_ads`, `_spread`, `_speed`, `_zoom`, `_time`, `_weapons` (default 23); client `cg_vgAdsToggle`, `cg_vgAdsSensitivity`, `cg_vgAdsCrosshair`, `cg_vgAdsOnAlt` (see `docs/VG_FUN_MODE.md`) | v0.25.0 |
| Aim down sights, sight polish: each weapon's pose is solved from its own rear and front sight, so the sights sit on the screen centre at every fov, aspect ratio and view angle; the sleeve (FG42: the left hand) fades out while the sights come up; the hand's recoil is damped to a quarter at full aim; the K43 stays without ADS (sniper rifles are off by default, and its stock scope mount would cover the aim point) | none of its own (the ADS settings above) | v0.25.0 |
| Map time per game mode: while a mode runs it sets the map clock itself (-1 = the map's timelimit, 0 = no clock, the mode's round or match limit ends the map, N = minutes from the mode start); when such a mode ends mid-map the map clock restarts with the full timelimit; `VG_Mode: mapclock` log line | `vg_fun_hns_maptime` (default 0), `vg_mode_<mode>_maptime` for `gungame`, `zombie`, `lms`, `duel`, `oitc`, `trickjump` (default -1; Trickjump has no rounds, so 0 falls back to the timelimit) (see `docs/GAME_MODES.md` "Map time") | v0.22.0 |

`vg_status` (server console) prints the mode and every registered
sub-cvar with its cup default plus the active features; players get the
same list on join and with `/vg_funinfo`. Details: [`docs/VG_FUN_MODE.md`](docs/VG_FUN_MODE.md).

**Key bindings (since v0.15.0):** every player command of the
mod (drop ammo / weapon / grenade, throw knife, play dead, trip mine, give
adrenaline, `/vg_funinfo`, dog tags, killer / missile cam switches, the
admin menus) can be bound in **Options → Controls → VANGUARDMOD**, with
the stock "press a key" flow. Nothing is bound by default; suggested
free keys: [`docs/INSTALL_CLIENT.md`](docs/INSTALL_CLIENT.md#key-bindings-v0150).

**For mappers:** a map can choose its own fun settings (e.g. always
`vg_fun_weaponwar sniper`, or `vg_fun_gravity 200` on a moon map) with
worldspawn keys in the .bsp or a sidecar file `maps/<mapname>.vgfun` in
its pk3. They apply only in fun mode, only for that map, never write
the operator's cvars and can be switched off with
`vg_fun_mapsettings 0`. Only `vg_fun_*` gameplay settings are allowed,
never `vg_fun` itself. See [For mappers](docs/VG_FUN_MODE.md#for-mappers).

### In-game chat (v0.19.0)

<!-- Added in the v0.19.0 README sweep: the chat makeover was only in
     the Status block and "More documentation", so the Features list
     did not mention one of the biggest client features. Keep it short;
     the full key table and every cvar live in docs/CHAT.md. -->

Client side, every look is the player's choice (Options → VIEW → CHAT):
`cg_vgChatStyle` 0 = classic ETLegacy lines, 1 = A: Rows (time, channel
badge, class letter, team colour), 2 = B: Minimal (default), 3 = C: a
window with ALL / TEAM / FIRETEAM / ADMIN tabs. `cg_vgChatStyleTyping`
picks the look while typing (default C). The typing bar (T / Y / U)
shows a coloured channel pill and a `x/142` counter; TAB switches the
channel, `@` + part of a name + TAB completes a player, UP / DOWN repeat
your last messages. Since v0.19.2 `cg_vgChatFontScale` (Options → VIEW →
CHAT → Text Size, 0.75 to 2.0, default 1.25, live preview) sets the size
of the chat text and everything around it. Console: `/vg_chatchannel`,
`/vg_chattab`. Details: [`docs/CHAT.md`](docs/CHAT.md).

### Netcode profiles

`vanguard_netcode_profile` = `public` (default, engine values), `cup`
(`sv_fps 40`, re-asserts `g_antilag 1` / `g_antiwarp 1` and verifies
them) or `custom` (VanguardMod touches nothing). Latched like `vg_fun`
and independent of it. Details: [`docs/CUP_VS_PUBLIC.md`](docs/CUP_VS_PUBLIC.md).

### Cup client cvar rules

Since v0.8.1 the `cup` profile also applies client cvar restrictions
(31 since v0.23.0, which added `cl_packetdup GE 1`) on every map load (`configs/vanguard_cvarrules_cup.cfg` in the pk3):
wallhack-style renderer switches, brightness / FOV / curve-detail
limits, and fair network and input values (`snaps 40`, `rate`,
`cl_timenudge 0`, no keyboard-turn scripts, demo recording on). A
client value outside a rule is silently set back and nobody is kicked.
`vanguard_cup_cvarrules 0` turns it off. The rules are forced through
ETLegacy's standard server-cvar mechanism (`sv_cvar`), so the cgame
applies them on every client with no extra setup. Rules, reasons and
gotchas: [`docs/CVAR_RULES.md`](docs/CVAR_RULES.md).

### Pause cooldown and 6on6 config (v0.23.0)

<!-- Added with the v0.23.0 release: server-side cup features, kept
     short; details in docs/CUP_VS_PUBLIC.md. -->

`vg_pause_cooldown` (seconds, default `0` = off) stops a team from
pausing again right after its own pause has ended; the other team and
referee / rcon pauses are never blocked, and a refused pause costs no
timeout. `etmain/configs/vanguard6.config` is a 6on6 competition config
(`ref config vanguard6`, `g_customConfig vanguard6`): ETLegacy's
`legacy6` plus the cup netcode and client cvar rules, `vg_fun 0`,
`team_maxplayers 6` and a 60 second pause cooldown. Details:
[`docs/CUP_VS_PUBLIC.md`](docs/CUP_VS_PUBLIC.md#pause-cooldown).

### IPv6 players (v0.23.0)

Servers with `net_enabled 3` accept clients that connect over IPv6
(stock ETLegacy servers drop them with "Malformed IP in userinfo").
`addip` / `g_banIPs` / `removeip` and `ref ban` take IPv6: an address
bans its /64, `network/len` any prefix. Details:
[`docs/INSTALL_SERVER.md`](docs/INSTALL_SERVER.md#ipv6-v0230).

### Knife round and map veto (v0.24.0)

<!-- Added with the v0.24.0 release: server-side cup features, kept
     short like the v0.23.0 sections; details in docs/CUP_VS_PUBLIC.md. -->

`vg_kniferound 1` plays a knife-only round when everybody is ready in
warmup; the winning team picks its side with
`/side stay|swap|axis|allies|attack|defence` (`ref kniferound
start|skip|cancel|winner|side` for referees). `ref veto start [format]`
(or `/veto start` from both teams with `vg_veto 1`) runs a ban/pick map
veto over `vg_veto_pool` (`bo1`, `bo3`, ... or a `b`/`p` sequence); the
server then plays the picked maps in order and returns to its rotation.
Both are off by default; `vanguard6` keeps them off. Details:
[`docs/CUP_VS_PUBLIC.md`](docs/CUP_VS_PUBLIC.md#knife-round).

### Multi-region hitbox

Bone-aligned hit testing with per-region damage (head, chest, gut,
groin, shoulders, knees, legs): `vanguard_hitbox_mode` (latched,
`1` = multi-region, `0` = vanilla bounding box),
`vanguard_hitbox_strict`, `vanguard_dmg_<region>`. Format of the hit
data: [`docs/HITS_FORMAT.md`](docs/HITS_FORMAT.md).

### Global ban list

Every server can enforce VanguardMod's **signed global ban list**. The
mod itself does **not** download anything: it loads a signed list file
from disk, verifies its Ed25519 signature against the project root keys
compiled into the mod, and refuses listed players at connect with a
neutral message, a `WG-XXXX-XXXX` ban id and an appeal link. The list is
Ed25519-signed, expires after 7 days and can never be rolled back to an
older serial. It contains only SHA-256 hashes of player GUIDs and public
ban ids — no names, IPs or reasons. Enforcement is on by default
(`vg_banlist 1`); the read-only serverinfo key `vg_bl` holds the serial.

**New bans apply within minutes, without a map change.** The mod checks
the list file once a minute; when it changed, the new list is verified
and players on it who are already on the server are dropped with the
normal ban message. A missing, broken, older (rollback) or expired file
never unbans anyone the current list keeps out — not even after a map
change or restart: the server keeps its own copy of the last valid list
(`banlist.good`, re-verified on every use) and enforces that until a
valid new file arrives.

**Keeping the file current (operator).** Something outside the game
must download the signed list to
`<fs_homepath>/<fs_game>/vanguardmod/banlist.txt` (usually
`<fs_homepath>/vanguard/vanguardmod/banlist.txt`):

- **Pterodactyl:** the VanguardMod egg does it for you while
  `VG_BANLIST=1` — at start-up and every 5 minutes.
- **Any other host:** run
  [`banlist/fetch-banlist.sh`](https://github.com/vanguardmod/vanguard-tools/tree/main/banlist)
  from vanguard-tools every 5 minutes (cron or the included systemd
  timer). It downloads `https://vanguardmod.com/api/v1/banlist`, checks
  that the answer is a ban list and replaces the file atomically.
- **By hand:**

```bash
curl -fsS --proto =https https://vanguardmod.com/api/v1/banlist \
     -o "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt.tmp" \
  && mv -f "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt.tmp" \
           "$HOME/.etlegacy/vanguard/vanguardmod/banlist.txt"
# optional - apply it now instead of within the next minute (console / rcon):
vg_banlist_refresh
```

Do not copy `banlist.serial` or `banlist.good`: the server writes them
itself (the highest serial it accepted, so an older list is refused, and
its copy of the last valid list).

**Neue Sperren greifen innerhalb von Minuten, ohne Kartenwechsel.** Die
Mod prüft die Listendatei einmal pro Minute; hat sie sich geändert, wird
die neue Liste geprüft und Spieler darauf, die schon auf dem Server sind,
werden mit der normalen Sperrmeldung getrennt. Eine fehlende, kaputte,
ältere (Rollback) oder abgelaufene Datei entsperrt niemanden, den die
aktuelle Liste aussperrt — auch nicht nach Kartenwechsel oder Neustart:
Der Server hält eine eigene Kopie der letzten gültigen Liste
(`banlist.good`, bei jeder Nutzung neu geprüft) und setzt diese durch,
bis eine gültige neue Datei kommt.

**Datei aktuell halten (Betreiber).** Etwas außerhalb des Spiels muss die
signierte Liste nach `<fs_homepath>/<fs_game>/vanguardmod/banlist.txt`
laden (meist `<fs_homepath>/vanguard/vanguardmod/banlist.txt`):
**Pterodactyl:** das VanguardMod-Egg erledigt das bei `VG_BANLIST=1`
selbst — beim Start und alle 5 Minuten. **Andere Hosts:**
[`banlist/fetch-banlist.sh`](https://github.com/vanguardmod/vanguard-tools/tree/main/banlist)
aus vanguard-tools alle 5 Minuten starten (Cron oder der mitgelieferte
systemd-Timer); es lädt `https://vanguardmod.com/api/v1/banlist`, prüft,
dass die Antwort eine Sperrliste ist, und ersetzt die Datei atomar.
**Von Hand:** die `curl`-Zeile oben, danach optional
`vg_banlist_refresh` in der Server-Konsole / per rcon, damit die Liste
sofort statt innerhalb der nächsten Minute gilt. `banlist.serial` und
`banlist.good` nicht kopieren — die schreibt der Server selbst.

| Cvar | Default | What it does |
|------|---------|--------------|
| `vg_banlist` | `1` | enforce the signed global ban list; `0` = off |
| `vg_bl` | read-only | serverinfo key: serial of the enforced global ban list, `none` or `off` |

| Command | Who | What it does |
|---------|-----|--------------|
| `vg_banlist_status` (rcon/console) | admin | global ban list: serial, entries, expiry, last load result |
| `vg_banlist_refresh` (rcon/console) | admin | re-read the signed list file from disk now instead of at the next once-a-minute check (`vg_banlist refresh` works too) |

The mod also exposes a neutral, server-side **extension hook**
(`src/game/g_vg_ext.h`, no-op by default) where an optional, private
add-on can plug in. The public mod ships no closed add-on code; see
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## XP save, prestige, skill rating and Lua (v0.15.0)

The server module carries SQLite and Lua (statically linked, nothing to
install), so these ETLegacy features work on every platform:

| Feature | Cvars | Default |
|---|---|---|
| XP save: XP and medals come back on reconnect (by GUID) | `g_xpSaver` (bitmask, e.g. `15`), `g_xpSaverMaxAge` (seconds, `0` = keep forever) | off |
| Prestige (collect at intermission once every skill is maxed) | `g_prestige` | on (`1`) |
| Skill rating (not in Stopwatch / LMS) | `g_skillRating` (`1`, `2` = with map bias) | on (`2`) |
| Lua scripts (ETLegacy Lua API, `luasql.sqlite3`; no native C modules) | `lua_modules`, `g_luaModuleList`, `lua_allowedModules` | none loaded |
| Lua game modes (v0.21.0): a mode written in Lua with the `vg.*` API ([`docs/LUA.md`](docs/LUA.md), manual chapter 11); examples `lua/modes/example_oitc.lua` (One in the Chamber, team edition, registers `oitc-teams` since v0.22.0, because `oitc` is built in) and `lua/modes/hello_mode.lua`, in the pk3 and as plain files in the server ZIP | `lua_modules`, then `vg_mode <name>` / `/callvote mode <name>` | none loaded |

The data lives in the mod's own database `vg_progress.db` in the mod
folder of the server homepath (`vg_progressdb`), not in the engine's
`etl.db`. Details: the release notes (`docs/RELEASE_NOTES.md`, v0.15.0)
and the manual's server admin chapter.

## Admin system

Built in (no Lua needed): admins get a **level** with named permissions
and use familiar `!commands` in chat, as `/!command` in the console, or
over rcon (`!kick 3`, `vg_adm kick 3`). Phase 1 commands: `!help`,
`!admintest`, `!time`, `!listplayers`, `!kick`, `!ban` (time-limited or
permanent, **local** to this server and separate from the global ban list),
`!unban`, `!showbans`, `!mute`/`!unmute` (with duration, survives
reconnects), `!warn`, `!put`, `!spec999`, `!setlevel`, `!levlist`,
`!levinfo`, `!readconfig`, `!lock`/`!unlock`, `!shuffle`, `!swap`,
`!restart`, `!map`, `!nextmap`, `!cancelvote`, `!passvote`, `!rename`.
Phase 2: an **in-game admin menu** (`/vg_adminmenu`, bind a key:
`bind F9 vg_adminmenu`) with player list, kick/ban/mute/warn/put/rename,
map and team controls; a name history (hashed id, names, first/last
seen — no IPs) with `!finger` and `!seen`; admin chat (`!ac`, `/ac`);
`!report <player> <reason>` for players; offline bans by id
(`!ban #1a2b3c4d 7d`); `/!` tab completion.
Since v0.14.0: `!bot` (Omni-bot control: add / kick bots, min / max
bots, difficulty, team balance, humans vs bots) and a **BOTS ...**
panel in the admin menu, behind the permission `bot` (letter `I`, by
default only levels 4 and 5), and `!war` / `!insanity` for fun servers
(permissions `war` / `X` and `insanity` / `N`, by default only `*`);
since v0.16.0 also `!hns` for Hide 'n Seek (permission
`insanity`).
Since v0.25.0: **bot freeze**, a test / practice
switch for aim tests — `vg_bot_freeze` (bit mask: `1` bots don't move,
`2` hold fire, `4` don't turn; `3` = standing targets, `7` = statues;
default `0` = off), also `!bot freeze ...` and the admin menu's own
**BOT FREEZE** page. Humans are never affected; frozen bots still take
damage and respawn frozen; every change is announced and logged
([`docs/ADMIN.md`](docs/ADMIN.md#bot-freeze-v0250-test--practice)).
Since v0.16.0: **server banners** — rotating messages in chat, centre,
top line, popup or console, each with its own conditions (game phase,
cup/fun mode, team, player count), placeholders (`{hostname}`, `{map}`,
`{nextmap}`, `{players}`, `{maxplayers}`, `{version}`, `{time}`) and an
optional German text for players with `cl_lang de`; edited with
`!banner` or the admin menu's **BANNERS ...** page and stored in
`vg_banners.cfg` (permission `banner`, letter `d`). And a **level
editor**: `!level` and the **LEVELS ...** page edit names, greetings
and permissions of `vg_adminlevels.cfg` in the game, show the admins of
each level and change their level (also offline, `!setlevel #id`); the
server only lets an admin edit levels below his own and grant what he
has himself, keeps the owner level intact, backs the file up and
reloads it (permission `leveledit`, letter `C`, not part of `*`: by
default only level 5).
Players are identified by `guid_sha256` (never the raw GUID); an admin
can only act on lower levels; ambiguous names are refused, slot numbers
are exact. First admin: `vg_admin_setlevel <slot> 5` from the server
console or rcon.

| Cvar | Default | What it does |
|------|---------|--------------|
| `vg_admin` | `1` | master switch (read at map start); `0` = no admin commands and no local ban check |
| `vg_adminlevels` | `vg_adminlevels.cfg` | levels file (names, greetings, permissions); written with defaults when missing |
| `vg_admindb` | `vg_admin.db` | admins, local bans, mutes, warnings, name history; rewritten atomically on every change |
| `vg_adminlog` | `vg_admin.log` | admin action log (short ids, no IPs); empty = off |
| `vg_admin_warnexpire` | `1d` | how long a warning counts |
| `vg_admin_warnlimit` | `0` | warnings until an automatic kick, `0` = never |
| `vg_admin_historyexpire` | `90d` | how long the name history of a player is kept after his last visit; `perm` = forever, `off` = no history |
| `vg_banners` | `1` | server banner rotation on/off (v0.16.0) |
| `vg_banners_interval` | `90` | seconds between two banners (10–3600) |
| `vg_banners_order` | `0` | `0` = file order, `1` = random without repeat |
| `vg_banners_file` | `vg_banners.cfg` | the banners file (also the import/export format) |

Design, file formats and security notes: [`docs/ADMIN.md`](docs/ADMIN.md).

## Languages

VanguardMod's own texts (server replies, fun-mode and admin messages,
menus) are available in **English and German**. The mod follows the
language of the ET: Legacy client: Options → System → Language, or
`/cl_lang de` (German) / `/cl_lang en` (English) in the console. Server
messages switch at once, menus after `/vid_restart`; texts without a
translation stay English. How it works, how to translate a new string
and the CI check: [`docs/I18N.md`](docs/I18N.md).

## Linking your player to your website account

On a vanguardmod.com-verified server, type the 8-character code from
your account page on vanguardmod.com in the console:

    /vg_link ABCD-1234

The server answers "Link request sent. Reload your account page on
vanguardmod.com in about a minute." The mod makes no web request: it
publishes a hash of the code and your GUID hash in the serverinfo key
`vg_link` for 120 s, where the website's server poller picks it up.
The code itself is never shown to other players or logged. Next to it
the server publishes a short hash of your name (`vg_ln`), so the website
can show your in-game name on your profile at once: stay on the server
until the link shows up.

Serverinfo budget: the whole serverinfo is one 1024-character string,
and a normal server already uses about 880 of it. With the 32 characters
the mod keeps free for other keys, usually only one link request fits at
a time; on a busy server with a long hostname `/vg_link` may answer
"server info is full" - try again a bit later. `vg_ln` (15 characters
for one request) is left out first when space is short. One request
per 10 s; clients without a valid `cl_guid` (bots, old 2.60b clients)
cannot link.

| Cvar / key | Default | What it does |
|------------|---------|--------------|
| `vg_link_enable` | `1` | `0` turns `/vg_link` off and withdraws pending requests (archived) |
| `vg_link` | read-only | serverinfo key: up to 3 pending requests `<c>.<g>` (c = first 16 hex of SHA-256("VGLINK:"+code), g = guid_sha256); empty = none. Contract in `src/game/g_vg_link_core.h` |
| `vg_ln` | read-only | serverinfo key (since v0.24.0, optional): per `vg_link` entry, same order, the first 8 hex of SHA-256("VGNAME:"+name as getstatus prints it) or empty; lets the website name the linked player after the matching player line. Left out when serverinfo has no room |

## Building

Full instructions: [`docs/BUILDING.md`](docs/BUILDING.md) (the same
commands CI runs). Short version on Debian/Ubuntu:

    sudo apt-get install -y build-essential cmake pkg-config git
    git clone https://github.com/vanguardmod/vanguard-mod.git   # full history: version comes from git describe
    cd vanguard
    cmake -B build \
        -DCROSS_COMPILE32=OFF -DBUILD_MOD_PK3=OFF -DFEATURE_OMNIBOT=ON \
        -DBUILD_CLIENT=OFF -DBUILD_SERVER=OFF -DBUILD_MOD=ON \
        -DBUNDLED_LIBS=ON -DFEATURE_LUA=ON \
        -DFEATURE_DBMS=ON -DFEATURE_RATING=ON -DFEATURE_PRESTIGE=ON \
        -DINSTALL_EXTRA=OFF
    cmake --build build -j

Output in `build/vanguard/` (`MODNAME` is `vanguard`):
`cgame.mp.x86_64.so`, `ui.mp.x86_64.so`, `qagame.mp.x86_64.so`,
`tvgame.mp.x86_64.so`.

- **All modules are native shared libraries** (`.so` / `.dll`).
  ETLegacy only loads mods natively; its QVM load path is compiled
  out, so there is no QVM build.
- **Other platforms:** Windows x64/x86 (MinGW cross), Linux
  i386/aarch64/armv7 (multilib / cross toolchains) and macOS
  (universal, on a Mac); see BUILDING.md and
  [Supported platforms](#supported-platforms) below.
- **Client `.pk3`:** build the other platforms first, then configure
  the Linux build with `-DBUILD_MOD_PK3=ON` →
  `build/vanguard/vanguard_<version>.pk3` (cgame + ui of every
  platform found in one pak; ETLegacy will not download loose
  `.so`/`.dll` files to clients).
- **Logos:** the menu logos are generated from
  `assets-source/branding/logo_master.png` by
  `scripts/branding/make-logos.py` (see BUILDING.md, "UI logo assets").
- **FastDL:** publishing a release uploads its mod pk3 to
  `https://dl.vanguardmod.com/vanguard/` and refreshes the landing page
  there (kept pk3s with size and SHA-256, server settings, EN + DE;
  built by `scripts/ci/fastdl-index.py` with the emblem
  `assets-source/branding/emblem-128.png`); see
  [`docs/FASTDL.md`](docs/FASTDL.md).
- **Anti-cheat:** there is one build; it always links the no-op
  extension-hook provider, so the public mod carries no closed add-on code.
  An optional, private add-on supplies its own provider out of tree
  (`cmake -DVG_EXTENSION_DIR=...`); see
  [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).
- **Releases:** pushing a `v*` tag runs `release.yml` (which builds
  all platforms through the reusable `build-all.yml`, the same build
  every PR runs) and publishes the two zips above
  ([`docs/RELEASE_PROCESS.md`](docs/RELEASE_PROCESS.md),
  [`docs/CI.md`](docs/CI.md)).

## Supported platforms

Every release (and every PR, as a CI check) is built for all platforms
ET: Legacy ships an engine for:

| Platform | Client (`cgame`/`ui` in the pk3) | Server (`qagame`/`tvgame` in the server ZIP) | Bots (Omni-bot) |
|---|---|---|---|
| Linux x86_64 | yes | yes | yes |
| Linux i386 (32-bit) | yes | yes | yes |
| Linux aarch64 (ARM64) | yes | yes | yes |
| Linux armv7 (32-bit ARM) — best effort, self-compiled engines only | yes | yes | no |
| Windows x64 | yes | yes | yes |
| Windows x86 (32-bit) | yes | yes | yes |
| macOS, universal (Intel + Apple Silicon) | yes | yes | yes |

Not built: Windows ARM64 (no such ET: Legacy engine; Windows-on-ARM runs
the x64 build), Android (not yet), BSDs. Details, file names and the
engine source they are derived from: `docs/BUILDING.md` → "Platform
matrix".

Supported ET: Legacy client versions: **2.83.x to 2.86.2** (same mod
API). 32-bit clients (Windows x86, Linux i386) need v0.19.1 or newer:
v0.19.0's menus overflowed their ui memory pool, and CI now checks the
pool of a 32-bit build too (`tests/uipool/`, `docs/TESTING.md`).

## Testing locally

[`docs/TESTING.md`](docs/TESTING.md) sets up a local `etlded` server
(`scripts/testserver/run.sh`), the client and Omni-bot bots. You need the original ET paks
(`pak0-2.pk3`); they are never committed.

## Project repositories

<!-- Keep this table identical in every public VanguardMod README
     (vanguard, docs, server-tools, media, pterodactyl, org profile);
     only public repositories, the website and the manual. -->

| Repo | What |
|---|---|
| [vanguardmod/vanguard-mod](https://github.com/vanguardmod/vanguard-mod) | The mod (this repository). GPL-3.0-or-later. Releases: <https://github.com/vanguardmod/vanguard-mod/releases> |
| [vanguardmod/vanguard-manual](https://github.com/vanguardmod/vanguard-manual) | The manual, English and German (AsciiDoc → PDF/HTML). Releases: <https://github.com/vanguardmod/vanguard-manual/releases> |
| [vanguardmod/vanguard-tools](https://github.com/vanguardmod/vanguard-tools) | Tools for server operators: the config builder (GUI + CLI for `server.cfg`), the updater `vanguard-update`, the stats-shipper (finished matches to vanguardmod.com) and the configuration of the official servers |
| [vanguardmod/vanguard-egg](https://github.com/vanguardmod/vanguard-egg) | Pterodactyl egg and Docker image (`ghcr.io/vanguardmod/gameserver`) for VanguardMod game servers. MIT |
| [vanguardmod/vanguard-media](https://github.com/vanguardmod/vanguard-media) | Screenshots and GIFs used by the manual, the website and these READMEs, the videos (trailer, gameplay videos and feature clips; player: <https://vanguardmod.github.io/vanguard-media/>), plus the asset guide and check scripts for model, texture and sound makers. All rights reserved (check scripts: MIT) |
| [vanguardmod.com](https://vanguardmod.com) | Website. Downloads, online manual, public server list and the global ban list are being rolled out (the live site still shows "coming soon") |
| [YouTube: @vanguardmod](https://youtube.com/@vanguardmod) | Official YouTube channel (English): trailers, gameplay videos of the game modes and feature clips. The same videos (EN + DE) are on the media repo's player page |

## Contributing

Bug reports, ideas and pull requests are welcome: start with
[`CONTRIBUTING.md`](CONTRIBUTING.md) (Deutsch:
[`CONTRIBUTING.de.md`](CONTRIBUTING.de.md)) — build, tests, code rules
and how to write the changelog entry. What changed:
[`docs/RELEASE_NOTES.md`](docs/RELEASE_NOTES.md) (the changelog; see
[`CHANGELOG.md`](CHANGELOG.md)). **Ban bypasses and
security problems: report them privately** (*Security → Report a
vulnerability*, see
[SECURITY.md](https://github.com/vanguardmod/.github/blob/main/SECURITY.md)),
never in a public issue.

## More documentation in this repo

- [`docs/ADMIN.md`](docs/ADMIN.md) — design of the built-in admin system
  (levels, `!commands`, local bans, storage, security, GUI plan)
- [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) — repositories, build and trust model
- [`docs/CODING_STYLE.md`](docs/CODING_STYLE.md) — conventions for VanguardMod code
- [`docs/CVAR_RULES.md`](docs/CVAR_RULES.md) — the cup client cvar rules (table with reasons, on/off, gotchas)
- [`docs/I18N.md`](docs/I18N.md) — in-game languages (English/German):
  `vg_Tr` server texts, catalogue workflow, CI check
- [`docs/MAIN_MENU.md`](docs/MAIN_MENU.md) — the "server hub" main
  menu: official server list, live data, update badge, news panel
- [`docs/INGAME_MENU.md`](docs/INGAME_MENU.md) — the redesigned in-game
  menus (ESC overview, vote, server info, options, changelog), the
  `vg_menupage` console command
- [`docs/CHAT.md`](docs/CHAT.md) — the in-game chat makeover: looks
  A / B / C / classic, typing view (TAB channel, @name, history),
  placement next to the HUD, `cg_vgChat*` cvars (Options → View → CHAT)
- [`docs/INSTALL_CLIENT.md`](docs/INSTALL_CLIENT.md) — client install
  and the key bindings page (Options → Controls → VANGUARDMOD) with the
  suggested free keys
- [`docs/RELEASE_NOTES.md`](docs/RELEASE_NOTES.md) — per-release notes;
  the in-game CHANGELOG menu shows the same notes, generated into
  `etmain/changelogs/` by `tools/gen_changelogs.py` (see
  [`docs/RELEASE_PROCESS.md`](docs/RELEASE_PROCESS.md) "In-game changelog")
- [`docs/VG_BRANDING.md`](docs/VG_BRANDING.md) — branding rules

## License

GPL-3.0-or-later, like ETLegacy, which VanguardMod is built on. See
[`LICENSE`](LICENSE), [`COPYING.txt`](COPYING.txt) (full GPL-3.0 text),
[`COPYRIGHT`](COPYRIGHT) and [`NOTICE`](NOTICE) (third-party
components with version, upstream link, path and the full text of every
permissive licence compiled into the modules). Both release ZIPs carry
these files. The Omni-bot runtime in the server ZIP is ET: Legacy's
unchanged package; no licence is stated for it (details in `NOTICE`).
Bot waypoints for maps the package lacks (adlernest_hns) are added
from [`assets/omni-bot/`](assets/omni-bot/PROVENANCE.md), with their
source and credits.
Wolfenstein: Enemy Territory game data (`pak0-2.pk3`) is not part of
this project.

Credits for the projects VanguardMod builds on and the ideas that
inspired it: [`ACKNOWLEDGEMENTS.md`](ACKNOWLEDGEMENTS.md). VanguardMod's
own artwork (dog tag models, clip models, poison vignette: wahke) is
listed there and in the in-game credits menu. The third-party trip
mine files (wire and selection icon since v0.15.0, the mine models and
their texture since v0.16.0) are listed in ACKNOWLEDGEMENTS.md and
NOTICE; their source / author is still to be supplied by the owner.
