# In-game menus (ESC menu, vote, options)

The menus a player opens with **ESC** while connected, redesigned in the
look of the v0.17.0 server hub (`docs/MAIN_MENU.md`). Stage 1 of the
owner-approved redesign covers:

- the **ESC overview** (`ingame_main`),
- the **vote pages** (landing page, MISC, MAPS, PLAYERS, OMNI-BOT, and
  their dialogs),
- **SERVER INFO**,
- the **OPTIONS** pages (start page, GAME, VIEW, CONTROLS incl.
  VANGUARDMOD keys, SYSTEM, their EXTENDED / ADVANCED pages and dialogs),
- **CHANGELOG** and the small dialogs (disconnect, exit, favourites,
  tap out).

The server browser, scoreboard, limbo menu and the admin menus are not
part of stage 1. The main menu (`main.menu`) is stage 2. Stage 3 covers
the screens drawn by the cgame (scoreboard, debriefing, `+stats` /
`+topshots`, limbo, fireteam / quick chat, Hide 'n Seek) and the admin
pages (`docs/ADMIN.md`, "Admin pages"); see "Stage 3" below.

| Part | Files |
|---|---|
| Shared look (shell, rows, buttons, dialogs) | `etmain/ui/vg_shell.h` |
| Pages | `etmain/ui/ingame_*.menu`, `options*.menu`, `changelog.menu`, `quit.menu`, `popup_*favorite.menu` |
| Live data, drawing (ownerdraws `UI_VG_IG_*` 330-342) | `src/ui/ui_vg_ingame.c` |
| Match time, ping, weapon (cgame -> `ui_vgig_*` cvars) | `src/cgame/cg_vg_ingame.c` |
| Changelog release list (feeder `FEEDER_VG_CHANGELOGFILES` 0x70) | `src/ui/ui_main_changelog.c` |
| Value column of form rows (`vgValueX`) | `src/ui/ui_menuitem.c`, `src/ui/ui_parse.c` |
| German | `assets/locale/de.po`, `assets/locale/upstream_overrides.txt` (`docs/I18N.md`) |
| Look of the cgame screens (palette, card, label, key cap helpers) | `src/cgame/cg_vg_look.c`, `src/cgame/cg_vg_look.h` |
| Scoreboard (also drawn into the debriefing) | `src/cgame/cg_scoreboard.c` |
| Debriefing (intermission) | `src/cgame/cg_debriefing.c` (VanguardMod section at the end) |
| `+stats` / `+topshots` windows | `src/cgame/cg_info.c` (`CG_GameStatsDraw`, `CG_TopShotsDraw`), `src/cgame/cg_window.c` |

## Page model

Every page is **one full-screen menu** with the shell built in
(`VG_SHELL_INGAME`, or `VG_SHELL` which picks the hub shell in the main
menu and the in-game shell in game by `FUI`):

- **top bar**: emblem, VANGUARDMOD and the crumb (`IN GAME // VOTE`),
  the match chip (official-server tag, server, map, mission time,
  players per team) and the player block;
- **left rail**: LIMBO MENU, VOTE (REFEREE / RCON by authLevel), SERVER
  INFO, OPTIONS, ADMIN (players with an admin level, with the `LVL n`
  chip), then FAVORITE, CHANGELOG, DISCONNECT, EXIT - the entries and
  actions of the old window menu. The page's own entry is marked;
- **content** right of the rail, **key hints** bottom right
  (`ESC back`, `<- -> change`, `ENTER select`), the version bottom left.

A dialog (disconnect, exit, warn player, default controls, ...) is a
popup menu over the page; closing it returns to the page. Two rules keep
that true (fix in v0.19.2, when ESC -> EXIT seemed to do nothing):

- the ui paints open menus in the order `ui/menus.txt` loads them, so a
  dialog loaded BEFORE its page (quit.menu, the favourite popups) lay
  invisibly under it. Every dialog therefore carries `alwaysontop`
  (tools/menu-gen); `tests/menugen/test_menu_dialogs.py` fails when a
  page opens a menu that would be painted under it, or one that does not
  exist in the same menu set;
- closing a popup gives the focus back to the page it was opened over
  (`src/ui/ui_menu.c`, `vgPopupOpener`); before, no menu kept the focus
  and the next key event closed the whole ESC menu.

A dialog's text also keeps at least 4 units (`VG_DLG_MIN_GAP`) above
its buttons (fix in v0.19.3: the German EXIT text touched the NEIN
button). `tools/menu-gen/gen_dialogs.py` refuses a too small `DLG_H`,
and `tests/menugen/test_menu_dialogs.py` checks every committed dialog
page.

Long texts are fitted into their boxes (`UI_VgIg_FitMenu`, items whose
name starts with `vg`); the rail shrinks with one common factor so it
keeps one look in German.

## ESC overview

NOW PLAYING card (map picture - own levelshot or the "NO PREVIEW"
placeholder, see MAIN_MENU.md "Map pictures" - server, fun features, players / ping /
mode / mission time, team boxes), YOU (team, class, weapon, admin
level), the NEWS of the main menu (`ui_vghub_news*`), COMMUNITY
(Discord, `https://vanguardmod.com/discord`) and SERVER (address, mod,
game type). The DEVELOPMENT BUILD banner sits under the match chip.

## Vote pages

- **Landing page**: three cards (MISC, MAPS, PLAYERS) with OPEN buttons
  per authLevel / vote flag, CURRENT VOTE, OMNI-BOT for referees. When
  voting is off on the server the "voting is disabled" dialog opens as
  before.
- **MISC**: every vote of the old page as a 4-column grid; votes the
  server switched off are drawn grey (ghost) instead of vanishing. MATCH
  SETTINGS: config PUBLIC, team size, warm-up damage, time limit, game
  type - each row with its own OK (the old page had one shared OK).
  Referees get PAUSE / LOCK TEAMS / LOCK SPECS in addition.
  GAME MODE: one button per game mode (`callvote mode none` / `hns` /
  `gungame` / `zombie` / `trickjump` / `lms` / `duel` (since v0.21.0,
  the second row: TRICKJUMP, LAST MAN STANDING, 1V1 DUEL) / `oitc`
  (since v0.22.0: ONE IN THE CHAMBER, the last cell of the second row) /
  since v0.25.0 `juggernaut` and `freezetag` (JUGGERNAUT and FREEZE
  TAG, the first two cells of a third row; Juggernaut had no button
  before) and `blueprint` (BLUEPRINT, the third cell of the third row,
  since v0.25.0), `docs/GAME_MODES.md`), greyed
  when the server refuses mode votes (`vg_vote_allow_mode 0` or a cup
  server, vote flag `CV_SVF_MODE`). BLUEPRINT is not greyed on a map
  without a Blueprint layout: the server refuses that vote with a reason
  ("admins place them with /vg_bp_place"), which the page cannot know in
  advance. The rows sit at y 367, 389 and 411 (`MODE_Y` + 20 + row * 22
  in `tools/menu-gen/gen_vote.py`); the third row ends at 429, above the
  footer (450). The third row is full since TEAM DEATHMATCH (`tdm`, the 12th button); a
  13th button would need a fourth row, which touches the footer, so the
  layout must change then (smaller rows or a second page). Lua modes
  have no button (voted with `/callvote mode <name>`).
- **MAPS**: maps / campaigns list with a levelshot preview and OK (a map
  without a levelshot of its own shows its command map or the "NO
  PREVIEW" placeholder, see MAIN_MENU.md "Map pictures").
- **PLAYERS**: player list, the selected player, every action of the
  old page (kick, mute, referee, warn, ban, move, shoutcaster, ...).
- **OMNI-BOT**: every bot button of the old page.

Value rows whose vote the server switched off (warm-up damage, time
limit, game type) keep a grey value box with "-" (`VG_VALUEGHOST` in
`vg_shell.h`). Before, a row whose `voteFlag` was off lost its value
field completely, because the menu code does not paint such items at
all - the "Time limit" row looked broken on every server with
`vote_allow_timelimit 0` (the default).

## Options

The start page shows six cards: GAME, VIEW, HUD EDITOR, CONTROLS,
SYSTEM, OPEN HOME. Every option page has tabs for the five parts (HUD
EDITOR starts the editor in game; in the main menu it shows "only
available in-game") and an OPEN HOME button.

The rows are the old windows' rows, converted one by one: **same cvars,
value lists, ranges, actions and tooltips**. Two changes of form:

- a combo box became a value row with `< >` (same list, same action);
- a check box became a YES / NO row.

The old windows hold more rows than fit one screen in the new look, so
long pages are split in two (`<page>_2.menu`, the `1 2` buttons next to
the tabs). The SYSTEM pages keep the old onOpen / onESC scripts
(`systemCvarsGet`, `vidSave`, `systemCvarsReset`, `vidReset`) and APPLY
still asks for a `vid_restart` when needed; switching between SYSTEM
page 1 and 2 keeps the changes not yet applied (`ui_vgopt_keep`).

VIEW -> **CHAT** (`options_customise_chat`, a VanguardMod page written
in the stock window format and converted like the others) holds the
chat makeover's options: look while playing / while typing, time,
class letter, background, lines, fade time, window tab. The chat
itself and the typing view: [`CHAT.md`](CHAT.md).

CONTROLS -> VANGUARDMOD lists VanguardMod's own binds, among them the
Hide 'n Seek **hider cam** (`vg_hidecam`, default key **F5**) and, since
v0.25.0, **Aim Down Sights** (`+vg_ads`, no default key: the right
mouse button is the stock `weapalt`) with the YES / NO row **Aim: Toggle
Instead of Hold** (`cg_vgAdsToggle`). To keep the page on one screen the
notes under the rows were shortened: the line pointing to the manual's
suggested free keys is gone (the manual's chapter Key bindings and
`docs/INSTALL_CLIENT.md` still list them). Since the owner's decision of
2026-12-13 the stock Alt Weapon key (MOUSE2) aims down the sights too on
weapons without an alt function; the YES / NO row **Aim: Also on Alt
Weapon Key** (`cg_vgAdsOnAlt`, default yes) under the toggle row is the
hint that it does and the way back to a fully stock `weapalt`. To keep
the page on one screen the **Hider Cam** line moved from FUN MODE:
ACTIONS to INFO AND CAMERAS, next to the killer and missile cams (same
command, same F5 default). The page is generated: edit
`tools/menu-gen/orig/options_controls_vanguard.menu` and run
`tools/menu-gen/run_all.py`.

The gamma calibration page (`options_system_gamma`) keeps its old look.

## Opening a page from the console

`vg_menupage <menu> [dialog]` closes every menu and shows exactly that
page (optionally with one dialog over it), e.g.
`vg_menupage ingame_vote_map` or `vg_menupage ingame_main ingame_disconnect`.
It is for tests, screenshots and binds; it is not limited to developer
mode (every action inside the page is checked by the server as usual).
In the main menu, closing the console re-opens the main menu, so there
use the page's own button.

## Stage 3: scoreboard, debriefing, stats windows

These screens are drawn by the cgame in C, not by `.menu` files, so
they cannot use `vg_shell.h`. `cg_vg_look.c` holds the same palette and
a few helpers (card with an accent line, small-caps label, text that
shrinks to fit, key cap), so every cgame screen gets the same look.

- **Scoreboard** (TAB): a header card (mission time with the time
  limit, map, config and server name, the game mode line with rounds /
  score when a mode runs, warm-up / "waiting on" / reinforcement timer
  in the team colour), then one card per team (team colour line, player
  count, map bias, win probability or LMS / prestige variants) and a
  footer with the spectators and a legend. Every stock column, icon
  (class and rank by the stock visibility rule, flag, authentication,
  ready / dead / disguised status, medals) and the dog-tag column of the
  fun dog tags stay; the cards grow with the player count. The double-TAB
  switch between XP, SR and prestige views is unchanged.
  **Medals (v0.25.0):** instead of the stock coloured letters (one
  letter per medal level: B E F S L H C) every skill with medals shows
  its medal picture (`gfx/limbo/medals0N`, the one limbo and the
  debriefing use) with the medal count as a small number at its lower
  right corner (`CG_VgLook_Medal`, `cg_vg_look.c`). The icons get their
  room next to the name first, the name shrinks for them but keeps at
  least 55 % of the column; the column widths are unchanged. Same rows
  on the debriefing's SCOREBOARD tab.
- **Debriefing** (intermission): a top bar (AUSWERTUNG / DEBRIEFING with
  panel and map, the winner big in the team colour, mission time and the
  time to the next map, the player with XP and rank), a PANELS rail on
  the left on 16:9 and wider (a tab row under the top bar on narrower
  screens, where the stock 640-unit panels need the full width), the
  panels in the card look, and one bottom row: chat target, chat input,
  QUICK CHAT, READY (red while it can be pressed) and NEXT.
  - SCOREBOARD shows the redesigned team cards.
  - AWARDS shows the roll of honour as cards (flag, award, player,
    value) - all awards at once, no scrolling - next to the campaign
    map, with the mission stats below.
  - STATS and MAP VOTE are the stock panels in the card look.
  - The game mode's map result (`cg_vg_mode.c`) sits in the strip
    between top bar and panels (`CG_VgDebriefing_ModeBarY`).
  - The chat above the bottom row (v0.25.0) shows only as many of
    the newest lines as fit between the panels and the button row: 5 on
    16:9 and wider, 4 on 4:3 and 16:10 (8.5 units per line). Before, up
    to 8 lines grew upwards into the panels and covered the Allies /
    Axis rows of MISSION STATS on the AWARDS tab.
  - New console command `vg_dbpanel <scoreboard|awards|stats|mapvote>`
    switches the panel without the mouse (binds, keyboard, test rigs).
    MAP VOTE only exists on map-voting servers.
- **`+stats` / `+topshots`**: the windows are cards with a red line on
  top. `+topshots` keeps its stock contents and columns.
- **`+stats` (PLAYER STATS), redesigned in v0.25.0**: one font
  (Courier bold) for everything, the player's name in the title band,
  red small-caps section heads with a line under them:
  - WEAPONS: weapon, accuracy, hits / shots, kills, deaths, headshots,
    every number right-aligned under its head ("-" where a value does
    not apply: never fired, no headshot weapon, the syringe's kills);
  - COMBAT: kills, team kills, deaths, self kills, gibs, team gibs,
    assists, **time alive** (the share of the time in a team spent
    alive - the stock "Playtime"), accuracy, headshots, damage given /
    received, team damage given / received, as a two-column label /
    value grid;
  - RANK: rank, XP, skill rating and prestige (when the server uses
    them), dog tags collected / denied (fun dog tags);
  - SKILLS: skill icon and name, the level stars, XP / next level
    (prestige: gained (total / next)) and the medal icon with the count.
  The labels shrink to their column instead of shifting it, so English
  and German line up the same. Numbers come from `gameStats_t`'s `vg*`
  fields (`cg_local.h`), filled by `CG_parseWeaponStatsGS_cmd` next to
  the stock strings (the shoutcaster overlay still reads those).

## Limits

- Ownerdraw ids 330-349 and feeders 0x70-0x77 belong to these menus
  (350-369 / 0x78+ to the main menu work).
- `MAX_MENUITEMS` is 256 per menu (the MISC vote page needs more than
  128); a menu with more items prints a warning and ignores the rest.

## Stage 3: limbo, fireteam, quick chat

**Limbo** (`src/cgame/cg_limbopanel.c`, mockups `limbo.png` /
`limbo-de.png`). The panel now fills the whole screen width, so it is no
longer a centred 640-unit block.
- Top bar: LIMBO, server name, mission time, reinforcements, and the
  player (name, team and class).
- Left: the filter column and the command map. The map stays
  `CC_2D_W` x `CC_2D_H` because its icons are scaled for that size; only
  its position moved. Under the map are the objectives with the
  objective camera.
- Right: TEAM, CLASS and WEAPON cards, a stats strip (shots, hits,
  accuracy), the player block (head, name, skills, medals, prestige),
  then AUTO SPAWNPOINT, OK and CANCEL.

What `CG_VgLimbo_Layout` changed and what still works the same:
- `CG_VgLimbo_Layout` places every button. The map and camera are no
  longer at fixed spots, so `cg_view.c` and `cg_commandmap.c` ask where
  they are: the camera via `CG_LimboPanel_VgCamRect`, the map via
  `CG_LimboPanel_VgMapOrigin` (used for spawnpoint clicks).
- Every key and rule works as before: 1/2/3 pick a team; S/M/E/F/C
  pick a class (the cards show these letters); TAB switches the weapon
  slot; SPACE opens the weapon list and 1-9 pick from it; ENTER, Y and Z
  confirm. Team and class limits, weapon limits, skills, medals,
  prestige and the trip-mine tag are kept.
- The card of the selected weapon slot is the weapon list. Clicking the
  other card switches the slot. The list opens upwards, one row per
  weapon.

**Quick chat / quick menus** (`etmain/ui/wm_*quickmessage*.menu`,
`wm_class*.menu`, `wm_team*.menu`, mockup `quickchat.png`):
- Each menu is a dark card with a red top line, and it grows with its
  entries.
- Items whose name starts with `vgqm` get a key cap.
  `Item_Text_Paint` in `src/ui/ui_menuitem.c` draws it and strips the
  "1. " prefix from the text. The upstream texts and translations stay
  unchanged.

**Fireteam menu** (`mp_fireteammsg`, `src/cgame/cg_fireteams.c`, mockup
`fireteam.png`): the same card look, drawn by the cgame. Lists, keys and
actions are unchanged.
