# Main menu ("server hub")

The main menu a player sees when the game is not connected. Since
v0.17.0 it is a **server hub**: the usual buttons on the
left, three **QUICK JOIN** cards for the official servers in the middle,
the newest **NEWS** from the changelog under them, and **COMMUNITY**
(Discord) and **STATUS** boxes on the right. An **UPDATE AVAILABLE**
badge in the top bar appears when an official server runs a newer
release than the player.

![Main menu, English](https://raw.githubusercontent.com/vanguardmod/vanguard-media/main/menus/menus-main.png)

| Part | Files |
|---|---|
| Layout, buttons, texts | `etmain/ui/main.menu` |
| Official servers (the cards) | `etmain/ui/vg_official_servers.txt` |
| Live data, badge, news, drawing | `src/ui/ui_vg_hub.c` (engine side), `src/ui/ui_vg_hub_core.c` (SDK-free logic) |
| News text | `docs/RELEASE_NOTES.md` -> `tools/gen_changelogs.py` -> `etmain/changelogs/news.txt` |
| Textures | `assets-source/hub/gen_hub_textures.py` -> `etmain/ui/assets/vanguardmod/hub_*.tga` |
| German | `assets/locale/de.po` (catalogue workflow in `docs/I18N.md`) |
| Pages behind the rail (browser, HOST, ...) | see "Hub pages" below |
| Tests | `tests/hub/run_tests.sh` (CI, job `build-linux`) |

## Layout

The menu uses the virtual 640x480 screen of every ET menu, widened to
`__WINDOW_WIDTH` (640 at 4:3, 853 at 16:9, more at 21:9). The rail and
the side column grow a little with the width, the centre column takes
the rest, so 4:3 and widescreen both fill the screen.

Texts that would not fit their box (German is longer than English, a
server title can be long) are shrunk by `UI_VgHub_FitTexts`, down to 60 %
of the size the menu gives them; the rail buttons shrink together so
they keep one look. Nothing is cut in the shipped languages at 4:3.

Every button keeps the action it had in the old main menu (PLAY opens
the server browser, HOST the host-game menu, ... EXIT the quit
question; the underlined letters are still the keyboard shortcuts, `c`
still opens the quick-connect box).

## QUICK JOIN cards

Each card shows the server's map picture (see [Map pictures](#map-pictures):
the map's own levelshot, else the "NO PREVIEW" placeholder; a striped
pattern while the server is offline or not yet answered), the map, the title and a one-line
description from the list file, PLAYERS x/y with a fill bar, PING and
MODE (OBJ, SW, CAMP, LMS, VOTE), and a **JOIN** button. JOIN is active
only while the server answers; it connects to the configured address.
Keys **1**, **2** and **3** join the cards from the keyboard (an
offline card ignores its key).

States of a card:

| State | Shown when |
|---|---|
| live data, JOIN active | the server answered the last query |
| `...` | the first query of this menu visit is running |
| OFFLINE (JOIN grey) | no answer within 4 s, or the name does not resolve |
| COMING SOON (JOIN grey) | no address in the list, or `soon 1` and no answer |

### The list file

`etmain/ui/vg_official_servers.txt` ships in the mod pk3. One
`server { }` block per card, left to right, at most three:

```
server {
	tag      "FUN"
	color    0.718 0.475 0.122
	address  "fun.vanguardmod.com:27961"
	title    "VanguardMod | FUN"
	desc     _("double jump · knives · dog tags")
	soon     0
}
```

`desc` is wrapped in `_( )` so the German text comes from `de.po`; run
`python3 tools/vg_i18n_extract.py` after changing it. The address may
be a DNS name, an IPv4 address or an IPv6 address in brackets. Only
letters, digits and `. : - _ [ ]` are accepted (the address goes into a
console command). The ports of CUP (27960) and INSANITY (27962) are
provisional until those servers run.

## How the live data is fetched

No new network code: the hub uses the engine's own machinery, the same
the server browser uses.

