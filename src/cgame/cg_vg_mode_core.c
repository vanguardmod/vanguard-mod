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
 * cg_vg_mode_core.c — SDK-free layout rules of the shared game-mode HUD.
 * Why and what: see cg_vg_mode_core.h. Pinned by tests/modes_cg/.
 */

#include "cg_vg_mode_core.h"

float CG_VGModeCore_DodgeX(float centreX, float width, float top, float bottom,
                           int mapUp, float mapLeft, float mapTop, float mapBottom)
{
	float right, room;

	/* No map, or the text is wholly above or below it: unchanged, so
	 * the HUD looks exactly as before whenever the map is closed. */
	if (!mapUp || bottom <= mapTop || top >= mapBottom)
	{
		return centreX;
	}
	/* The rightmost x a text may reach: the map border minus the gap. */
	right = mapLeft - CG_VGMODE_MAP_GAP;
	if (centreX + width * .5f <= right)
	{
		return centreX;   /* already clear of the map (a short line on a wide screen) */
	}
	room = right - CG_VGMODE_EDGE;
	if (room <= 0.f)
	{
		/* No strip left of the map: moving would only push the text off
		 * the screen. Cannot happen with the stock map size on any
		 * screen 4:3 or wider; kept so the rule is total. */
		return centreX;
	}
	if (width >= room)
	{
		/* Too wide for the strip: start at the edge, so as much of the
		 * text as possible is clear of the map. */
		return CG_VGMODE_EDGE + width * .5f;
	}
	/* Centred in the free strip: the lines keep their centred look,
	 * one above the other, just shifted left. */
	return CG_VGMODE_EDGE + room * .5f;
}
