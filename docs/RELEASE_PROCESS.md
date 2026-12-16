# Release process

How to ship a new VanguardMod build that the world can actually run.
For the user-visible changelog, see `docs/RELEASE_NOTES.md`.

## When to bump the version

  - **Patch (`0.1.X`):** any code change that ships to clients —
    qagame logic, cgame rendering, ui layout, included config
    presets. If clients connect to a dev/cup server and need the
    new binaries to behave correctly, that's a patch bump.
  - **Minor (`0.X.0`):** a coherent feature group, an architectural
    refactor with externally visible surface, or anything you would
    write release notes for that goes beyond a single bullet.
  - **Major (`X.0.0`):** never, until the mod hits 1.0. Below 1.0
    we treat the API as fluid and bump minor for breaking changes.

Pure documentation, build-script-only, or test-server-cfg-only
changes don't need a bump — there's nothing for clients to
re-download.

## Why every code change needs a fresh pk3

ETLegacy's pure-server enforcement only validates assets that come
from a hash-checked `.pk3`. Loose `.so`/`.dll` modules in the mod
directory are silently ignored on a pure server. So:

  - Updating `build/vanguard/qagame.mp.x86_64.so` on a Pterodactyl
    host **does nothing** for connected clients — they download the
    pk3 (or already have it cached) and run the cgame inside it.
  - Multi-platform matters: even if you only changed a Linux file, the
    pk3 must contain freshly compiled `cgame`/`ui` for **every**
    platform (Linux x86_64/i386/aarch64/armv7, Windows x64/x86, macOS
    universal — see `docs/BUILDING.md` "Platform matrix"), or players
    on the other platforms load whatever stale binary the previous
    pk3 had. The release workflow builds all of them; a local build
    can only produce the Linux + Windows subset (macOS needs a Mac).
  - Therefore: **every shipped code change requires a full
    multi-platform rebuild + pk3 repack + version bump**.

## Release helper script

Use `scripts/release.sh` to automate the pre-flight portion:

    ./scripts/release.sh v0.X.Y[-rcN]

It validates the working state (correct branch, clean tree, tag
doesn't already exist locally or on `origin`, version format
matches `vMAJOR.MINOR.PATCH[-suffix]`), writes the new version
to `VANGUARD_VERSION`, prompts you to add a section to
`docs/RELEASE_NOTES.md` if missing, then prints the exact `git`
commands to commit, push, tag, and push the tag.

The script does **NOT** auto-execute any git commands — the
actual release decision stays a manual step. It's a pre-flight
checklist that catches the common typos and "wait did I push
main yet" mistakes.

`--dry-run` skips the file modification:

    ./scripts/release.sh --dry-run v0.X.Y

Useful for reviewing what the script would do before running it
for real (or for piping the printed git commands into an
external tool).

## Versioning is auto-derived from git tags

Up to v0.4.3 the version was maintained at six hardcoded spots
(`scripts/bootstrap.sh` ×4, `cmake/CMakeLists.scaffold.txt:4`,
`docs/DEV_MODE.md`, `docs/BUILDING.md`). Each release required
keeping all of them in sync, which was tedious and broke in
predictable ways (a stale doc reference, a manual rebuild that
forgot to set `CI_ETL_TAG`, …).

Since v0.4.4 the version flows from a single source of truth:
**`git describe --tags`**. To cut a release:

```bash
# 0. Publish the matching manual release in vanguardmod/vanguard-manual FIRST
#    (not a draft), built with MOD_SOURCE = "vX.Y.Z <sha of this repo's
#    main>" (see "Bundled manual"), then set its tag in
#    docs/MANUAL_VERSION.
# 1. Push the version-bump commit to main (RELEASE_NOTES section,
#    docs/MANUAL_VERSION, optionally bump VANGUARD_VERSION to match).
#    After writing the RELEASE_NOTES section, regenerate the in-game
#    changelogs and commit them in the same commit (CI fails otherwise,
#    see "In-game changelog" below):
python3 tools/gen_changelogs.py
git add etmain/changelogs/
git push origin main

# 2. Tag the commit and push the tag.
git tag v0.4.4
git push origin v0.4.4
```

The release workflow (`.github/workflows/release.yml`) builds every
platform (via the reusable `.github/workflows/build-all.yml`, the same
build every PR runs), packages, verifies and publishes the GitHub
Release based on the tag name. No further manual edits are required.
See `docs/CI.md` for the workflow walkthrough.

