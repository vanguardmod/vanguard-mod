# In-game chat (chat makeover)

VanguardMod draws the in-game chat in three looks of its own and adds a
new typing view. The owner's requirement: **every look is the player's
choice** ("man soll es einstellen können"). The classic ETLegacy lines
stay available as a fourth choice. Mockups: `ingame-mockups` chat-a / -b
/ -c / -type / -hud (1920x1080).

## Looks

| `cg_vgChatStyle` | Look | What it shows |
|---|---|---|
| 0 | Classic | the stock ETLegacy chat lines (flag, team colour bar) |
| 1 | A: Rows | every message its own dark row fading to the right, coloured left bar, channel badge, time (HH:MM), class letter (S M E F C), name in team colour |
| 2 | B: Minimal (default) | text with shadow, thin colour bar, small channel badge; no time, no class letter, no background |
| 3 | C: Window | one chat window with the tabs ALL / TEAM / FIRETEAM / ADMIN (filter by channel); the header shows the real keys of `messagemode` / `messagemode2` |

Channels and their colours: **ALL** grey (the bar in the sender's team
colour), **TEAM** blue, **FIRETEAM** yellow, **ADMIN** purple (VanguardMod
admin announcements and admin chat), **SERVER** red (console `say`, game
messages, HQ voice lines). Admin and server messages are rows of their
own without a player name. A line that mentions you with `@name` (stock
`cg_teamChatMention`) gets a thicker yellow bar. Colour codes in player
names and messages still render; a name without own colours is drawn in
its team colour. Team and fireteam messages show the sender's location
muted in brackets. No emoji and no non-Latin-1 symbols: the ET fonts
carry Latin-1 only, so the arrows of the key hints and the channel pill
are drawn as small shapes.

Newest at the bottom. A line stays `cg_teamChatTime` ms (stock, default
8000) and fades out during the last `cg_vgChatFadeTime` ms; from the
third newest line on, lines are drawn a little lighter (the mockups'
"older lines fade out").

## Typing view

`messagemode` / `messagemode2` / `messagemode3` (default keys T / Y / U)
open the typing view, drawn where the chat is:

- the chat history in the typing look (`cg_vgChatStyleTyping`, default
  C), without fading;
- channel tabs ALL / TEAM / FIRETEAM above the input (FIRETEAM greyed
  when you are in no fireteam);
- the input bar with a coloured channel pill, the text with a blinking
  cursor and the counter `x/142` (142 = the input's real limit, the same
  as the stock field);
- the key hints row below.

| Key | Action |
|---|---|
| TAB | next channel: all -> team -> fireteam (fireteam skipped when you are in none) |
| `@` + part of a name + TAB | completes the player name to `@Name` (TAB again: the next matching player) |
| UP / DOWN | the messages you sent before (16 per session); DOWN past the newest gives your unsent text back |
| PGUP / PGDN | the filter tab of the C window |
| ENTER / ESC | send / cancel (unchanged) |

Console commands, also bindable: `/vg_chatchannel [next|all|team|fireteam]`
(channel of the message being typed, `cg_messageType`) and
`/vg_chattab [next|prev|all|team|fireteam|admin]` (C window filter,
`cg_vgChatTab`).

## Text size

`cg_vgChatFontScale` (0.75 .. 2.0, default **1.25**) sets the size of
the chat text, and everything around it grows with it: row height,
padding, channel badges, class letter, time, the C window's header and
tabs, the typing view (tabs, input bar, counter, key hints) and the
window width. It applies to every look, the classic lines included.
Player feedback on v0.19.x was "can't see the chat, the font is too
small"; v0.19 drew at what is now 1.0: a capital letter 5.6 virtual
units high, measured 12 px at 1080p and 8 px at 720p - no larger than
the stock classic lines, with a thinner font. The new default 1.25
gives 15 px at 1080p (10.5 px at 720p) and still fits the six lines of
look B into a fifth of the screen height.

- It is a **factor on the HUD editor's chat scale** (both multiply), so
  a custom HUD keeps its own proportions; the stock HUD has scale 100 %.
- The chat is measured in the virtual 640x480 screen, so the size
  follows the resolution: 720p, 1080p and 1440p look the same, only
  sharper.
- Bigger text widens the chat by the same factor (the same words per
  line), at most to half the screen width and never narrower than the
  HUD box. In 4:3 the default box already is more than half the screen,
  so it keeps its width and wraps a little more.
- The chat keeps its bottom edge above the bottom-left HUD block and
  its top edge below the popups: a bigger text shows **fewer lines**
  instead of covering anything. The classic lines grow upwards from the
  box's bottom (same number of lines, never above the screen's top).
- While typing, the history keeps room for at least four one-line
  messages of the typing look (fewer when `cg_vgChatLines` is lower),
  over the popup zone if needed; and the key hints wrap into a second
  row when they no longer fit the chat width, instead of being scaled
  back down to the old size.
- Options -> VIEW -> CHAT -> **Text Size** (German: Textgröße) with a
  live preview of two sample lines in the selected look right under the
  slider (drawn by the ui: in game the options window covers the chat).

## Placement

The chat follows the HUD editor's **chat** component: position and
scale (Options -> HUD EDITOR). It is anchored at the box's bottom-left
corner and grows upwards (at least 260 units wide). Two rules keep it
off other HUD parts:

- it **never covers the bottom-left HUD block** (stamina, breath and
  health bars, health / XP / rank text, skills, head, lives, objective
  and weapon icons): when the box reaches into one of those components,
  the chat moves up above it;
