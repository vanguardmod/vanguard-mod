/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_freezetag.h — the client half of the game mode Freeze Tag
 * (vg_mode freezetag; server glue g_vg_mode_freezetag.c, rules and the
 * contract in src/game/bg_vg_freezetag.h). Every function is a no-op
 * (or answers "no") unless the server's CS_VG_FUN carries vg_fun 1, the
 * shared "vgm" names freezetag and "vgf" decodes, so cup servers, the
 * normal game and the other modes never see any of it.
 *
 * Why one header for all hooks (and not the per-mode lines in
 * cg_vg_mode.h): Freeze Tag touches eight stock cgame files (players,
 * command map, view, weapons, draw, the mode HUD); like Hide 'n Seek's
 * cg_vg_hns.h, one header keeps every entry point and its "why" in one
 * place. Include it after cg_local.h (it uses the cgame types).
 */

#ifndef VANGUARD_CGAME_CG_VG_FREEZETAG_H
#define VANGUARD_CGAME_CG_VG_FREEZETAG_H

#include "../game/bg_vg_mode.h"   /* vg_mode_cs_t for the two mode-HUD hooks */

/** @brief CG_Init: forget the bar, the veil, the orbit and the shaders of the last map / renderer. */
void CG_VG_FT_Reset(void);

/**
 * @brief The team line under the shared mode line (cg_vg_mode.c, PLAY
 *        phase): "Axis 4/6 standing   Allies 2/6 standing" and, in
 *        sudden death, the red "SUDDEN DEATH: no more thawing" (both
 *        bit 4 of cg_vgFtHud); under them, for a player who joined
 *        during the round and waits in limbo, "You join the next round"
 *        (no bit: it replaces the stock deploy countdown). Like every
 *        mode's own line all of it is hidden with cg_vgModeHud 0.
 *        No-op for other modes.
 */
void CG_VG_FT_DrawTeamLine(const vg_mode_cs_t *st);

/**
 * @brief The round banner with Freeze Tag's sub-line ("all Allies
 *        frozen", "time is up: ...") plus the round wins, instead of the
 *        shared banner's round wins alone (cg_vg_mode.c, END phase).
 * @return qtrue when drawn (the shared banner is skipped); qfalse for
 *         other modes and a cancelled round (the shared "ROUND
 *         CANCELLED" stays)
 */
qboolean CG_VG_FT_DrawBanner(const vg_mode_cs_t *st, int left, qboolean last);

/**
 * @brief The frost veil over the 3D view while the shown player is
 *        frozen (cg_draw.c CG_DrawFlashBlendBehindHUD, next to the
 *        poison vignette: over the world, under the HUD). Bit 2 of
 *        cg_vgFtHud. Not affected by cg_vgModeHud (gameplay information).
 */
void CG_VG_FT_DrawVeil(void);

/**
 * @brief The thaw bar under the crosshair (bit 1; frozen player and
 *        thawer) and the frozen text with the auto-thaw countdown or
 *        the sudden-death note (bit 2), both only in the PLAY phase
 *        (nothing thaws in the END banner); the orbit hint whenever the
 *        orbit runs. Called from CG_Draw2D next to the mode HUD; not
 *        affected by cg_vgModeHud (gameplay information, concept
 *        "Client cvars").
 */
void CG_VG_FT_Draw2D(void);

/**
 * @brief qtrue while the shown player is frozen: CG_DrawLimboMessage
 *        then skips the stock "You are wounded and waiting for a medic.
 *        / Press JUMP to go into reinforcement queue / Deploying in"
 *        text, which is wrong in this mode (no tap-out, no respawn
 *        waves); the frozen text of CG_VG_FT_Draw2D replaces it.
 */
qboolean CG_VG_FT_HideStockWounded(void);