**Release assets.** A release carries `vanguard-<tag>-server.zip`,
`vanguard-<tag>-client.zip`, the main pk3 on its own
(`vanguard_<padded tag>.pk3`, see `scripts/ci/pk3-name.sh`), a
`SHA256SUMS` file and, when bundled, the two manual PDFs. The standalone
pk3 and `SHA256SUMS` are written by the release tooling, never by hand:
`scripts/ci/release-assets.sh generate <dir> <tag>` cuts the pk3 out of
the server ZIP (`vanguard/<pk3>`, the file the game-server egg installs
and FastDL serves) and writes `SHA256SUMS` (`<sha256>  <file>` lines,
plain `sha256sum` output) over that pk3 and every
`vanguard-<tag>-<kind>.zip`, then runs `release-assets.sh check`. The
check **fails the run before the release is created** if the pk3 in the
server ZIP, the pk3 in the client ZIP, the standalone pk3 and
`SHA256SUMS` disagree in any way: a hash mismatch, a missing line, a
line for a file that is not there, a line for anything that is not the
pk3 or a ZIP, a duplicate or malformed line; it also runs
`sha256sum -c --strict SHA256SUMS`, which is what a user runs after
downloading.

- **Why the tooling owns them:** until v0.24.1 `release.yml` published
  only the ZIPs and the PDFs; the standalone pk3 and `SHA256SUMS` were
  attached by hand. When the v0.24.1 ZIPs were re-cut after publishing,
  nothing refreshed those two files, so they described the old build
  until they were fixed by hand. A stale pk3 with the release's name is
  exactly what makes a pure server and a client disagree (endless
  re-download). Now every tool that writes the ZIPs (`release.yml`
  `publish`, `scripts/ci/backfill-macos.sh`) rewrites both files from
  those ZIPs and runs the check before uploading.
- **Manual repository not readable (private):** the job's token then
  cannot see the manual release. On a self-hosted runner
  `scripts/ci/fetch-manual.sh` takes the files from
  `$HOME/vanguardmod-manual/<manual tag>/` instead (both PDFs and
  `-reference.json`), with the same checks.
- **No manual PDFs in `SHA256SUMS`:** they are byte-for-byte copies of
  the vanguard-manual release's assets (packaging checks that; that
  release is their source of truth) and also sit inside the server ZIP,
  whose checksum is listed. A backfill never touches them, so listing
  them would force it to download about 120 MB of PDFs (or copy old,
  unchecked lines) only to write the same lines again. It is also the
  set of the hand-made v0.24.1 file (pk3, client ZIP, server ZIP), so
  nothing that already reads it changes. GitHub shows a SHA-256 digest
  for every asset anyway, PDFs included.
