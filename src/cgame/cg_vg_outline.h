/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 */

/*
 * cg_vg_outline.h — the shared zone outlines of the game modes: glowing
 * rail-core lines drawn into the 3D scene with the stock "railCore"
 * shader of pak0 (the one the stock debug traces use: no new asset, and
 * the 2.60b renderer has it as well).
 *
 * Users: Trickjump's box zones (start, finish, checkpoints; since
 * v0.19.0, moved here unchanged) and Blueprint's cylinder zones (the
 * Foundry and the two build sites, CONCEPT 2.9 "Zone outlines").
 * Why shared: the concept asks to generalise Trickjump's outline code
 * instead of copying it; one place draws every mode's zones, so a fix
 * (beam width, shader time) reaches all of them. The geometry is the
 * SDK-free cg_vg_outline_core.c (unit-tested).
 *
 * Call these only while the scene is built (CG_DrawActive's
 * CG_AddScene chain, cg_view.c): they add render entities.
 * Include after cg_local.h.
 */

#ifndef VANGUARD_CGAME_CG_VG_OUTLINE_H
#define VANGUARD_CGAME_CG_VG_OUTLINE_H

/** @brief One edge: a rail-core beam from a to b in the colour rgb (0..255 each). */
void CG_VG_Outline_Edge(const vec3_t a, const vec3_t b, const byte *rgb);

/** @brief The twelve edges of the box mins..maxs (Trickjump's zones). */
void CG_VG_Outline_Box(const vec3_t mins, const vec3_t maxs, const byte *rgb);

/**
 * @brief A vertical cylinder: a ring at the floor, a ring at the top and
 *        CG_VGOUTLINE_UPRIGHTS uprights between them. The number of
 *        ring segments follows the distance to the current view (level
 *        of detail, CG_VGOutlineCore_RingSegments).
 * @param base   centre of the floor ring
 * @param radius ring radius (units)
 * @param height distance from the floor ring to the top ring; <= 0
 *               draws the floor ring only
 */
void CG_VG_Outline_Cylinder(const vec3_t base, float radius, float height, const byte *rgb);

#endif /* VANGUARD_CGAME_CG_VG_OUTLINE_H */
