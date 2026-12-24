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
 * cg_vg_look.h - the look of the redesigned cgame screens (menu/UI
 * redesign stage 3: scoreboard, debriefing, stats windows, limbo,
 * fireteam / quick chat, Hide 'n Seek banners).
 *
 * Why a cgame copy of the menu look: those screens are drawn by the
 * cgame in C, not by .menu files, so they cannot use the macros of
 * etmain/ui/vg_shell.h. This file holds the same palette (the numbers
 * of vg_shell.h / the mockups' base.css) and a few drawing helpers, so
 * every cgame screen gets one look and a colour change happens in one
 * place. Coordinates are the cgame's virtual 640x480 screen widened to
 * the aspect (Ccg_WideX(SCREEN_WIDTH) wide), like every cgame 2D draw.
 *
 * Fonts: cgs.media.limboFont1 is Arial Black (titles, big numbers),
 * cgs.media.limboFont2 is Courier bold (labels, mono values) - the two
 * fonts of the mockups (they use a Courier look-alike, "Typer").
 */

#ifndef VANGUARD_CGAME_CG_VG_LOOK_H
#define VANGUARD_CGAME_CG_VG_LOOK_H

#include "cg_local.h"

/* palette (mockup base.css / ig.css, same values as vg_shell.h) */
extern vec4_t vg_lookText;      /* #e8e3dc body text */
extern vec4_t vg_lookLabel;     /* #c9c2b8 form labels */
extern vec4_t vg_lookMuted;     /* #8a847b small caps labels */
extern vec4_t vg_lookDim;       /* #5c554c hints, empty slots */
extern vec4_t vg_lookRed;       /* #E5484D accent text */
extern vec4_t vg_lookRedSoft;   /* #F28B82 */
extern vec4_t vg_lookRedFill;   /* #981C1C-ish selected row / primary button */
extern vec4_t vg_lookBorder;    /* #2b2723 panel border */
extern vec4_t vg_lookLine;      /* #1a1714 row separators */
extern vec4_t vg_lookCard;      /* #0e0c0a at 88 % - panel face */
extern vec4_t vg_lookCardDark;  /* #070606 at 90 % - result boxes */
extern vec4_t vg_lookAxis;      /* #ff6b6b Axis */
extern vec4_t vg_lookAllies;    /* #6fb3ff Allies */
extern vec4_t vg_lookBot;       /* #e8c35a [BOT] tag, keys, warnings */
extern vec4_t vg_lookOk;        /* #65d65a ok / on / Hide 'n Seek green */
extern vec4_t vg_lookShade;     /* black at 45 % - dims the game behind big screens */

/**
 * @brief Card: filled face, 1 pixel border and, if accent is not NULL,
 * a 1.2 unit accent line on top (the red / team line of the mockups).
 */
void CG_VgLook_Panel(float x, float y, float w, float h, const float *accent);

/**
 * @brief Small-caps label: Courier bold with letter spacing (the
 * mockups' "MISSION TIME", "NAME", "XP" heads). align: ITEM_ALIGN_LEFT,
 * _CENTER or _RIGHT relative to x. Returns the drawn width.
 */
float CG_VgLook_Label(float x, float y, const char *text, float scale, const float *color, int align);

/**
 * @brief Text in the given font, aligned like CG_VgLook_Label, shrunk
 * to maxW (0 = no limit) first by scale and spacing (down to 55 %),
 * then cut.
 * spacing is the extra letter spacing (0 for normal text). Returns the
 * drawn width.
 */
float CG_VgLook_Text(float x, float y, const char *text, float scale, const float *color, int align,
                     float maxW, float spacing, fontHelper_t *font);

/**
 * @brief Width of text with extra letter spacing (CG_Text_Width_Ext
 * ignores the "adjust" argument of CG_Text_Paint_Ext).
 */
float CG_VgLook_Width(const char *text, float scale, float spacing, fontHelper_t *font);

/**
 * @brief Key cap: a small framed box with a centred key text (the "1",
 * "2" boxes of the quick chat / fireteam lists and the key hints).
 */
void CG_VgLook_KeyCap(float x, float y, float size, const char *key);

/**
 * @brief Horizontal separator line, 0.5 units.
 */
void CG_VgLook_Line(float x, float y, float w);

/**
 * @brief Occupied screen areas (stage 3, owner review of +stats): HUD
 * messages that sit near the top centre (fireteam overlay, vote line,
 * banner / centre prints, any multi-line text component) report the box
 * they drew this frame; a window that pops up over the game (+stats)
 * asks CG_VgLook_Place for a spot that covers none of them. An area is
 * live for 250 ms, so the draw order within a frame does not matter.
 */
void CG_VgLook_Reserve(float x, float y, float w, float h);

/**
 * @brief Move the box (x, y, w, h) off every live reserved area: first
 * to the right of it, then to the left, else below it (screen edges
 * kept). The box stays where it is when nothing is in the way.
 */
void CG_VgLook_Place(float *x, float *y, float w, float h);

/**
 * @brief Look for room for something h high in the strip x .. x + w between
 * *top and *bottom that no live area touches: the lowest gap that is high
 * enough, else the highest gap there is. The gap comes back in *top, *bottom.
 */
void CG_VgLook_Gap(float x, float w, float h, float *top, float *bottom);

/**
 * @brief v0.25.0-dev2: one skill medal as an icon with its level as a
 * small number (scoreboard rows, +stats window).
 *
 * Why: the scoreboard showed medals as coloured letters (B, E, F, S, L,
 * H, C), one letter per medal level - "LLLHB" said little to players
 * who do not know the letter code (owner, 2026-12-13). The medal
 * pictures (cgs.media.medals[skill], gfx/limbo/medals0N: ribbon in the
 * skill's colours above a medal with the skill's symbol) are what the
 * limbo panel and the debriefing already show for medals, so the same
 * icon now stands for the skill everywhere, and the number says how
 * many medals of it the player holds.
 *
 * Draws the icon size x size at (x, y) = its top-left corner and the
 * level at its bottom-right corner on a small dark plate (readable on
 * any background), faded by alpha. Returns the width the medal needs,
 * the number included, so a caller can lay out a row of them
 * (CG_VgLook_MedalWidth gives the same without drawing). Nothing is
 * drawn for level < 1 (returns 0) or a skill out of range.
 */
float CG_VgLook_Medal(float x, float y, float size, int skill, int level, float alpha);

/** @brief Width CG_VgLook_Medal needs for one medal of this size and level. */
float CG_VgLook_MedalWidth(float size, int level);

#endif /* VANGUARD_CGAME_CG_VG_LOOK_H */
