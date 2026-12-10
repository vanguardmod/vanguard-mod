# Bootstrap Guide

This file describes how to take this scaffold and produce a first working
build of VanguardMod.

What you have right now is the **shell**: build system, the neutral
extension-hook interface, documentation, and conventions. The actual mod source tree
(`src/cgame`, `src/game`, `src/ui`, `src/qcommon`) is **not** yet present —
that comes from the ETLegacy Mod SDK and is integrated in Step 1.

---

## Prerequisites

On Debian / Ubuntu / WSL Debian:

    sudo apt update
    sudo apt install -y build-essential cmake git

The ETLegacy Mod SDK ships its own QVM toolchain (a vendored `lcc` /
`q3asm`) so you do not need to install one separately.

---

## Step 1 — Import the ETLegacy Mod SDK

The cleanest path is to overlay the SDK source on top of this scaffold.
Run from the repo root:

    ./scripts/bootstrap.sh

That script:
  1. Clones `https://github.com/etlegacy/etlegacy-mod-sdk.git` to a
     temporary directory.
  2. Copies the `src/` tree into this repo.
  3. Copies any vendored QVM toolchain into `tools/`.
  4. Cleans up the temporary clone.

If you prefer to do it manually:

    git clone https://github.com/etlegacy/etlegacy-mod-sdk.git _sdk-import
    cp -r _sdk-import/src/.   ./src/
    cp -r _sdk-import/tools/. ./tools/    # if the upstream ships one
    rm -rf _sdk-import

---

## Step 2 — Sanity check the community build

    cmake -B build
    cmake --build build -j

Expected output in `build/vanguard/` (native libraries — ETLegacy loads
mod modules only as `.so`/`.dll`; its QVM loader is compiled out in
`src/qcommon/vm.c`):

  - `cgame.mp.<arch>.so`
  - `ui.mp.<arch>.so`
  - `qagame.mp.<arch>.so`

At this point you have a buildable, runnable but **vanilla** mod — it does
exactly what the upstream SDK does. Every Vanguard-specific change goes on
top of this baseline from here on.

---

## Step 3 — Extension hook in qagame (done)

This step is complete. The mod exposes a neutral extension hook,
`src/game/g_vg_ext.h`; qagame calls it through the `VG_Ext_*` functions
at fixed sites (`G_InitGame`, `ClientConnect`, `G_RunFrame`, ...). The
public build ships the no-op provider `src/game/ext/g_vg_ext_null.c`, so
the hook does nothing on its own. An optional, private add-on can supply
its own provider (`cmake -DVG_EXTENSION_DIR=...`) without changing this
repository.

---

## Step 4 — First commit

    git init -b main
    git add .
    git commit -m "Initial VanguardMod scaffold on ETLegacy Mod SDK"
    git remote add origin git@github.com:<your-org>/vanguardmod.git
    git push -u origin main

---

## What goes where afterwards

| Change type                              | Lives in                       |
|------------------------------------------|--------------------------------|
| Gameplay tweaks (movement, hitboxes)     | `src/game/`, `src/cgame/`      |
| HUD / UI                                 | `src/cgame/`, `src/ui/`        |
| Menu definitions                         | `assets/ui/`                   |
| Default cvars / configs                  | `assets/cfg/`                  |
| Map rotation, mode scripts               | `assets/scripts/`              |
| Extension hook (public)                  | `src/game/g_vg_ext.h`          |
| Extension hook no-op provider            | `src/game/ext/g_vg_ext_null.c` |
| Optional add-on (e.g. anti-cheat)        | separate, private repo, never linked |
| Build options, toolchain glue            | `cmake/`                       |

See `docs/ARCHITECTURE.md` for the full reasoning behind this split.
