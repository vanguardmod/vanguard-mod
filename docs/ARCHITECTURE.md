# Architecture

This document describes how the VanguardMod project is structured across
repositories, build flavours, and trust boundaries.

## Two-repo strategy

VanguardMod lives in two separate Git repositories:

### Public repo: `vanguard-mod`

  - Full mod source (derived from the ETLegacy Mod SDK)
  - `cgame`, `ui`, `qagame` — all gameplay, networking, UI code
  - A neutral **extension hook** (`src/game/g_vg_ext.h`) with a no-op
    provider (`src/game/ext/g_vg_ext_null.c`) where an optional add-on
    can plug in, and the **signed global ban list** (verify-only, see
    below)
  - Build system, docs, conventions

  License: GPL-3.0-or-later. Forkable, auditable, contributable.

### Optional out-of-tree add-on

  - An optional add-on can live in a separate, private repository and
    supply its own implementation of the extension hook. It is never
    linked into the GPL modules and is not part of this repository.

  License: proprietary. Access limited to vetted core developers.

Owner decision D1 (2026-12-04): the mod stays fully open. No closed
logic is ever linked into the GPL modules; any optional add-on stays out
of tree.

## One build, no closed logic in the modules

ETLegacy loads mod modules **only as native libraries** (`.so` /
`.dll`): the QVM load path in `src/qcommon/vm.c` is compiled out
(`#if 0` after `VMI_NATIVE`). Every module is therefore native, and a
server operator could always replace `qagame` with their own build.

There is **one** build of every module. qagame ships the no-op
extension-hook provider, so the public mod carries no closed add-on code
at all; an optional private add-on supplies its own provider out of tree
(`cmake -DVG_EXTENSION_DIR=...`).

| Part | Where | Open? |
|------|-------|-------|
| `cgame`, `ui`, `qagame` incl. the extension hook + signed ban list | this repo, one build | yes (GPL) |
| Extension-hook provider inside qagame | no-op `src/game/ext/g_vg_ext_null.c` | yes |
| Optional add-on (its own provider) | separate, private repo | closed |
| Global ban list service | vanguardmod.com | not in this repo |

The public mod verifies and enforces the signed global ban list on every
server (see below); everything else an add-on might do is out of tree.

## Trust model

| Actor                       | Sees public repo | Sees add-on source | Runs the add-on |
|-----------------------------|------------------|--------------------|-----------------|
| Anyone on the internet      | yes              | no                 | no              |
| Public-repo contributors    | yes              | no                 | no              |
| Core developers (vetted)    | yes              | yes                | yes             |
| Server admins (registered)  | yes              | no                 | yes (binary only) |

Every server runs the same public mod build. Admins who want the
optional add-on register their server on vanguardmod.com and install the
signed binary next to the server; they never get its source.

## Update flow

1. Public mod change → public repo PR → review → merge → tag → the
   release workflow publishes the mod archives openly.
2. Add-on changes are built and signed separately and offered to
   registered servers.

## Distribution strategy: self-contained `.pk3`

ETLegacy refuses to UDP-download loose `.so` / `.dll` modules from a
server (security feature — a hostile server could otherwise push native
code to every connecting client). Mods therefore have to bundle their
modules inside a `.pk3`, and the engine fetches that `.pk3` over UDP
when the client lacks it locally.

Two strategies were considered:

  - **Lean.** Pack only `cgame` and `ui` (the client-side modules) for
    the host platform actually being built. This is what upstream
    ETLegacy does for its own `legacy_*.pk3`. Smallest archive, but a
    Windows player connecting to a Linux-built mod gets nothing
    runnable; you'd have to publish per-platform `.pk3`s and rely on
    the player picking the right one.

  - **Self-contained (chosen).** Pack every architecture variant of
    every module — `cgame`, `qagame`, `tvgame`, `ui` × Linux x86_64,
    Windows x86_64, Windows x86 — into one multi-arch `.pk3`. Larger
    (~23 MiB plus mod assets), but a single archive serves every
    client and every listen-server / TV-spectator scenario. The engine
    picks the right binary by filename at load time.

The trade-off: ~10 MiB of extra download per first-time connect in
exchange for one canonical artefact and zero per-platform packaging
churn. For a competitive mod with cup spectators (`tvgame`) and
self-hosted scrim servers (listen-server `qagame`), the self-contained
flavour is the only one that "just works" across the user base.

The `.pk3` is produced by upstream's `BUILD_MOD_PK3=ON` target with
Vanguard-specific patches in `cmake/ETLBuildMod.cmake`:

  - Activision pak0/1/2 and `mp_bin.pk3` are filtered out of the
    bundled etmain set, so the genuine WET paydata can sit in your
    local `etmain/` for testing without leaking into a redistributable.
  - Cross-built Windows DLLs from `build-windows/` and
    `build-windows-32/` are staged into the working dir before tar.
  - The tar list is extended with `qagame` and `tvgame` (upstream
    packs only client-side `cgame` + `ui`) and the Windows DLL
    basenames.

See `docs/BUILDING.md` for the build commands.

## Why add-ons stay out of tree

Linking closed code into the GPL modules is a licensing problem (D1).
Keeping any optional add-on out of tree keeps the modules fully open,
lets the add-on be built and updated independently of a mod release, and
keeps a fault in an add-on from taking down the game server.

## Why not use ETLegacy itself as the host (fork the engine)?

Considered and rejected. Forking the engine means:

  - Players need a custom client to play. Fragments the user base.
  - Every ETLegacy security/portability fix becomes a manual merge.
  - Maintenance cost grows linearly with engine drift.

Staying a mod on the stock engine keeps the modules fully open and
portable, without dragging the entire engine along for the ride.


---

**Copyright Notice**

Copyright (c) 2026 wahke (https://vanguardmod.com)  
Copyright (c) 2026 VanguardMod Project Contributors

Licensed under GPL-3.0-or-later. Part of VanguardMod project.
Built on ETLegacy (https://www.etlegacy.com).
