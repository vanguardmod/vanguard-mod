/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_mode.h — client half of the game-mode framework (v0.18.0): the
 * pieces every mode shares, drawn from the server's round info in
 * CS_VG_FUN key "vgm" (src/game/bg_vg_mode.h packs and unpacks it):
 *   - the round HUD line (mode, round, round wins, countdown) for modes
 *     without a HUD of their own;
 *   - the round winner banner (also used by Hide 'n Seek's own HUD, so
 *     every mode looks the same);
 *   - the map result banner during the intermission, for every mode.
 * cg_vgModeHud 0 hides the shared HUD line and the intermission banner;
 * a mode's own HUD (Hide 'n Seek's countdown, blindfold) is not affected.
 * Design: docs/GAME_MODES.md.
 */

#ifndef VANGUARD_CGAME_CG_VG_MODE_H
#define VANGUARD_CGAME_CG_VG_MODE_H

#include "../game/bg_vg_mode.h"   /* vg_mode_cs_t for the Gun Game hooks below */

/**
 * @brief Centred text in the mode HUD style (limbo font, shadowed).
 *        y in 640x480 virtual units, x centred on the (wide) screen;
 *        while the expanded command map is drawn and the text would
 *        run into it, centred in the free strip left of the map
 *        instead (CG_VG_Mode_CenterX).
 */
void CG_VG_Mode_Center(const char *text, float y, float scale, vec4_t color);

/**
 * @brief The centre x for a centred HUD element of the given width and
 *        vertical extent (640x480 virtual units): the screen's middle,
 *        or the middle of the free strip left of the expanded command
 *        map when the element would overlap the map this frame
 *        (cg_vg_mode_core.c). For drawings that are not one text, such
 *        as Freeze Tag's thaw bar, so they move together with their
 *        label.
 */
float CG_VG_Mode_CenterX(float width, float top, float bottom);

/**
 * @brief The round winner banner: a big title, one line below it and,
 *        when nextSecs > 0, "next round in N". Hide 'n Seek's END phase
 *        and the shared HUD both draw through this.
 * @param sub may be NULL
 */
void CG_VG_Mode_DrawBanner(const char *title, float titleScale, vec4_t titleColor, const char *sub, int nextSecs);

/** @brief Shared round HUD of the selected mode (CG_Draw2D). Nothing without a mode. */
/**
 * @brief CG_VG_Mode_DrawBanner with "map ends in N" instead of "next
 *        round in N" when lastRound is set (the round limit is reached).
 */
void CG_VG_Mode_DrawBannerEx(const char *title, float titleScale, vec4_t titleColor, const char *sub, int nextSecs, qboolean lastRound);
void CG_VG_Mode_Draw2D(void);

/**
 * @brief Is the selected mode free-for-all right now (VG_MODE_CSF_FFA in
 *        "vgm", v0.22.0)? CG_Obituary then shows a kill of a same-team
 *        player as a normal kill instead of "You killed teammate".
 */
qboolean CG_VG_Mode_FreeForAll(void);

/** @brief Map result banner on the intermission screen (CG_Draw2D's intermission branch). */
void CG_VG_Mode_DrawIntermission(void);

/**
 * @brief qtrue when a round mode (Hide 'n Seek, Zombie, Gun Game with
 *        team scoring) played at least one round and the round wins
 *        are tied. The debriefing headline then says "IT'S A TIE!"
 *        instead of the team the map itself names (cg_debriefing.c).
 */
qboolean CG_VG_Mode_MapTied(void);

/**
 * @brief v0.21.0, Lua game modes (src/game/g_vg_lua.c): forget the HUD
 *        lines and title of the last server / cgame and ask the server
 *        for them ("vgml_sync"). CG_Init; after a vid_restart the server
 *        sees no new ClientBegin, so without the request the lines would
 *        stay empty until they change.
 */
void CG_VG_Mode_LuaInit(void);

/**
 * @brief v0.21.0: the "vgml" server command (Lua mode title and HUD
 *        lines). qtrue when cmd was it (handled).
 */
qboolean CG_VG_Mode_ServerCommand(const char *cmd);

/**
 * @brief Gun Game's own HUD line under the shared one (cg_vg_gungame.c):
 *        step, weapon, next weapon, leader. No-op for other modes.
 */
void CG_VG_Gungame_Draw2D(const vg_mode_cs_t *st);

/**
 * @brief The name of the player who won the last Gun Game round (mvp),
 *        NULL for other modes or when unknown; the intermission bar
 *        adds it to the map result.
 */
const char *CG_VG_Gungame_WinnerName(const vg_mode_cs_t *st);

/**
 * @brief Zombie's own HUD line under the shared one (cg_vg_zombie.c):
 *        humans / zombies left, the shown player's role, the last
 *        human. No-op for other modes.
 */
void CG_VG_Zombie_Draw2D(const vg_mode_cs_t *st);

/**
 * @brief Zombie's round banner ("THE ZOMBIES WIN THE ROUND" / "THE
 *        HUMANS SURVIVE") instead of the shared team banner.
 * @return qtrue when drawn (the shared banner is skipped), qfalse for
 *         other modes and a cancelled round
 */
