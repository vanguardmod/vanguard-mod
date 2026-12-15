/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 */

/*
 * cg_vg_blueprint.h — the client side of the game mode Blueprint
 * (vg_mode blueprint): HUD, world markers, zone outlines, event feed,
 * carrier crate and sprite, command-map icons, limbo countdown, victory
 * camera, round banner, intermission bar, scoreboard columns, the
 * stats-window line and the end awards' names.
 *
 * Everything reads the server's state through the contract in
 * src/game/bg_vg_blueprint.h (the "vgb" info in CS_VG_MODE, decoded only
 * by vg_BP_UnpackCS; the "vgbe" event and "vgbps" score commands). Every
 * function is a no-op (or answers "stock") while Blueprint is not the
 * selected mode, so the call sites in the stock files need no checks of
 * their own. The small decisions are in cg_vg_blueprint_core.c (SDK-free,
 * unit-tested by tests/blueprint_cg/).
 *
 * Include after cg_local.h.
 */

#ifndef VANGUARD_CGAME_CG_VG_BLUEPRINT_H
#define VANGUARD_CGAME_CG_VG_BLUEPRINT_H

#include "../game/bg_vg_mode.h"   /* vg_mode_cs_t for the intermission line */

/** @brief Forget everything of the last map (CG_Init). */
void CG_VG_BP_Reset(void);

/** @brief qtrue while Blueprint is the selected mode with a valid "vgb". */
qboolean CG_VG_BP_Active(void);

/**
 * @brief The HUD of the mode (cg_draw.c CG_Draw2D, after the shared mode
 *        HUD): top bars, own line, world markers, round banner, the
 *        waiting / countdown lines. Blueprint sets the framework's
 *        OWNHUD flag, so the shared line stays away and this draws it.
 */
void CG_VG_BP_Draw2D(void);

/** @brief Zone outlines in the 3D view (cg_view.c, render lists). */
void CG_VG_BP_AddScene(void);

/**
 * @brief Per-frame bookkeeping and the victory camera (cg_view.c
 *        CG_CalcViewValues, next to Freeze Tag's orbit): records when the
 *        own player went down (the limbo countdown) and, during the END
 *        banner, moves the view around the winning build site.
 */
void CG_VG_BP_CamView(void);

/**
 * @brief qtrue while the victory camera owns the view (cg_view.c, the
 *        third-person decision): no first-person weapon floats in front
 *        of the orbit, the own model is drawn like any other.
 */
qboolean CG_VG_BP_CamActive(void);

/** @brief "vgbe" (event feed, command-map alerts) and "vgbps"
 *         (scoreboard); qtrue when the command was one of them. */
qboolean CG_VG_BP_ServerCommand(const char *cmd);

/**
 * @brief The limbo countdown of the mode's own respawn delay: -1 = draw
 *        the stock wave text, else the seconds until the own player
 *        deploys (cg_draw.c, the "Deploying in" line).
 */
int CG_VG_BP_DeploySecs(void);

/**
 * @brief The small crate on a carrier's back (cg_players.c, after the
 *        accessories). body = the entity tag_back belongs to; style = an
 *        accessory of the same player, whose light, shadow and "own body
 *        in first person: mirrors only" flag the crate takes over.
 */
void CG_VG_BP_CarrierCrate(centity_t *cent, const refEntity_t *body, const refEntity_t *style);

/** @brief Should this player carry the "salvage" sprite over his head?
 *         (cg_players.c CG_PlayerSprites, team mates only) */
qboolean CG_VG_BP_CarrierSprite(const centity_t *cent);

/** One icon of the mode on the command map (cg_commandmap.c draws it with
 *  its own map transform). */
typedef struct
{
	vec3_t    origin;
	qhandle_t shader;
	float     size;     /* units on the full-size command map              */
	vec4_t    color;
} cg_vgbp_mapicon_t;

/** Most icons one frame can ask for: Foundry, 2 sites, 2 alerts and
 *  the carriers of a full team. */
#define CG_VGBP_MAX_MAPICONS  (5 + MAX_CLIENTS)

/** @brief Fill icons (at most max) for the command map; returns the count. */
int CG_VG_BP_MapIcons(cg_vgbp_mapicon_t *icons, int max);

/**
 * @brief The intermission bar of a Blueprint map (cg_vg_mode.c chain):
 *        "Blueprint: the Axis win the map 1 : 0 - powered on at 14:32".
 *        NULL for every other mode. bg = the bar's background colour,
 *        tinted for the winner.
 */
const char *CG_VG_BP_MapLine(const vg_mode_cs_t *st, float *bg);

/* Scoreboard: the Blueprint columns of a team card (cg_scoreboard.c). */

/** @brief qtrue while the scoreboard shows Blueprint columns. */
qboolean CG_VG_BP_ScoreOn(void);

/** @brief The map totals of one client ("vgbps"), all 0 for unknown. */
void CG_VG_BP_ScoreOf(int clientNum, int *builtMille, int *hauled, int *sabotages, int *roundScore);

/**
 * @brief The " vgbp <builtMille> <hauled> <sabotages>" tail of the weapon
 *        stats ("ws" text dump): prints the line and moves *iArg past it.
 *        Nothing (and *iArg unchanged) when the tail is not there.
 */
void CG_VG_BP_WeaponStatsTail(unsigned int *iArg, void (*txt_dump)(const char *));

/**
 * @brief The same tail in the "gstats" command (+stats window): the three
 *        numbers, *iArg moved past them; qfalse (all 0, *iArg unchanged)
 *        when the tail is not there.
 */
qboolean CG_VG_BP_GameStatsTail(int *iArg, int *builtMille, int *hauled, int *sabotages);

#endif /* VANGUARD_CGAME_CG_VG_BLUEPRINT_H */