1. **Every 30 s while the main menu is open** (and at once when it
   opens, unless the last query is younger than 5 s) each configured
   server gets one `ping -4 <address>` (`EXEC_NOW`). That command
   resolves the name - the only DNS lookup per server and refresh -
   and puts a getinfo request into the engine's ping queue. A
   before/after look at the queue's 16 slots finds our slot and the
   numeric address (`vg_HubPingSlotChanged`).
2. A **getstatus** request to that numeric address
   (`trap_LAN_ServerStatus`) brings the serverinfo and the player
   list: map, `sv_maxclients`, `g_gametype`, `mod_version`,
   `vg_latest`, players (bots count, like in the browser).
3. The ping queue's answer gives the exact ping; without it the
   getstatus round trip is used.
4. A name that **does not resolve** makes the card OFFLINE (or COMING
   SOON) and is not looked up again for 120 s. A lookup that takes
   longer than 250 ms is logged ("main menu: ... did not resolve (N
   ms)"; with `developer 1` every lookup is logged).
5. Before each refresh all status slots are reset
   (`trap_LAN_ServerStatus(NULL, NULL, 0)`), otherwise the engine would
   return the cached first answer forever.

**Why `-4`:** ETLegacy game servers - and VanguardMod servers before
v0.23.0 - accept IPv4 clients only (the `ip` userinfo check in
`g_client.c` was IPv4 only and dropped an IPv6 client with "Malformed
IP in userinfo"). Without `-4`, a name with an AAAA record - and
`localhost` - resolved to IPv6, the card looked fine and JOIN was
dropped at once. `connect` uses `-4` as well. VanguardMod v0.23.0
servers accept IPv6 clients, but the hub keeps `-4`: IPv4 works on
every server, old and new, and the hub cannot see a server's version
before it connects. An address written as `[...]` is used as given.

**DNS cost:** the lookup is synchronous (the engine has no
asynchronous resolver), so it runs at most once per server and 30 s,
and a name that failed waits 120 s. On the test rig a name that does not
exist failed in 0-1 ms (the system resolver answers NXDOMAIN at once;
a cold lookup through the network took 30-50 ms). Only a DNS server
that does not answer at all can hold one frame for the resolver
timeout - the same happens with the server browser and `connect`.

### STATUS box

- `N/3 official servers`: cards whose server answered / configured cards.
- `N players online`: the players of all answering official servers.
- `master: online/offline`: every 5 minutes the hub asks the master
  servers (`globalservers`, like the browser); a master that answers
  within 4 s means online.

## UPDATE AVAILABLE badge

Shown in the top bar when an official server reports a newer release
than the player's own (`ETLEGACY_VERSION` of the ui module, e.g.
v0.16.0): "UPDATE AVAILABLE: v0.17.0 · you have v0.16.0".

Where the newer version comes from - the simplest source that needs no
new service: the official servers' own serverinfo. Each server is
asked anyway for its card; it reports

- `vg_latest`, if the server sets it (`sets vg_latest v0.17.0` in the
  server config, optional: lets the admins announce a release before
  the server itself runs it), otherwise
- `mod_version`, the release the server runs.

Only servers that run VanguardMod count: the getstatus answer must
carry `vg_fun` (a serverinfo key only VanguardMod's qagame
registers, `vg_HubIsVanguardStatus`; until v0.24.1 the dev-mode key
`vanguard_dev` counted too, it is gone since v0.25.0). Every ETLegacy-based mod
sets `mod_version`, and the legacy mod reports its own release
(v2.82.1); an official-list address that answers with another mod (a
test list, DNS still pointing at an old box) showed "UPDATE AVAILABLE:
v2.82.1" in v0.18.0. Such a server still gets its card (map,
players, ping); only its version is ignored.

The newest of these over all answering servers is compared release
number by release number (`vg_HubIsNewer`: "v0.16.0-4-gabc" counts as
v0.16.0, suffixes are ignored). No answer, no parsable version or no
newer one: no badge. Nothing else is downloaded and no web request is
made.

## NEWS panel

