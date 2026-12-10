/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_hns.h — client half of fun-mode Hide 'n Seek (v0.16.0): the
 * seekers' blindfold, the round countdown / status line, the round
 * banner, the radar ping markers and the phase sounds. Everything is
 * drawn from the server's round state in CS_VG_FUN key "vgh"
 * (bg_vg_hns.c packs and unpacks it) and the "vghp" ping command.
 */

#ifndef VANGUARD_CGAME_CG_VG_HNS_H
#define VANGUARD_CGAME_CG_VG_HNS_H

/**
 * @brief Black screen for a seeker in the hide phase. Called at the
 *        start of CG_Draw2D (before the cg_draw2D 0 shortcut), so the
 *        HUD and the countdown are drawn on top of it.
 */
void CG_VG_Hns_DrawBlind(void);

/** @brief Countdown / status line / round banner / ping markers (CG_Draw2D). */
void CG_VG_Hns_Draw2D(void);

/** @brief Server command "vghp": radar ping points. qtrue = handled. */
qboolean CG_VG_Hns_ServerCommand(const char *cmd);

/**
 * @brief v0.17.1 hider cam: is the third-person orbit around the own
 *        body on (the server granted it with "vghc 1")? cg_view.c then
 *        renders in third person (own model drawn like everybody else
 *        sees it) and keeps the mouse sensitivity despite PM_FREEZE.
 */
qboolean CG_VG_HideCam_Active(void);

/**
 * @brief Replace the view origin / angles with the orbit camera
 *        (CG_CalcViewValues, after the stock third-person offset).
 */
void CG_VG_HideCam_View(void);

/**
 * @brief Zoom the orbit (dir > 0 farther, < 0 closer). qtrue when the
 *        cam is on and the step was taken: the weapon-switch commands
 *        (mouse wheel) call it first and do nothing else then.
 */
qboolean CG_VG_HideCam_Zoom(int dir);

/** @brief Console command vg_hidecam [in|out] (toggle via the server, zoom locally). */
void CG_VG_HideCam_f(void);

/**
 * @brief Bind F5 to vg_hidecam once per player config when F5 is free
 *        and vg_hidecam has no key yet (CG_Init). Never overwrites a
 *        bind; cg_vgHideCamBind records that it was tried.
 */
void CG_VG_HideCam_DefaultBind(void);

/** @brief Map start (CG_Init): forget pings and the last phase. */
void CG_VG_Hns_Reset(void);

#endif /* VANGUARD_CGAME_CG_VG_HNS_H */