/**
 * @brief qtrue while a Freeze Tag round runs (PLAY, and the END banner):
 *        CG_DrawFollow then skips the stock "Deploying in N seconds" /
 *        "No more deployments" line of a limbo player. No reinforcement
 *        wave comes in a round (rig QA on 005fc25: a late joiner saw
 *        the countdown run down again and again); a player who waits
 *        for the next round gets "You join the next round" from the
 *        team line instead (CG_VG_FT_DrawTeamLine).
 */
qboolean CG_VG_FT_HideStockDeploy(void);

/**
 * @brief Is this player entity a rigid frozen body (a Freeze Tag round,
 *        EF_DEAD, the server's slot state FROZEN)? The gate of the
 *        frozen pose (CG_VG_FT_Pose), and cg_players.c CG_PlayerAngles
 *        switches the stock dead-body bend off for it. Rule in
 *        CG_VGFtCore_Rigid.
 */
qboolean CG_VG_FT_Rigid(const centity_t *cent);

/**
 * @brief The frozen pose (cg_players.c CG_PlayerAnimation, for the legs
 *        and the torso lerp frame): a frozen body plays its fall as
 *        stock and then stays on the fall's last frame instead of the
 *        stock wounded loop (rig QA: the ice body sat up and raised an
 *        arm every few seconds). A body that comes into view after its
 *        fall, or freezes a second time in the same spot, lies at once,
 *        without replaying a fall (the freeze time comes from "vgf",
 *        see CG_VG_FT_TrackSlots): after the fall the stock lerp frame
 *        code runs only to finish a fall in view. Only in PLAY and END.
 *        Rules in CG_VGFtCore_Pose.
 * @param cent the player entity
 * @param lf   &cent->pe.legs or &cent->pe.torso
 * @param anim in: the animation the server asks for; out: the one to
 *             run (the death animation the lerp frame is on, to keep it)
 * @return qtrue = the frame is held or was just set to the lying frame:
 *         the caller must NOT run the lerp frame this frame; qfalse =
 *         run it with *anim. Always qfalse for living players and other
 *         modes.
 */
qboolean CG_VG_FT_Pose(centity_t *cent, lerpFrame_t *lf, int *anim);

/**
 * @brief The ice tint (CG_AddRefEntityWithPowerups, next to the Zombie
 *        tint): a pale-blue multiplied pass and a faint additive
 *        shimmer over every model part of a frozen player (body, head,
 *        accessories). Works on copies of ent. No-op for living players,
 *        other entities, other modes and vg_mode_ft_tint 0.
 */
void CG_VG_FT_Tint(const refEntity_t *ent, const entityState_t *es);

/**
 * @brief Should the shown player see the revive sprite over this body
 *        although he is no medic (cg_players.c CG_PlayerSprites)? Yes
 *        for a frozen team mate while vg_mode_ft_markers is on.
 */
qboolean CG_VG_FT_Marker(const centity_t *cent);

/**
 * @brief Show the revive icon of this client on the command map / compass
 *        even when his body is outside the PVS and not in our fireteam
 *        (cg_commandmap.c)? Yes for a frozen team mate while
 *        vg_mode_ft_markers is on: the team must find every body.
 */
qboolean CG_VG_FT_MapMarker(int clientNum);

/**
 * @brief The orbit camera around the own frozen body (cg_view.c, after
 *        the stock third-person offset and before the killer cam, so a
 *        fun killer cam still shows the killer first). Active with
 *        cg_vgFtCam 1 and the server's vg_mode_ft_frozenview >= 1;
 *        otherwise the stock wounded view stays. Mouse: turn, wheel:
 *        zoom. Never in demos or while following somebody.
 */
void CG_VG_FT_CamView(void);

/**
 * @brief The mouse wheel while the orbit runs (cg_weapons.c weapnext /
 *        weapprev): dir < 0 closer, > 0 farther.
 * @return qtrue when the wheel was used for the orbit (no weapon switch;
 *         a frozen player cannot switch anyway)
 */
qboolean CG_VG_FT_CamZoom(int dir);

#endif /* VANGUARD_CGAME_CG_VG_FREEZETAG_H */
