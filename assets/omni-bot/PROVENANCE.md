# Omni-Bot navigation overlay: provenance

This directory holds Omni-Bot navigation files (waypoints `.way`, map
scripts `.gm`, goal files `_goals.gm`) for maps that the ET: Legacy
Omni-Bot package does not cover. The package itself
(`omnibot-linux-latest.tar.gz`, see `NOTICE`) is shipped unchanged; the
files in `nav/` are copied **on top of** its `omni-bot/et/nav/` when the
server ZIP is built, so for a map that both carry, ours win.

Where they are copied:

| Path | Who copies |
|---|---|
| `vanguard/omni-bot/et/nav/` in the server ZIP | `scripts/ci/stage-omnibot.sh`, called by `.github/workflows/build-all.yml` (step "Assemble server ZIP") and by `scripts/ci/package-dev-local.sh` (local dev releases) |
| `build/vanguard/omni-bot/et/nav/` (local dev build) | `scripts/bootstrap.sh`, `deploy_omnibot_runtime` |
| `<moddir>/vanguard/omni-bot/et/nav/` (CMake install / CPack) | `cmake/ETLInstallOmniBot.cmake` |

`stage-omnibot.sh` checks the staged overlay against `nav.sha256` before
anything is zipped, and `build-all.yml` and `package-dev-local.sh` run
`scripts/ci/verify-omnibot-nav.sh` on the finished server ZIP: every file listed in `nav.sha256` must be in the ZIP,
byte-identical. `tests/omnibot_nav/run_tests.sh` (CI) checks the
checksums and scans the `.gm` scripts (see "Review" below).

**Adding a map:** put its three files into `nav/` as delivered (any
change gets a "Changes" entry with the original sha256, like
adlernest_hns below), add their sha256 to `nav.sha256`, add a section
below and a
credit in `ACKNOWLEDGEMENTS.md`. Omni-Bot loads them by map name
(`<mapname>.way`, `<mapname>.gm`, `<mapname>_goals.gm`), so the file
names must match the map's `.bsp` name exactly (case included).

## adlernest_hns

Waypoints for **adlernest_hns**, the Hide & Seek edition of Adlernest.

- **Files** as delivered (CRLF line endings of the `.gm` files kept,
  see `.gitattributes`):

  | File | Size | sha256 as delivered |
  |---|---|---|
  | `adlernest_hns.gm` | 11183 | `7974792d4928e9c777fb505b13a1570e98b3db8eb9a12243337869ec815565c7` |
  | `adlernest_hns_goals.gm` | 33681 | `b0519a6b9d1989b01ce35381ba6dac136aa34b1a142b4822569b4a57719be6a7` |
  | `adlernest_hns.way` | 81814 | `91bdc729cc1a59a8349d5d586b08ec41cb4c48604986e382a884b833916e68f8` |

  `adlernest_hns_goals.gm` and `adlernest_hns.way` are shipped
  unchanged. `adlernest_hns.gm` is shipped with one fix (next point):
  11345 bytes, sha256
  `81f140c8fa10f3b3fae1f32bbfc67f4d230f71cb916b6888458f55448852ecde`
  (the value in `nav.sha256`).
- **Changes (VanguardMod):** in `adlernest_hns.gm`, `OnMapLoad`, the call
  `ETUtil.LimitToClass( "PLANT_Allied_CP", ... )` (line 232 of the
  delivery) became `Util.LimitToClass( ... )`, with a two-line
  `// VANGUARD:` comment above it. Why: the 2019 script predates
  Omni-Bot 0.93 (the version in the ET: Legacy package), which only has
  `Util.LimitToClass`; the stock `adlernest.gm` uses exactly that. With
  the old name the server log showed `attempt to call non function type`
  at that line and `OnMapLoad` stopped there, so the goal limits, the
  attack/defend goals and all routes below it were never set up; the
  bots still moved, but mostly roamed. Tested on a rig with the v0.17.0
  server ZIP (2026-12-06): with the fix no script error, 68 goals
  loaded, bots fight over the objectives.

- **Source:** supplied by the owner (wahke) on 2026-12-06 as
  `wp.rar` from <https://phirox.cc/wahke/>
  (RAR v4, sha256
  `149dc4d25dc294a13ed6e19d4a39930922158e2c4161067e30ccabc923dae30b`).
  The archive entries are dated 2019-09-10; their CRC32 values in the
  archive match the extracted files (`85F4B4CE`, `352A91B4`, `6D640DAA`).
