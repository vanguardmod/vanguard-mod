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
 * cg_vg_ingame.h - the cgame's part of the redesigned in-game menus:
 * publishes mission time, ping and weapon for the ui (cg_vg_ingame.c).
 */

#ifndef VANGUARD_CGAME_CG_VG_INGAME_H
#define VANGUARD_CGAME_CG_VG_INGAME_H

/* From CG_DrawActiveFrame, every frame; does work only while a ui menu
 * is open (KEYCATCH_UI), at most four times a second. */
void CG_VG_IngameMenu_Frame(void);

#endif /* VANGUARD_CGAME_CG_VG_INGAME_H */