qboolean CG_VG_Zombie_DrawBanner(const vg_mode_cs_t *st, int left, qboolean last);

/**
 * @brief Zombie's intermission bar text ("the zombies win the map"),
 *        NULL for other modes; tints bg (the bar's RGBA) for the winner.
 */
const char *CG_VG_Zombie_MapLine(const vg_mode_cs_t *st, float *bg);

/**
 * @brief The zombie tint (CG_AddRefEntityWithPowerups): adds a green,
 *        multiplied second pass of a zombie's model part. No-op for
 *        everything else.
 */
void CG_VG_Zombie_Tint(refEntity_t *ent, int team, const entityState_t *es);

/**
 * @brief Trickjump's server commands (cg_vg_trickjump.c): "vgtjz" zones,
 *        "vgtjr" runs, "vgtjb" records. qtrue when cmd was one of them.
 */
qboolean CG_VG_Trickjump_ServerCommand(const char *cmd);

/**
 * @brief Trickjump's HUD (CG_Draw2D): timer, speed meter, splits,
 *        records; asks the server for the zones when needed. No-op for
 *        other modes.
 */
void CG_VG_Trickjump_Draw2D(void);

/** @brief Trickjump's zone outlines (CG_DrawActive's scene). No-op for other modes. */
void CG_VG_Trickjump_AddScene(void);

/**
 * @brief Trickjump's intermission bar text (the course record), NULL
 *        for other modes or without a record.
 */
const char *CG_VG_Trickjump_MapLine(void);

/**
 * @brief Last Man Standing's whole round HUD (cg_vg_lms.c): the round
 *        line with who is still standing, the hurry-up warning, the
 *        banners. Called first by CG_VG_Mode_Draw2D.
 * @param left seconds left of the phase, last: the round limit is reached
 * @return qtrue when drawn (the shared HUD is skipped), qfalse for other modes
 */
qboolean CG_VG_Lms_Draw2D(const vg_mode_cs_t *st, int left, qboolean last);

/** @brief LMS free-for-all intermission bar (the map leader), NULL otherwise. */
const char *CG_VG_Lms_MapLine(const vg_mode_cs_t *st, float *bg);

/**
 * @brief 1v1 Duel's whole HUD (cg_vg_duel.c): names and score, the own
 *        queue place, the countdown, the round and match banners.
 * @return qtrue when drawn (the shared HUD is skipped), qfalse for other modes
 */
qboolean CG_VG_Duel_Draw2D(const vg_mode_cs_t *st, int left);

/** @brief Duel intermission bar (the player with the most duels won), NULL for other modes. */
const char *CG_VG_Duel_MapLine(const vg_mode_cs_t *st, float *bg);

/**
 * @brief One in the Chamber's whole HUD (cg_vg_oitc.c, v0.22.0): the
 *        round line with who is still in, the own lives / bullets /
 *        kills, the hurry-up warning, the round banner.
 * @return qtrue when drawn (the shared HUD is skipped), qfalse for other modes
 */
qboolean CG_VG_Oitc_Draw2D(const vg_mode_cs_t *st, int left, qboolean last);

/** @brief One in the Chamber intermission bar (the map leader), NULL for other modes. */
const char *CG_VG_Oitc_MapLine(const vg_mode_cs_t *st, float *bg);

/**
 * @brief Do the players vote for the next map in this intermission? The
 *        gametype map voting, or a game mode that asked for it
 *        (vg_Mode_MapVoteOn on the server).
 */
qboolean CG_VG_MapVote(void);

/** @brief Team Deathmatch: the score line (cg_vg_tdm.c, cg_vgTdmHud); qfalse for other modes. */
qboolean CG_VG_Tdm_Draw2D(const vg_mode_cs_t *st);
/** @brief Team Deathmatch intermission bar, NULL for other modes. */
const char *CG_VG_Tdm_MapLine(const vg_mode_cs_t *st, float *bg);
/** @brief Deathmatch: the score line (cg_vg_dm.c, cg_vgDmHud); qfalse for other modes. */
qboolean CG_VG_Dm_Draw2D(const vg_mode_cs_t *st);
const char *CG_VG_Dm_MapLine(const vg_mode_cs_t *st, float *bg);
/** @brief "vgdm": the own kills and place; qfalse = not this command. */
qboolean CG_VG_Dm_ServerCommand(const char *cmd);

/**
 * @brief Juggernaut's whole HUD (cg_vg_juggernaut.c): the banner with
 *        the current Juggernaut, his heavy weapon and score / win score,
 *        and the leader. Reads CS_VG_FUN key "vgj".
 * @return qtrue when drawn (the shared HUD is skipped), qfalse for other modes
 */
qboolean CG_VG_Jug_Draw2D(const vg_mode_cs_t *st, int left);

/** @brief Juggernaut intermission bar (the highest-score player), NULL for other modes. */
const char *CG_VG_Jug_MapLine(const vg_mode_cs_t *st, float *bg);

#endif /* VANGUARD_CGAME_CG_VG_MODE_H */
