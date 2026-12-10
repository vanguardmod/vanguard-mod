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
 * cg_vg_cup.h — HUD of the cup tools (knife round, map veto; v0.24.0).
 * Implementation and the reasons: cg_vg_cup.c.
 */

#ifndef VANGUARD_CGAME_CG_VG_CUP_H
#define VANGUARD_CGAME_CG_VG_CUP_H

/** Draws the knife round line, the veto panel and the series line from
 *  CS_VG_CUP; returns at once while the configstring is empty. */
void CG_VG_Cup_Draw2D(void);

/** qtrue while a knife round or a map veto holds warmup: the stock
 *  warmup lines ("All players ready!", "Press F3 to start") are hidden
 *  then, because /ready is not used until it is over. */
qboolean CG_VG_Cup_HidesWarmup(void);

#endif /* VANGUARD_CGAME_CG_VG_CUP_H */