- **Map** (not in this repo; `adlernest_hns.pk3`, sha256
  `cc894ce7616ea8152c5408a03c10b10d96b446173793c9284617e881607e8a68`,
  is served from FastDL, `dl.vanguardmod.com/etmain/`): original
  **Adlernest** by **Dersaidin** (Andrew Browne); **Hide & Seek
  edition** by **sani** (#h&s.et @ QuakeNet). Both from the READMEs
  inside the pk3.
- **Waypoint author:** unknown. The `.way` file names no author. The
  `adlernest_hns.gm` header is the stock Omni-Bot `adlernest.gm` header
  (jaskot, blindman, .MaNgO, 2009-2010): the map script is an earlier
  revision of that stock script, reused for the HnS edition (same
  goals, routes and triggers; the stock file has since had small
  API updates). The goal file has the same goals in an older format.
  The `.way` is new for the changed map (81814 bytes against the stock
  `adlernest.way`'s 13251).
- **Why the overlay is needed:** the ET: Legacy package carries only a
  different, script-less `adlernest_hns.way` in
  `omni-bot/et/incomplete_navs/no_script/`. Omni-Bot falls back to it
  when `et/nav/` has none: on the rig without the overlay the server
  printed "Loaded Waypoints." but "0 Goals Loaded", and the bots only
  stood around and killed themselves when stuck. With the overlay in
  `et/nav/` Omni-Bot takes ours (68 goals, 8 deferred).
- **Licence:** none stated in the archive or the files. Shipped like the
  Omni-Bot package itself (see `NOTICE`), with the credits above.
- **Review (2026-12-06):** both `.gm` files were read in full before
  they were committed (the fix above is the only change). They contain only normal Omni-Bot map content:
  the `Map` table with goal names, door navigation
  (`Util.WpNameInfo`, `TraceLine`, `Goto`, `PressButton`), trigger
  handlers (`OnTrigger`, `SetAvailableMapGoals`, `Util.MapDebugPrint`),
  goal limits and routes (`Util.Routes`), `OnBotJoin`, and in
  `_goals.gm` one `global _MG` table of goal positions. No file, OS,
  network, `System`/`exec`/`ExecCommand` or other system calls.
  `tests/omnibot_nav/run_tests.sh` repeats that scan on every CI run, so
  a later change to the files cannot slip one in unnoticed.

## teuthonia_final

Waypoints for **teuthonia_final**, which is in the rotation of six
official servers (Zombie, Gun Game, One in the Chamber, Last Man Standing,
Freeze Tag, Juggernaut). Without them the bots stood still there.

- **Files**, shipped unchanged:

  | File | Size | sha256 |
  |---|---|---|
  | `teuthonia_final.gm` | 26501 | `53679bc9ad0107c45091586fc9f2a0cb0d994dd828f8eb8a4900761f002b6d24` |
  | `teuthonia_final_goals.gm` | 130188 | `479952cc7a629c4a62a9ab1484bf3da8fc3f502fb24a6d634427bac3ed256b83` |
  | `teuthonia_final.way` | 57037 | `9d158dad5006d36519ec2104fc2511a502a3e132db0f074d1fe5c1cc2007822c` |

- **Source:** <https://wolffiles.eu>, entry `teuthonia-final-2`,
  downloaded 2026-12-16.
- **Authors** (header of the `.gm`): **Qiki** (initial script and
  waypoints) and **Native12** (script), released 2026-11-19; contact named
  there: fearless-assassins.com.
- **Licence:** none stated. Shipped like the other files here, with the
  credits above.
- **Review (2026-12-16):** the map script was read in full, the goal file
  was scanned (goal positions only). One line uses `bot.ExecCommand( "kill" )`:
  near the end of the map a bot soldier with a mobile MG kills himself to
  respawn. It runs as that bot client, not on the server console;
  `tests/omnibot_nav/run_tests.sh` allows exactly this line.

## 1v1dm

Waypoints for **1v1dm**, a map of the official 1v1 Duel server.

- **Files**, shipped unchanged (no `_goals.gm`: made for Omni-Bot 0.7,
  which kept the goals in the `.way`):

  | File | Size | sha256 |
  |---|---|---|
  | `1v1dm.gm` | 268 | `d1631e489276fac840eeee5eec98e2f880441a34dae34b114ac7eab1818cf0f6` |
  | `1v1dm.way` | 3944 | `a5b85d69f24c7ff3b8d5d49907f5fde73f1174067b3983f506b81229c214a8f4` |

- **Source:** <https://wolffiles.eu>, entry `1v1dm-1`, downloaded
  2026-12-16.
- **Author** (header of the `.gm`): **C3R14L.K1L4**, 2008.
- **Licence:** none stated. Shipped like the other files here.
- **Review (2026-12-16):** the script only sets camp times for two goal
  groups.

Both maps were tested on the live servers (2026-12-16): the bots move and
fight.