- the kill / objective **popups keep their own zone** above: the chat
  stops below the popup boxes and shows fewer lines instead of covering
  them.

The typing view uses the same zone, bottom up: key hints, input bar,
channel tabs, history (at least four one-line rows, see "Text size"). Works at 4:3 and 16:9 (the HUD's own widescreen
placement decides where the box sits).

## Options

Options -> VIEW -> **CHAT** (German: Optionen -> Ansicht -> CHAT):

| Row | cvar | Default |
|---|---|---|
| Chat Style | `cg_vgChatStyle` | 2 (B) |
| Chat Style While Typing | `cg_vgChatStyleTyping` | 3 (C) |
| Text Size | `cg_vgChatFontScale` (0.75..2.0, x the HUD chat scale) | 1.25 |
| Chat Time | `cg_vgChatTimestamps` | 1 |
| Chat Class Letter | `cg_vgChatClass` | 1 |
| Chat Background | `cg_vgChatBackground` | 1 |
| Chat Lines | `cg_vgChatLines` (1..16) | 6 |
| Message Time | `cg_teamChatTime` (stock) | 8000 |
| Chat Fade Time | `cg_vgChatFadeTime` (ms, 0 = none) | 1500 |
| Chat Window Tab | `cg_vgChatTab` (0 all, 1 team, 2 fireteam, 3 admin) | 0 |

All are client cvars with `CVAR_ARCHIVE`. Time, class letter and
background apply to A and C; B is minimal by design. The text size
applies to every look. The page is
generated (`tools/menu-gen/orig/options_customise_chat.menu` +
`gen_options.py`, see `tools/menu-gen/README.md`).

## Unchanged

Team, fireteam and spectator chat, voice chats (`vsay` & co., shown with
their channel), `cg_teamChatsOnly`, `cg_voiceText`, ignore / mute (server
side), the chat log in the console and `cg_logFile`, the debriefing's
chat and the HUD editor's chat element keep working as before. The
stock chat history is still filled, so the classic look and the
debriefing read the same lines as before.

## How it works (developers)

- **cgame** `src/cgame/cg_vg_chat.c`: its own history of whole messages
  with metadata (channel, sender, team, class, location, local time).
  `CG_AddToTeamChat` hands every line to `CG_VgChat_Capture`; the call
  sites in `cg_servercmds.c` (`chat`, `tchat`, voice chats, `gamechat`,
  `vschat`) first describe the line with `CG_VgChat_Hint` (the stock
  history only keeps pre-formatted, pre-wrapped text). `CG_DrawTeamInfo`
  asks `CG_VgChat_DrawHud` first and draws the stock lines only for the
  classic look (`CG_DrawTeamInfoClassic`). `CG_VgChat_DrawTyping` runs
  from `CG_Draw2D` on every path (also with `cg_draw2D 0` and at the
  intermission). Colours and helpers: `cg_vg_look.c`.
- **Text size**: every size of the looks is "units x k"; k is the HUD
  editor's chat scale times `CG_VgChat_FontScale()` (the clamped
  `cg_vgChatFontScale`), set once in `CG_VgChat_GetZone`. The classic
  lines get a scaled copy of the HUD component from
  `CG_VgChat_ClassicComp` (scale x factor, box grown upwards and wider);
  `CG_DrawTeamInfo`, the typing view and `CG_AddToTeamChat` all use it,
  because the stock history is a ring indexed modulo the line count the
  box gives. The options preview is the ui ownerdraw
  `UI_VG_IG_CHATPREVIEW` (`src/ui/ui_vg_chat.c`), which copies the
  cgame's sizes and colours (the two modules cannot share code); the ui
  also registers the cvar with the same default so the slider shows it
  in the main menu.
- **ui** `src/ui/ui_vg_chat.c` + `etmain/ui/ingame_messagemode.menu`:
  messagemode is a ui menu, and only a ui edit field gets typed
  characters, cursor keys, clipboard and overstrike. The menu keeps one
  **invisible** edit field (`vgChatInput`). Two hooks in
  `ui_menuitem.c` (`#ifdef UIDLL`, the file is shared with the cgame)
  publish its cursor and limit in `ui_vgchat_cursor` and handle TAB /
  UP / DOWN / PGUP / PGDN. The cgame reads the text from the edit buffer
  `ui_textfield_temp`. `ui_vgchat_open` (set by the menu's onOpen /
  onClose, checked together with the ui key catcher) tells the cgame
  that the typing view is up. `uiScript vgChat sent` remembers a sent
  line (the menu's onEnter runs before the field sees ENTER).
- **server** `g_vg_admin.c` / `g_vg_admin_cmds.c`: admin announcements
  and admin chat are sent as `chat "<text>" -1 vgadmin`; the extra
  arguments mark the ADMIN channel. `-1` is what every cgame assumed for
  a line without player, and older cgames ignore the rest.

## Limits

- No chat beep: ETLegacy 2.83 has none to keep (no sound is played for
  chat lines, before or after this change).
- `@name` completion works on the colour-free names; a name with blanks
  completes, but TAB again only cycles while the word before the cursor
  is the last completed name.
- With the classic look and a text size above 1.0, the lines reach
  above the chat box the HUD editor shows (the box grows upwards); the
  new looks always used their own zone.
- The history (UP / DOWN) lives in the ui module: it survives map
  changes but not a client restart or `vid_restart`.