The two newest entries of `etmain/changelogs/news.txt` in the menu
language (German if `cl_lang` starts with `de`, else English; English
if no German entry exists). The LATCHED `cl_lang` is read, as the
translations do: after a language switch at runtime (OPTIONS, or
`/cl_lang de` + `vid_restart`) the plain value stays the old language
until the next start, which gave a German menu with English news
in v0.18.0. The file is generated with the in-game
changelogs (`tools/gen_changelogs.py`, see `docs/RELEASE_PROCESS.md`
"In-game changelog"); no menu or code change per release. An entry
comes from `<!-- news: Title | Text -->` / `<!-- news-de: ... -->` lines
in the release section, otherwise from the section's headings and the
German summary. The file is UTF-8: German entries keep ä ö ü ß (the
panel renders them like the menu's own "ÄNDERUNGEN"); v0.17.0 still
shipped them as "ae" / "oe" / "ue".

## COMMUNITY box

The Discord logo, "Join our Discord" and `vanguardmod.com/discord`; the
whole box is a button that opens https://vanguardmod.com/discord (the
central Discord link; the invite itself lives only on the website).

## Hub pages

Since the menu redesign (stage 2) every page that the rail opens uses the
hub's frame: top bar with logo, crumb (`SERVER HUB // PLAY`) and the
player box; the rail on the left with the current page lit; a kicker and
title over the content; the version and the key hints (`ESC back`,
`ENTER select`) at the bottom. Popups over a page use one modal look
(dark box, title bar with a red line, outlined buttons, the main action
red).

| Part | Files |
|---|---|
| Frame and widgets (rail, top bar, header, buttons, form rows, modal) | `etmain/ui/vg_hubpage.h` (`VGHP_*` macros; `main.menu` includes it too) |
| Text fitting, key hints | `src/ui/ui_vg_hubpage.c` (ownerdraw `UI_VG_HP_KEYS` 350) |
| Server browser | `etmain/ui/playonline*.menu`, `src/ui/ui_vg_browser.c`, `src/ui/ui_vg_browser_core.c` (ownerdraws 351-353) |
| HOST, REPLAYS, MODS, PROFILE, CREDITS | `etmain/ui/hostgame.menu`, `viewreplay.menu`, `mods.menu`, `profile*.menu`, `credits_vanguardmod.menu`, `src/ui/ui_vg_pages.c` (ownerdraws 360-369) |
| Connect / download screen | `src/ui/ui_vg_connect.c` (called from `ui_loadpanel.c`) |
| Map loading screen | `src/cgame/cg_vg_loading.c` (called from `cg_loadpanel.c`) |

Notes:

- **Keys.** The underlined letter of a label (`^_` in the text) is a
  shortcut: the menu code binds it to the item's action when the menu
  opens (`Menus_Activate`). Nothing else is needed, and an `execKey`
  for the same letter is overwritten. When two items of one page
  underline the same letter, the later item in the file wins (on the
  server browser R = REFRESH LIST and D = DELETE FAVS, not the rail's
  REPLAYS and CREDITS). German labels have no underlines, so there the
  letters do nothing.
- **German texts are longer.** The left-aligned texts shrink with the
  main menu's fit pass (`UI_VgHub_FitTexts`), and centred buttons with
  `UI_VgHubPage_FitCentered`. The fit pass lowers the scale, clears the
  cached text width so the label is centred again, and moves the
  baseline so the label stays vertically centred.
- **Menu precompiler pitfalls**, found while building the frame:
  - A `/* */` comment inside a multi-line `#define` body breaks the
    macro ("can't evaluate HT"). Keep comments outside the macros.
  - `##` can only paste a string to a string, so a `VGHP_BTN` name
    must be quoted (`VGHP_BTN("join", ...)`).
  - Long nested `$evalfloat` sums run out of value space, so the
    browser's chip positions are written out.
  - `showCvar { "" }` never matches, because the parser drops the
    empty string. The search placeholder is an ownerdraw for that
    reason.
  - A multi item without `text` paints its value at the screen's 0,0,
    so the form rows give it `text ""`.
- **HOST** (`hostgame.menu`):
  - Left: the settings (server name, game type, max players,
    auto-configure, dedicated, password) and the features (friendly
    fire, anti-lag, max lives, weapon restrictions, balanced teams).
    Max lives is hidden in Last Man Standing.
  - Middle: the map list, or the campaign list in campaign game types.
  - Right: the map preview (ownerdraw 360) and the game-type
    description.
  - ADVANCED opens the advanced settings. When "Dedicated Server" is
    on, START SERVER asks for confirmation first.
