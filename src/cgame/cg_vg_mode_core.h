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
 * cg_vg_mode_core.h — SDK-free layout rules of the shared game-mode HUD
 * (cg_vg_mode.c: the centred mode line, the mode's own lines, the round
 * banner, and every mode that draws through CG_VG_Mode_Center).
 *
 * Why it exists (Freeze Tag rig QA on 005fc25): the expanded command
 * map (the map key) is drawn at the top right, 352 units wide, from
 * y 12 to y 380. On a 4:3 screen it reaches past the middle, on 16:9
 * it still covers the right half of a long centred line, so the mode
 * lines ("Freeze Tag  round 3 of 9 ...", "Axis 4/6 standing ...") ran
 * into the map. The rule below moves a centred text into the free strip
 * left of the map while the map is on screen, and leaves it exactly
 * where it was in every other case (no map, or no overlap).
 *
 * Why a separate core: the decision is pure arithmetic on plain numbers
 * and pinned by a unit test (tests/modes_cg/, C90 -pedantic -Werror,
 * 32 and 64 bit), so a later HUD change cannot silently put the lines
 * back under the map. Nothing here includes an SDK header.
 *
 * C90, no headers needed.
 */

#ifndef VANGUARD_CGAME_CG_VG_MODE_CORE_H
#define VANGUARD_CGAME_CG_VG_MODE_CORE_H

/* Space kept between a moved text and the map's left border (units):
 * the border's corner pieces are 8 units, a text touching them reads
 * as part of the map. */
#define CG_VGMODE_MAP_GAP   6.f

/* A moved text never starts closer than this to the screen's left
 * edge (units): the shadow and the first glyph must stay visible. */
#define CG_VGMODE_EDGE      4.f

/**
 * @brief The centre x of a centred HUD text, moved out from under the
 *        expanded command map when it would overlap it.
 *
 * All values are 640x480 virtual units on the (wide) screen, the space
 * CG_VG_Mode_Center and the map drawing share.
 *
 * - no map (mapUp 0), or the text is above / below the map: centreX;
 * - the text's right edge stays left of the map (with the gap): centreX;
 * - otherwise the text is centred in the free strip between the screen
 *   edge and the map; a text wider than that strip starts at the edge
 *   (it then overlaps the map only with its end, the least it can);
 * - a map leaving no strip at all (not on any real screen): centreX.
 *
 * @param centreX   where the text would be centred without a map
 * @param width     the text's width
 * @param top       the text's top (baseline minus height)
 * @param bottom    the text's bottom
 * @param mapUp     non-zero while the expanded map is drawn this frame
 * @param mapLeft   the map's left edge including its border
 * @param mapTop    the map's top edge including its border
 * @param mapBottom the map's bottom edge including its border
 * @return the centre x to draw the text at
 */
float CG_VGModeCore_DodgeX(float centreX, float width, float top, float bottom,
                           int mapUp, float mapLeft, float mapTop, float mapBottom);

#endif /* VANGUARD_CGAME_CG_VG_MODE_CORE_H */
