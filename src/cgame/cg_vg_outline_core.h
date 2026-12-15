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
 * cg_vg_outline_core.h — the SDK-free geometry of the shared zone
 * outlines (cg_vg_outline.c): the corners of a box, the points of a
 * cylinder ring and how many segments a ring gets at a distance.
 *
 * Why it exists: Trickjump drew its box zones with rail-core edges
 * (cg_vg_trickjump.c since v0.19.0) and Blueprint needs the same look
 * for its cylinder zones (the Foundry and the build sites, CONCEPT 2.9
 * "Zone outlines"). The concept asks to share that drawing instead of
 * copying it, so the drawing went into cg_vg_outline.c and the numbers
 * here: they are pure arithmetic, pinned by a unit test
 * (tests/blueprint_cg/, C90 -pedantic -Werror, 32 and 64 bit), so a
 * later change cannot silently turn a ring into a polygon soup or
 * spend hundreds of render entities on one zone.
 *
 * C90, only <math.h> (sin / cos for the ring).
 */

#ifndef VANGUARD_CGAME_CG_VG_OUTLINE_CORE_H
#define VANGUARD_CGAME_CG_VG_OUTLINE_CORE_H

/* Segments of a cylinder ring (CG_VGOutlineCore_RingSegments). Every
 * segment is one rail-core render entity, and a cylinder outline is
 * two rings plus its uprights, so these numbers are a render budget:
 * three Blueprint zones close by cost at most 3 x (2 x 24 + 4) = 156
 * entities, well inside the stock renderer's limit on ET:L and 2.60b
 * also with a full server of players. */
#define CG_VGOUTLINE_SEG_NEAR   24   /* closer than CG_VGOUTLINE_DIST_NEAR    */
#define CG_VGOUTLINE_SEG_MID    16   /* up to CG_VGOUTLINE_DIST_MID           */
#define CG_VGOUTLINE_SEG_FAR    12   /* farther (a far ring still reads round) */
#define CG_VGOUTLINE_SEG_MIN     8   /* never fewer (a ring must not look square) */
#define CG_VGOUTLINE_SEG_MAX    48   /* never more, whatever the caller asks  */

#define CG_VGOUTLINE_DIST_NEAR  1500.f
#define CG_VGOUTLINE_DIST_MID   3500.f

/* Uprights of a cylinder outline (vertical edges between the rings):
 * enough to read as a "column of space", few enough not to fence the
 * zone in visually. */
#define CG_VGOUTLINE_UPRIGHTS    4

/**
 * @brief Corner k (0..7) of the box mins..maxs: bit 0 picks x, bit 1 y,
 *        bit 2 z (the max side when set). The exact rule Trickjump used
 *        for its twelve edges, so its outlines stay as they were.
 */
void CG_VGOutlineCore_BoxCorner(const float mins[3], const float maxs[3], int k, float out[3]);

/**
 * @brief The two corner numbers of box edge e (0..11): the bottom
 *        square (0-3), the top square (4-7), the four uprights (8-11).
 *        Out of range e gives edge 0.
 */
void CG_VGOutlineCore_BoxEdge(int e, int *a, int *b);

/**
 * @brief Point i of a ring of n points around (cx, cy) at height z.
 *        Point 0 lies on the +x axis; the ring runs counter-clockwise
 *        seen from above (yaw grows), like ET's own angles. i is taken
 *        modulo n, so i = n closes the ring at point 0 exactly. n < 3
 *        is treated as 3.
 */
void CG_VGOutlineCore_RingPoint(float cx, float cy, float z, float radius, int i, int n, float out[3]);

/**
 * @brief How many segments a ring gets when its centre is dist units
 *        away from the view (level of detail). Never below
 *        CG_VGOUTLINE_SEG_MIN, never above CG_VGOUTLINE_SEG_MAX; a big
 *        ring (radius > 512) gets a third more near and mid, so its
 *        chords stay short.
 */
int CG_VGOutlineCore_RingSegments(float dist, float radius);

/**
 * @brief Which ring points get an upright: every (n / uprights)-th,
 *        starting at 0. 1 = point i carries an upright.
 */
int CG_VGOutlineCore_IsUpright(int i, int n, int uprights);

#endif /* VANGUARD_CGAME_CG_VG_OUTLINE_CORE_H */
