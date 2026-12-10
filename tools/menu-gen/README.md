# menu-gen: generators of the redesigned in-game menu pages

The in-game menu redesign (stage 1, `docs/INGAME_MENU.md`) converted many
stock ETLegacy windows into pages of the new look. The pages are long and
regular (rows, grids, ghost twins of greyed buttons), so they are written
by these Python scripts instead of by hand. The **generated `.menu` files
are committed** in `etmain/ui` (the game reads them from there); the
scripts are the source.

| Script | Pages |
|---|---|
| `gen_vote.py` | `ingame_vote*.menu` (landing, MISC incl. GAME MODE row, MAPS, PLAYERS, OMNI-BOT, dialogs) |
| `gen_info.py` | `ingame_serverinfo.menu` |
| `gen_changelog.py` | `changelog.menu` |
| `gen_dialogs.py` | `ingame_disconnect.menu`, `ingame_tapout*.menu`, `popup_*favorite.menu`, `quit.menu` |
| `gen_optroot.py` | `options.menu` |
| `gen_options.py` | `options_*.menu` (converted from the stock windows in `orig/`) |
| `common.py` | shared helpers (button, ghost, list box, output folder) |
| `menuparse.py` | parser of the stock option windows (`orig/`, upstream ETLegacy, GPL) |

`orig/` keeps upstream's windows verbatim. Text slips in them are fixed
while parsing, in `ORIG_FIXES` of `menuparse.py` (since the backlog
fixes after v0.20.1: upstream's anisotropic value "High
(SUBWINDOW_OPTION_X1_START)" becomes "High (8)").

## Use

```sh
python3 tools/menu-gen/run_all.py           # write the pages into etmain/ui
python3 tools/menu-gen/run_all.py --check   # compare only (exit 1 on drift)
```

`tests/menugen/run_tests.sh` runs `--check` and
`tests/menugen/test_menu_dialogs.py` (every dialog a page opens is painted
above it: the dialog generators write `alwaysontop`, see
docs/INGAME_MENU.md).

Dialog heights (since v0.19.3): `gen_dialogs.py` stops with an error
when a dialog's text would end less than `VG_DLG_MIN_GAP` (4) units
above its buttons, and `tests/menugen/test_menu_dialogs.py` checks the
same rule for every committed page that uses `VG_DIALOG` (also the
dialogs of `gen_vote.py` and `gen_optroot.py`). A longer text or an
extra line needs a larger `DLG_H`, not a smaller gap: the German EXIT
dialog's second line once touched the NEIN button this way.

**Never hand-edit a generated page**: change the generator, run it and
commit both. Examples: the GUN GAME button of the vote page is one
`MODES` row in `gen_vote.py`; the stage 3 fixes of the MISC page (value
ghosts, `voteInitToggles` in `onOpen`, translated game type list) are in
`gen_vote.py` too.

The look itself (shell, rows, buttons) is not generated: it is the macro
file `etmain/ui/vg_shell.h`. Pages outside this table (main menu, admin
pages, limbo `wm_*.menu`, ...) are written by hand.