- **Local dev releases** (built outside `release.yml`, with a
  `vanguard-<tag>-multiplatform.zip` instead of the client ZIP): build
  the modules of every platform and the pk3 as `build-all.yml` does
  (strip, `verify-mod-libs.sh`, `verify-release-layout.sh pk3`), put each
  platform's stripped `qagame` + `tvgame` into `<prebuilt>/mod-<platform>/`
  (CI's artifact layout, linux-x86_64 included) and run
  `scripts/ci/package-dev-local.sh <tag> <pk3> <prebuilt> <empty out dir> [INSTALL.txt]`
  from a checkout of the tag you built (or set `VG_SRC_DIR` to one).
  It writes the server ZIP in **exactly the CI layout** of
  `build-all.yml` "Assemble server ZIP": the pk3, `description.txt`,
  the server modules of every platform in `<prebuilt>`, the plain Lua
  examples `vanguard/lua/modes/` (cut out of the pk3),
  `vanguard/omni-bot/` through `scripts/ci/stage-omnibot.sh` (the same
  script as CI), the legal files `LICENSE`, `COPYING.txt`, `COPYRIGHT`,
  `NOTICE`, `ACKNOWLEDGEMENTS.md` and `INSTALL.md`, and the dev server
  profile overlays `vanguard/dev-profiles/` (from `dev-profiles/`, linted
  before anything is packed; `the dev line's DEV_PIPELINE.md (private)`, "Dev server profile
  overlays"); `manual/` only with
  `VG_MANUAL_DIR` (the output of `fetch-manual.sh`). The one intended
  difference: `description.txt` names the dev build. It also writes the
  multiplatform ZIP (with the same legal files), the standalone pk3 and
  `SHA256SUMS`, and checks everything with the CI checks
  (`verify-release-layout.sh server-zip`, `verify-omnibot-nav.sh`,
  `dev-profiles.sh verify-zip`, `release-assets.sh generate`). The layout check needs `readelf`,
  `file`, `nm` and `llvm-objdump` or `x86_64-w64-mingw32-objdump`.
  Upload everything in the out dir. Do not hand-assemble the ZIPs:
  v0.25.0-dev1 to -dev3 were, without the Omni-bot runtime, the Lua
  examples, the legal files and four of the six server platforms, and a
  dev server reinstalled with dev3 lost its bots (the dev3 ZIPs were
  re-packed on 2026-12-13). The file lists live in
  `scripts/ci/release-layout.sh`, shared by `build-all.yml`, this script
  and both checks. `release-assets.sh check` fails any server ZIP
  without the bot library of every Omni-bot platform, `global_scripts/`
  and `et/nav/`, or without a plain copy of every Lua example the pk3
  has (byte-identical), and any ZIP without the legal files. The
  multiplatform ZIP must carry the same `vanguard/<pk3>`, or the check
  fails. From v0.25.0-dev4 on it also fails a dev server ZIP without the
  four dev overlays, and every stable release that carries any.
- Tests: `tests/releaseassets/run_tests.sh` (CI job "FastDL script
  tests").

**FastDL.** Publishing the draft release triggers `.github/workflows/fastdl.yml`,
which uploads the mod pk3 to the FastDL web space and keeps the previous
releases' pk3s there (game servers update at different times), and
refreshes the landing page `https://dl.vanguardmod.com/` (kept pk3s with
size and SHA-256). A macOS
backfill uploads its extra pk3 the same way. Without the `FASTDL_*`
secrets it only prints a notice. See `docs/FASTDL.md`.

The run **fails** — and nothing is published — if any **required**
platform (Linux x86_64/i386/aarch64/armv7, Windows x64/x86) is missing
from the pk3 or the server ZIP, or if any module has the wrong name,
architecture or lacks the `dllEntry`/`vmMain` exports
(`scripts/ci/verify-mod-libs.sh`, `scripts/ci/verify-release-layout.sh`).
The `::error::` line names the platform, e.g.
`pk3 vanguard_v0.8.1.pk3: missing cgame.mp.arm.so (linux-armv7)`.

The run also **fails** for a final tag (no `-`) if the manual release
pinned in `docs/MANUAL_VERSION` is not published in
[vanguardmod/vanguard-manual](https://github.com/vanguardmod/vanguard-manual/releases), or its
PDF asset is missing, empty or broken (PDF without `%PDF`):
`::error::manual v0.5.0 for final release vX.Y.Z: ... — publish manual
v0.5.0 (vanguardmod/vanguard-manual) first or bump docs/MANUAL_VERSION`. See
"Bundled manual" below.

**macOS is optional** (since the release after v0.8.0): it is built by
the separate `build-macos.yml` job, and packaging waits for it at most
30 minutes after the other platforms are done. If it is late, failed or
was cancelled, the release is published with the six required
platforms, and its body says **"macOS: not included yet"**. See "macOS
backfill" below for how it is completed.

### macOS backfill

Why: GitHub-hosted macOS runners sometimes sit in the queue until they
are cancelled. In the v0.8.0 tag run that cancelled job skipped
packaging and publishing, so there was no release at all until the
whole run was repeated. Now the release does not wait for it.

How a release without macOS is completed (`release.yml`, job
`complete`, script `scripts/ci/backfill-macos.sh`):

1. **Automatically**, if the macOS job of the tag run still succeeds
   after packaging stopped waiting: the same run adds macOS to the
   release when that job finishes.
2. **Manually** otherwise (macOS failed, or was cancelled):
   Actions → `release` → *Run workflow* with `tag = vX.Y.Z`, or

   ```bash
   gh workflow run release.yml -f tag=vX.Y.Z
   ```

   The run checks that the tag and its release exist, builds **only**
   macOS, from the source **at that tag**, and completes the release.
   It works for draft and published releases, and does nothing if the
   release already has macOS. Supported for tags that already contain
   `scripts/ci/` (v0.8.0 and later).

What "completes" means: both ZIPs get an extra
**`vanguard/zzz_vanguard_modules_<tag>.pk3`** (cgame + ui for all 7
platforms: the six required ones copied byte-for-byte out of the
published main pk3, plus `cgame_mac`/`ui_mac`), and the server ZIP gets
`qagame_mac` + `tvgame_mac`. The two ZIP assets are replaced and the
macOS paragraph of the release body is rewritten. The main
`vanguard_<tag>.pk3` is **never changed**; the script fails if its
sha256 would differ.

Because the re-cut ZIPs have new checksums, the backfill also
regenerates the release assets from the NEW ZIPs
(`scripts/ci/release-assets.sh generate`, see "Release assets" above):
the standalone pk3 is cut out of the new server ZIP again (same bytes)
and `SHA256SUMS` is rewritten; the consistency check runs **before
anything is uploaded**, and `--dry-run` runs it too. Then the ZIPs and
the standalone pk3 are uploaded with `--clobber`, and `SHA256SUMS` last,
in its own upload, so the checksum file on the release never names a
file that is not there yet.

A release published before the tooling owned these files, without a
standalone pk3 and/or `SHA256SUMS`, **gets both** in a backfill (they are
added, not only refreshed when present). Why: the re-cut changes the ZIP
checksums anyway, so a fresh `SHA256SUMS` is exactly what users of that
release need, and one rule ("after any tooling run the release has the
full, consistent set") lets the check stay strict instead of checking
only what happens to be there. For such a release `SHA256SUMS` covers
the standalone pk3 and the server and client ZIP (every ZIP a
`release.yml` release has); a hand-attached copy that was stale is
replaced.

pk3 names: since v0.16.0 `<tag>` in both names is zero-padded
(`vanguard_v000.016.000.pk3`, `zzz_vanguard_modules_v000.016.000.pk3`;
`scripts/ci/pk3-name.sh main|modules <tag>`), so that the engine's
name-ordered pk3 loading picks the newest release on players' PCs. A
backfill of a release published before that keeps that release's plain
names (the script looks at what the published ZIP contains).

**Do the backfill before announcing the release to server admins.**
Servers that already installed it just unzip the new server ZIP over
their install (it only adds files) — or copy the extra pk3 and the two
`_mac` files into `vanguard/`. Nothing they already have changes.

#### Why an extra pk3, and why one with ALL platforms

This was decided by how ET: Legacy loads pk3s (engine source in this
repo):

- **Rebuilding `vanguard_<tag>.pk3` with macOS** would give a file with
  the same name but a new checksum. Servers that installed the first
  version and servers with the new one would disagree, and every client
  switching between them would re-download the pk3 (same name, other
  checksum) each time. A published pk3 must stay immutable.
- **A pk3 with only `cgame_mac`/`ui_mac`** (e.g.
  `zzz_vanguard_mac_<tag>.pk3`) **breaks Mac players on `sv_pure 1`
  servers** (the cup default): `SV_VerifyPaks_f`
  (`src/server/sv_client.c`) requires that the checksum of the pk3 the
  client loaded its cgame/ui from equals the checksum of the pk3 where
  the server finds cgame/ui **of its own platform**
  (`FS_FileIsInPAK(Sys_GetDLLName("cgame"))`). A Mac client would report
  the mac-only pk3, a Linux server the main pk3: dropped as unpure.
- **The extra pk3 with cgame/ui for every platform** solves both. pk3s
  in `vanguard/` are searched in reverse alphabetical order, so with the
  `zzz_` prefix server and clients resolve cgame/ui from this same pk3,
  and the pure check matches for everyone. On `sv_pure 1` a client only
  uses pk3s the server lists, so servers without the extra pk3 behave
  exactly as before. Every pk3 in a mod directory is offered to clients
  for download (`FS_ReferencedPakNames`), so clients get it
  automatically: one extra download of ~7 MB, once.
- Verified on the local test rig: Linux server + Linux client on
  `sv_pure 1` with a `zzz_` modules pk3 next to the main pk3 — the
  client loaded cgame from the `zzz_` pk3 (checked via a marker byte)
  and passed the pure check.

A release whose macOS build made it in time has no extra pk3 — the main
pk3 then carries all 7 platforms, as in v0.8.0.

### Testing the pipeline with a release candidate

Before the first real release after a CI change (e.g. v0.8.0 after the
all-platforms rework), cut a release-candidate tag from the commit you
intend to release:

```bash
git tag v0.8.0-rc1 <commit>
git push origin v0.8.0-rc1
```

- Tags containing `-` (`-rc1`, `-beta2`) become a GitHub
  **pre-release** (`prerelease:` in `release.yml`), and every release
  starts as a **draft** (`RELEASE_DRAFT`), so nothing reaches players
  until someone presses Publish.
- Check the run: all `Build <platform>` jobs and `Build macos
  (optional)` green, the `package` job's summary page lists cgame/ui
  for all 7 platforms in the pk3 and qagame/tvgame for all 7 in the
  server ZIP. If it says "macOS not included", see "macOS backfill".
- **Standalone pk3 + `SHA256SUMS` present** next to the ZIPs (the
  `Standalone pk3 + SHA256SUMS` step of the `publish` job printed
  "consistent"), and after downloading all assets into one directory
  `sha256sum -c SHA256SUMS` says OK for the pk3 and both ZIPs.
- **`manual/` present in the server ZIP** (`unzip -l` shows
  `manual/vanguardmod-manual-<tag>.pdf` and
  `manual/vanguardmod-manual-<tag>-de.pdf`, the tag from
  `docs/MANUAL_VERSION`; PDF only, no HTML), **no `manual/` in the
  client ZIP**, and the release lists both PDFs as separate assets. An
  rc may lack it (warning in the `package` job) if the manual was not
  published yet; a final release never does.
- Download the draft's ZIPs and spot-check (`unzip -l`, `file`; the
  Linux modules must say "not stripped" but **not** "with debug_info" —
  debug info is stripped in CI since v0.8.0, see below), and
  ideally load the pk3 on at least one non-Linux client (Mac or
  Windows) — CI proves the binaries are well-formed, not that they
  play.
- Afterwards delete the draft release and the rc tag
  (`git push --delete origin v0.8.0-rc1`), or keep the pre-release if
  testers should use it. Then tag the real `v0.8.0`.

### Debug symbols of a release

The modules in the release ZIPs are stripped of debug info
(`scripts/ci/strip-mod-libs.sh`, `docs/BUILDING.md` "Debug info"); the
unstripped originals are the **`debug-symbols`** artifact of the tag's
release run (Actions → the `release` run → Artifacts), kept for 90
days. (When macOS came late or by backfill, its unstripped modules are
the separate `debug-macos` artifact of the run that built them, also 90
days.) If a release is expected to be around longer than that, download
the artifact after the run and keep it with the release records — it
cannot be rebuilt bit-for-bit later, and a crash backtrace from a
player's core dump needs exactly those files.

### Bundled manual

Since v0.10.0 the **server ZIP** carries the manual in
`manual/` (`vanguardmod-manual-<manual tag>.pdf` and the German
`vanguardmod-manual-<manual tag>-de.pdf`;
original asset names; PDF only — the docs release's HTML and web ZIPs
are for hosting the manual online and are not bundled), and the release
gets the same PDFs as separate assets. Both languages are required: a
docs release with only one of them counts as missing (owner decision:
everything bilingual). The client ZIP gets no manual (it stays minimal;
players normally auto-download the pk3), and `verify-release-layout.sh`
fails if `manual/` shows up in it. The manual is not built here: the package job
(`build-all.yml`, step "Fetch the pinned manual",
`scripts/ci/fetch-manual.sh`) downloads them with `gh release download`
from the vanguardmod/vanguard-manual release named in **`docs/MANUAL_VERSION`**
(the two PDFs only; each download is checked for being non-empty and
starting with `%PDF`).

- **Why pinned, not "latest":** reproducible builds. Re-running a tag
  packs the same manual, and a manual published later for a newer mod
  can never end up in an older mod's download.
- **Order:** publish the manual release (vanguardmod/vanguard-manual, not a draft —
  drafts are invisible to this repo's token) **before** tagging the mod,
  and commit its tag to `docs/MANUAL_VERSION` in the release-prep commit.
- **Appendix B for this release:** the manual's generated reference
  (Appendix B) is built at docs release time from the mod source pinned
  in the docs repo's `MOD_SOURCE`: `vX.Y.Z <full sha>` with the tag this
  release will get and the commit of `main` once the code is final. The
  docs release attaches `vanguardmod-manual-<manual tag>-reference.json`
  (the `mod_ref` and `commit` it was built from). For a tag,
  `fetch-manual.sh` checks that `mod_ref` is this tag (or, for an rc, its
  final tag) and that the tagged tree does not differ from `commit` in
  any file the generator reads (`src/`, `CMakeLists.txt`,
  `cmake/`, `.github/workflows/`). The release-prep commit (notes,
  `VANGUARD_VERSION`, `MANUAL_VERSION`, in-game changelogs) may sit on
  top of the pinned commit; a source change after the pin needs a new
  docs release. Why: the docs web-bundle workflow used to rebuild the
  docs release PDFs with the new Appendix B after the mod release, so
  the PDFs in the server ZIP and on the docs release differed. Now the
  docs release PDFs are built once, are never replaced, and are exactly
  the files in the ZIP. Tests: `tests/fetchmanual/run_tests.sh` (CI job
  "FastDL script tests").
- **Final tags** (`vX.Y.Z`) fail in packaging if that manual release or
  its PDF is missing or broken, or if its Appendix B does not match
  (above) — nothing is published.
- **rc tags** (`vX.Y.Z-rcN`) and PR/main CI only warn and package
  without `manual/` (an Appendix B mismatch on an rc warns and keeps the
  manual; PR/main CI does not check it): a release candidate is usually cut while the
  matching manual is still being written. The run summary and the
  release body say whether the manual is included.
- `verify-release-layout.sh` (env `VG_EXPECT_MANUAL`) fails the run if
  the manual was fetched but is missing from the server ZIP.

### What still needs editing per release

  - **`docs/MANUAL_VERSION`** — the tag of the matching, already
    **published** manual release (vanguardmod/vanguard-manual). Bump it only when
    a new manual release exists; leaving the old one is fine if the
    manual did not change. See "Bundled manual".
  - **`docs/RELEASE_NOTES.md`** — prepend a `## vX.Y.Z — DATE — TITLE`
    section. The release workflow extracts this section verbatim as
    the GitHub Release body, so the format matters. Add the
    `<!-- news: ... -->` / `<!-- news-de: ... -->` lines for the main
    menu's NEWS panel (two per language; see "In-game changelog").
  - **`etmain/changelogs/`** — never edited by hand: run
    `python3 tools/gen_changelogs.py` after writing the release notes
    and commit the result. See "In-game changelog".
  - **`VANGUARD_VERSION`** (optional) — only matters for non-git
    builds (tarball downloads of the source). If you skip this, a
    tarball rebuild lands on whatever was committed last, which is
    almost always fine.

### In-game changelog

The main menu's CHANGELOG popup (`etmain/ui/changelog.menu`, loader
`src/ui/ui_main_changelog.c`) shows the files in `etmain/changelogs/`,
which the build packs into the mod pk3. They are generated from
`docs/RELEASE_NOTES.md` by `tools/gen_changelogs.py` (Python 3, standard
library only):

  - one `VanguardMod_vX.Y.Z.changelog` per released `## vX.Y.Z` section
    — `## Unreleased` and release candidates (`-rcN`) are skipped, so
    the file of a new release appears as soon as its section is renamed
    from `Unreleased` to `vX.Y.Z` and the script is re-run;
  - one `ETLegacy_2.83.2_base.changelog` pointing to the upstream
    ET: Legacy / Enemy Territory history
    (https://github.com/etlegacy/etlegacy/releases), which is no longer
    shipped with the mod;
  - Markdown is converted to the plain-text format the loader expects
    (ET colour codes, ASCII only, rows wrapped at 80 visible
    characters); the script refuses output that the loader's static
    limits would truncate. Details in the script's header.

The popup title comes from the file name ("CHANGELOG - VanguardMod
v0.9.0"); entries are sorted newest first with a numeric-aware order.

The script also writes `etmain/changelogs/news.txt`, the **NEWS panel
of the main menu** (`docs/MAIN_MENU.md`): the newest entries of the
released sections, in English and German. For good entries, put two
comment lines per language into the release section (they are
invisible on GitHub and in the changelog files):

    <!-- news: Hide 'n Seek fun mode | Hiders get a head start ... -->
    <!-- news-de: Verstecken (Fun-Modus) | Die Verstecker bekommen ... -->

Title up to 60, text up to 170 characters, `|` between them; the script
stops with an error otherwise. `news.txt` is UTF-8 and keeps the German
letters (ä ö ü Ä Ö Ü ß; since v0.17.1, which showed
"Hauptmenue" in the panel): the main menu draws UTF-8 like its own
German buttons. Other non-ASCII characters (dashes, arrows, quotes) are
still made ASCII, the `.changelog` files stay ASCII, and the loader's
byte limits (title 95, text 255 bytes) are checked too. Without such lines the entries are taken
from the section's `###` headings (English) and the bullets of
`### Deutsch (Kurzfassung)` (German), first sentence each.

The script deletes every other file in the directory. CI
(`ci.yml`, job `build-linux`, step "In-game changelogs match
RELEASE_NOTES.md") runs its unit tests and
`python3 tools/gen_changelogs.py --check`, which fails if the committed
files differ from what the notes produce. An edit to an already
released section therefore also needs a re-run.

### What does NOT need editing per release

  - `scripts/bootstrap.sh` — auto-detects from git via cmake.
  - `cmake/CMakeLists.scaffold.txt` — VERSION line removed
    (was unused; the active root is upstream's CMakeLists.txt).
  - `docs/BUILDING.md`, `docs/DEV_MODE.md`, `docs/INSTALL_*.md` —
    use `vX.Y.Z` as a placeholder where they used to hardcode the
    current version.

### How auto-versioning resolves

`cmake/ETLVersion.cmake` consults sources in this order, taking the
first non-empty result:

  1. `CI_ETL_TAG` / `CI_ETL_DESCRIBE` env var or cmake cache var
     (override path — release.yml passes `${{ github.ref_name }}`,
     manual builders can pass `-DCI_ETL_TAG=vX.Y.Z`).
  2. `git describe --tags --abbrev=0` for the short tag and
     `git describe --tags --abbrev=7` for the full version-including-
     commits-since-tag string. Works with both annotated and
     lightweight tags. Empty for tarball / non-git checkouts.
  3. `VANGUARD_VERSION` file at the repo root. One line, format
     `vX.Y.Z`. Final fallback for non-git builds.
  4. `VERSION.txt` (upstream's, ETLegacy 2.83.x). If we get here
     it's a bug — the resulting pk3 will identify as ETLegacy
     rather than VanguardMod. Look for "VANGUARD_VERSION fallback"
     in the cmake log to confirm whether step 3 fired.

## Build sequence

Locally (this section): Linux x86_64 + Windows x64/x86, in this exact
order (the Linux build's `mod_pk3` target globs the other platforms'
modules at configure time, from `VANGUARD_EXTRA_MOD_DIRS`, default
`build-windows/vanguard;build-windows-32/vanguard`). The extra Linux
architectures can be added locally as described in `docs/BUILDING.md`;
macOS can only be built on a Mac. **Releases always come from CI**,
which builds all seven platforms. With v0.4.4-prep
auto-versioning, no `-DCI_ETL_TAG=...` flag is required when you've
tagged the commit you're building — cmake reads `git describe --tags`
itself. Pass the override only when you need to force a different
version (dev build off an untagged branch, or rebuilding a tarball
without git history).

```bash
# 1. Windows x86_64
rm -rf build-windows
cmake -B build-windows \
    -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchain-cross-mingw-x64-linux.cmake \
    -DCROSS_COMPILE32=OFF -DBUILD_MOD_PK3=OFF -DFEATURE_OMNIBOT=OFF \
    -DBUILD_CLIENT=OFF -DBUILD_SERVER=OFF -DBUILD_MOD=ON \
    -DBUNDLED_LIBS=ON -DFEATURE_LUA=ON \
    -DFEATURE_DBMS=ON -DFEATURE_RATING=ON -DFEATURE_PRESTIGE=ON \
    -DINSTALL_EXTRA=OFF
cmake --build build-windows -j

# 2. Windows x86
rm -rf build-windows-32
cmake -B build-windows-32 \
    -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchain-cross-mingw-linux.cmake \
    -DCROSS_COMPILE32=ON -DBUILD_MOD_PK3=OFF -DFEATURE_OMNIBOT=OFF \
    -DBUILD_CLIENT=OFF -DBUILD_SERVER=OFF -DBUILD_MOD=ON \
    -DBUNDLED_LIBS=ON -DFEATURE_LUA=ON \
    -DFEATURE_DBMS=ON -DFEATURE_RATING=ON -DFEATURE_PRESTIGE=ON \
    -DINSTALL_EXTRA=OFF
cmake --build build-windows-32 -j

# 3. Linux + multi-arch pk3
rm -rf build
cmake -B build \
    -DCROSS_COMPILE32=OFF -DBUILD_MOD_PK3=ON -DFEATURE_OMNIBOT=ON \
    -DBUILD_CLIENT=OFF -DBUILD_SERVER=OFF -DBUILD_MOD=ON \
    -DBUNDLED_LIBS=ON -DFEATURE_LUA=ON \
    -DFEATURE_DBMS=ON -DFEATURE_RATING=ON -DFEATURE_PRESTIGE=ON \
    -DINSTALL_EXTRA=OFF
cmake --build build -j

# Override example (dev build, untagged branch, force a name):
#   cmake -B build -DCI_ETL_TAG=v0.4.4-dev -DCI_ETL_DESCRIBE=v0.4.4-dev ...
```

Note: `bootstrap.sh` runs this exact sequence (plus the Omni-Bot
fetch + deploy), but it refuses to run on a pre-imported tree.
Use it for fresh clones; use the explicit cmake sequence above for
re-builds on an established checkout.

### Why the `-D` form matters (v0.3.2 incident)

`cmake/ETLVersion.cmake` reads the version from either the
`CI_ETL_TAG` cmake cache variable or the same-named environment
variable. If neither is set, it falls through to `git describe`,
which fails on this repo (we don't tag) and ends up using the
upstream fallback `${VERSION_MAJOR}.${VERSION_MINOR}-dirty` =
`"2.83-dirty"` for whatever ETLegacy `VERSION.txt` currently
holds. That value gets baked into the binaries' `etlegacy_version[]`
global.

The v0.3.2 build initially shipped with this exact mistake on the
Windows DLLs — the developer ran the Linux configure with
`CI_ETL_TAG=v0.3.2 cmake ...` (env-prefix), but the Windows
configures in fresh shells didn't inherit the env. All eight
Windows DLLs ended up with `2.83-dirty` baked in while Linux had
`v0.3.2`. The fix landed in v0.3.2 itself: `bootstrap.sh` and this
doc now use `-D` consistently, and `cmake/ETLVersion.cmake`
accepts both forms.

## Mod version vs engine version in C code

Two version macros that look interchangeable but are not:

  - `ETL_BUILD_VERSION` — a literal-string `#define` from
    `cmake/version_generated.h.in`, configured by CMake at build
    time from `CI_ETL_TAG`. **Compile-time, inlined at every call
    site.** This is the right macro to display the mod's own
    version on screens / overlays — it always reads "v0.3.X"
    matching the cgame.so / qagame.so / ui.so we built, regardless
    of what engine the player is running.
  - `ETLEGACY_VERSION` — defined in `src/qcommon/version.h` as a
    pointer to the global `etlegacy_version[]` (defined in
    `src/qcommon/version.c`). Compiled into every binary that
    consumes that file (engine + each VM). When a VM is dlopen'd
    by the engine, ELF dynamic-symbol resolution unifies the
    global and the **main executable's copy wins**. So evaluating
    `ETLEGACY_VERSION` at runtime inside cgame returns the
    engine's version, not the cgame's. This is the right macro
    to display the engine version (diagnostic output: which
    ETLegacy build is the host running).

If you ever see a Vanguard screen rendering the engine's version
when you expected the mod's version, that's the symptom. Switch
the `printf`/`va` site from `ETLEGACY_VERSION` to
`ETL_BUILD_VERSION`. See the v0.3.2 release notes for the canonical
example fix in `cg_loadpanel.c:350`.

The hardcoded "Built on ETLegacy 2.83" prose strings (currently
just `cg_loadpanel.c`) need updating on each upstream resync if
the ETLegacy `VERSION.txt` major.minor changes. There is no
automatic propagation — ETLegacy's engine version is intentionally
not tied to our mod's `ETL_BUILD_VERSION`.

## PK3 verification

After the Linux build finishes:

```bash
ls -la build/vanguard/vanguard_v0.1.X.pk3
unzip -l build/vanguard/vanguard_v0.1.X.pk3 | grep -E '\.(so|dll)$|_mac$'
```

Since v0.8.0 the pk3 carries **only `cgame` + `ui`** (the engine never
loads `qagame`/`tvgame` from a pk3 — see `docs/BUILDING.md`). A release
pk3 lists **14** module binaries: `cgame`, `ui` × 7 platforms
(`.mp.x86_64.so`, `.mp.i386.so`, `.mp.aarch64.so`, `.mp.arm.so`,
`_mp_x64.dll`, `_mp_x86.dll`, `_mac`); a local Linux+Windows build
lists 6. Each entry's date column must read **today** — a stale date
means that platform's build did not actually re-run.

The automated equivalent (what CI runs; needs `llvm` for the Mach-O /
PE checks):

```bash
scripts/ci/verify-release-layout.sh pk3 build/vanguard/vanguard_v0.1.X.pk3
```

It fails on a local build because macOS (and any Linux architecture
you did not build) is missing — expected; it is meant for the full CI
pk3.

## Sample bump procedure

```bash
# starting from a clean working tree, on main, post-merge of the
# code change to be released:

OLD=v0.1.0 NEW=v0.1.1
echo "Bumping from $OLD to $NEW"

# 1. Edit the six locations (see table above).
grep -rln "${OLD#v}" scripts/bootstrap.sh cmake/CMakeLists.scaffold.txt docs/

# 2. Full multi-platform rebuild (see "Build sequence" above).
#    Or re-run scripts/bootstrap.sh on a fresh clone.

# 3. Verify the pk3 contains today's binaries.
unzip -l build/vanguard/vanguard_${NEW}.pk3 | grep -E '\.(so|dll)$|_mac$'

# 4. Test on a real server (Pterodactyl or self-hosted) before
#    committing the bump. Reverting a wrong version after the pk3
#    is uploaded somewhere is more painful than catching it locally.

# 5. Commit: bump + RELEASE_NOTES.md entry + any feature commits
#    that ship in this release. Keep the bump as its own commit so
#    a `git revert` of the version is clean if the release is
#    pulled.
```

## Future improvement: centralise the version

The six-location bump is busywork and a foot-gun (forget one and
the docs lie). A clean fix:

  1. Add `VANGUARD_VERSION.txt` at repo root with one line:
     `0.1.X`.
  2. Source it in `scripts/bootstrap.sh` for the
     `VANGUARD_VERSION` default.
  3. Have CMake `configure_file` it into a header for runtime
     fallback (today the runtime gets the version from
     `CI_ETL_TAG`, which only flows through during a CI/bootstrap
     build).
  4. Generate the doc strings via cmake `configure_file` from
     `.md.in` templates, or live with the prose-references
     pointing at "current release" instead of a literal version.

This was deferred from the v0.1.1 release because it's a
schema-refactor and we needed to ship a deployment fix, not
restructure the build. Worth picking up before the next bump if
the six-spot edit causes any churn.


---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)  
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