- **REPLAYS** (`viewreplay.menu`):
  - The list has FILE and MAP columns. The map is read from the file
    name, and folders are green.
  - Pure Server and Sorting chips sit at the top right.
  - The detail panel (ownerdraw 361) shows the map picture (see
    [Map pictures](#map-pictures); "map not installed" for a replay of
    a map this client lacks), date and
    time, map, file name and size.
  - DELETE asks for confirmation; VIEW plays the replay.
- **MODS** (`mods.menu`):
  - The installed mods with MOD and FOLDER columns.
  - The side panel (ownerdraw 362) shows the name and folder.
  - LOAD MOD, ENTER or a double click starts the mod.
- **PROFILE** (`profile.menu`):
  - The default profile is marked DEFAULT; the active one is white.
  - CREATE, DELETE, RENAME and SET AS DEFAULT are on the right.
    SELECT PROFILE loads the selected profile.
  - CREATE PROFILE, also shown as a popup on the first start, asks for
    alias, language, quality, resolution, display mode, mouse
    sensitivity, invert mouse and handedness.
- **CREDITS** (`credits_vanguardmod.menu`):
  - An emblem panel, then Lead developer, Community, Project (website,
    GitHub, Discord via vanguardmod.com/discord), Built on, Artwork and
    Upstream.
  - UPSTREAM CREDITS opens the ETLegacy credits; GITHUB opens the
    repository.
- **Connect screen** (`ui_vg_connect.c`) replaces upstream's campaign
  panel while connecting:
  - It shows the address and the server name, plus the map, game type
    and players. These come from the official card or the browser
    lists; for an unknown address the title is the bare address.
  - A download box: file, size, rate, time left and percent. The
    engine does not say how many files are queued, so there is no
    "file n of m".
  - The four connection steps: green done, red running, a ring for
    pending.
  - The newest news entry, the Discord link and an ESC hint.
  - Engine messages (refused, full, banned) appear in red under the
    steps. As the background of a popup (password, redirect) it shows
    no status.
- **Loading screen** (`cg_vg_loading.c`):
  - The map's levelshot full screen under a gradient (else its command
    map `levelshots/<map>_cc`, else the placeholder art without label,
    same order as [Map pictures](#map-pictures)).
  - The game type, plus "campaign · map n of m" in a campaign; the map
    name and the briefing. The briefing comes from the map's .arena
    file, so it stays English in German.
  - A SERVER box: host, address, VanguardMod version, fun mode, engine
    version, MOTD and rule icons.
  - A progress bar with percent and the asset being loaded. On a map's
    first load the bar moves without a percent, because the engine has
    no size estimate yet.

## Server browser

PLAY opens the server browser (`playonline.menu`). It is built after the
approved mockup: INTERNET / FAVORITES / LOCAL tabs, a search field and
filter chips, the list, a detail panel on the right and the action
buttons at the bottom.

**Every mod is listed (owner rule).** The browser never hides another
mod. The list shows the servers of every mod (legacy, etmain, nitmod,
jaymod, silent, noquarter, etjump, ...) in a **MOD** column, and the mod
chip defaults to **All**; "VanguardMod" is just one more choice.
VanguardMod servers are only *highlighted*:

- a gold **VG** badge, with the MOD text in gold;
- the official servers (`vg_official_servers.txt`) carry their tag
  colour and an **OFFICIAL** badge;
- **OFFICIAL FIRST** (on by default, `ui_vgBrowserOfficialFirst`)
  sorts them to the top in every sort order.

Official servers are recognised by the numeric addresses the hub
resolved, so the browser does no DNS lookup and does not guess from
host names.

Upstream's default "With humans..." filter (`ui_browserShowHumans 1`)
dropped every server that is not ETLegacy's `legacy` mod. That alone hid
almost every other mod. The default is now "Humans: any" (0). A
one-time migration (`ui_vgBrowserAllMods`) resets an archived
`ui_browserShowHumans 1` and a mod filter other than All once. The
humans filter, when chosen, uses a server's player count when the
server cannot report humans, instead of hiding it.

Kept from upstream: favourites (star column, ADD/REMOVE FAVORITE,
DELETE FAVS), LOCAL scan, CONNECT TO IP, SERVER INFO (all status lines
and players, REFRESH), REFRESH LIST, sorting by every column (MOD too),
the message of the day, the filtered/total count, every filter. The chip
row holds name search, game type, mod and humans; **FILTERS ...** opens
a popup with the source, the name filter mode (include/exclude), empty
or full, password, friendly fire, max lives, weapon restrictions,
anti-lag and team balance. The platform (OSS) compatibility filter of
upstream stays: it hides servers whose mod has no build for the
player's platform.

**Rows** (`UI_VgBrowser_PaintRow`, through the new listbox hook
`DC->listBoxRowPaint`): star, name with badges, mod, map, players
(`humans(+bots)/max`, private slots `+N`, a fill bar), game type, ping
bars and ms. **Detail panel** (ownerdraw 351): map picture (see
[Map pictures](#map-pictures) - a custom map the client does not have
shows the placeholder with "NO PREVIEW / map not installed - downloads on
join"), badge, name,
address and mod, players, ping, type, the player list from the server's
status answer (requested when a row is selected), and the settings
icons.

### Why -4 (IPv6)

An ETLegacy game server (and a VanguardMod server before v0.23.0) drops
a client that connects over IPv6 ("Malformed IP in userinfo":
`GetParsedIP` in `g_client.c` read IPv4 only). The main menu already
joins with `connect -4`. The browser does the same, because the list
mixes servers of every mod and version:

- JOIN on an IPv6 entry of a server that also answered over IPv4 (same
  host name and port) uses the IPv4 entry, and prints a note.
- CONNECT TO IP connects host names and IPv4 addresses with `-4`. The
  typed text must pass the hub's address check: the old menu put the raw
  text into `connect %s`, so a `;` started a second console command.
- A server that is reachable over IPv6 only is joined as listed. Since
  v0.23.0 a VanguardMod server accepts such a client (IPv6-aware
  `GetParsedIP`, `src/game/g_vg_ipaddr.c`); other mods may still drop
  it.

## Map pictures

Every VanguardMod screen that shows a map picture uses ONE resolver,
`UI_VgHub_MapShot` / `UI_VgHub_DrawMapShot` in `src/ui/ui_vg_hub.c`:
server browser detail panel, QUICK JOIN cards, connect screen backdrop,
ESC overview NOW PLAYING card, vote MAPS preview, HOST preview and
REPLAYS detail. The loading screen (cgame, `cg_vg_loading.c`) cannot
call ui code and repeats the same order.

**Lookup order** (only pictures the map brings along in its own pk3;
nothing third-party is bundled):

1. `levelshots/<map>` - the levelshot (`.png`, `.tga`, `.jpg`, `.jpeg`,
   the renderer's loaders; or a shader of that name for an installed
   map). The `.arena` files have no levelshot key, so the bsp name is
   the only key, like in the stock ui and the loading screen.
2. `levelshots/<map>_cc` - the command map. Many custom maps ship only
   this one (the in-game command map needs it).
3. VanguardMod's placeholder `ui/assets/vanguardmod/hub_noshot.tga`:
   own art (dark hub backdrop, contour lines, grid, the shield shape of
   the emblem, **no text**), drawn by `assets-source/hub/gen_hub_textures.py`.
   The ui paints a translated label over it:
   - map not installed: **NO PREVIEW** + "map not installed - downloads
     on join" (servers) or "map not installed" (replays);
   - map installed but without picture (or no / unsafe name): **NO
     PREVIEW** only.

The "map: <name>" caption stays on every picture. Pictures are square
(like stock levelshots) and cropped to the box, never stretched.

**Safety:** a map name comes from any server on the master list, so only
plain names reach the filesystem (`vg_HubMapNameOk`: 1-63 characters
`A-Z a-z 0-9 _ - .`, no leading dot, no `..`; tested in `tests/hub`).
Anything else gets the placeholder.

**Cache and downloads:** a found picture is cached for the ui's life (a
`vid_restart` restarts the ui and clears it). A miss never survives a
filesystem restart: ETLegacy restarts filesystem, renderer and ui when a
download completes and on every disconnect; on top of that a miss is
looked up again every 10 s. Before anything is registered the resolver
checks that the image file exists: the renderer remembers a failed
register as a "default shader" and would keep answering "none" for that
name. For the same reason the stock server list code (`ui_main.c`, first
listed server) now registers a levelshot only for an installed map.

**Downloaded maps: preview read from the downloaded pk3.** A map
downloaded while joining lands in `<homepath>/etmain/dlcache/<pack>.pk3`.
With ETLegacy's pak isolation a dlcache pk3 is in the search path only
while a server references it, so in the menu the map is "not installed"
and `levelshots/<map>` cannot be loaded - after the disconnect and after a
restart. The engine still lets the ui *read* that pk3 as a plain file
(loose reads are only restricted while connected to a pure server), so
for a map that is not installed the resolver:

1. looks for an earlier result in `<homepath>/vanguard/vgcache/levelshots/`
   (one silent directory listing);
2. else lists `dlcache/*.pk3` and takes `<map>.pk3`, then up to 4 packs
   whose name starts with the map name;
3. reads the zip directory from the end of the pk3
   (`src/ui/ui_vg_zipshot.c`), finds `levelshots/<map>.<jpg|jpeg|tga|png>`
   or `levelshots/<map>_cc.*` (case ignored), inflates it with the engine
   tree's `src/qcommon/puff.c` (linked into the ui module like the
   renderer modules do), checks size, CRC-32 and the image magic;
4. writes it once as `vgcache/levelshots/<map lower case>[_cc].<ext>` and
   registers that exact name.

The pk3 is untrusted (any server can send it): directory at most 1 MB,
entry data at most 4 MB packed and unpacked, encrypted / zip64 /
split archives refused, local header must match the directory, only the
fixed picture names are compared - a name from the zip is never used as
a path, and the output name is built from the checked map name and one
of four image extensions (never `.pk3` or a library). Tests:
`tests/hub/test_vg_zipshot.c` (every truncation, size and zip64 markers,
encrypted entries, bad CRC, local header mismatch, `../` and absolute
names, 4000 random corruptions; run under ASan + UBSan when available).

The ui has no seek call, so reaching the end of the pk3 means reading
through it: about 20 ms for an 8.6 MB map pk3 on the rig, once per map
(afterwards the vgcache file is used, also after a restart). A pack whose
name does not start with the map name is not searched. The cached
picture is not refreshed if a pack of the same name changes; deleting
`vanguard/vgcache/` rebuilds it.

## Testing

- `tests/hub/run_tests.sh`: the SDK-free logic (versions, getstatus
  parsing, address check, news lines, ping queue slots), the textures
  against their generator, and that the shipped list parses.
- Rig (2026-12-06): two local servers with bots as fake official
  servers through a test list (hostname `localhost`, a numeric address
  and a name that cannot resolve); checked live data, OFFLINE and
  COMING SOON cards, the badge with `sets vg_latest`, the master line,
  hover (mouse), JOIN with ENTER on the hovered button and with keys
  1-3 (mouse clicks are not used on the rig), English and German at
  16:9 and 4:3, no missing shaders in the client log.
- `tests/hub/run_tests.sh` also runs `tests/hub/test_vg_browser.c`. It
  covers the browser core: the MOD column name, ping bars, IPv6 and
  ports, the CONNECT TO IP line (`-4`, `;` rejected) and player names.
- Rig, menu redesign stage 2 (2026-12-07): the browser against the live
  master. Every server of every mod was listed, about 250 of 400; the
  rest were filtered by the platform filter or had not answered yet.
  Checked: sorting, the detail panel with player list, CONNECT TO IP,
  SERVER INFO and FILTERS. Menus were opened with the label letters
  and with `show_menu` from the console (no clicks). Checked in English
  and German, and the client log has no parse errors.
